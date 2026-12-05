// SPDX-License-Identifier: BSD-3-Clause

#include "base/user_api.h"

#include "base/event_loop.h"

#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <sys/mman.h>
#include <fcntl.h>
#include <string_view>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace nord::base {

namespace {

constexpr size_t MaxMessageBytes = 65536;
constexpr size_t MaxRequestBytes = 32 * 1024 * 1024;
constexpr size_t MaxResponseBytes = 32 * 1024 * 1024;

constexpr std::string_view LargeResponseMarker =
    "NORD-USER-API-RESPONSE-FD/1";

struct ReceivedDescriptors
{
    std::array<int, 8> descriptors{};
    size_t count = 0;

    ~ReceivedDescriptors()
    {
        for (size_t i = 0; i < count; ++i)
            close(descriptors[i]);
    }

    bool add(int fd)
    {
        if (count == descriptors.size()) {
            close(fd);
            return false;
        }

        descriptors[count++] = fd;
        return true;
    }
};

bool readSealedResponse(int fd, std::string& content)
{
    constexpr int requiredSeals =
        F_SEAL_WRITE |
        F_SEAL_SHRINK |
        F_SEAL_GROW |
        F_SEAL_SEAL;

    const int seals = fcntl(fd, F_GET_SEALS);

    if (seals < 0 ||
        (seals & requiredSeals) != requiredSeals)
        return false;

    struct stat information{};

    if (fstat(fd, &information) != 0 ||
        !S_ISREG(information.st_mode) ||
        information.st_size <=
            static_cast<off_t>(MaxMessageBytes) ||
        information.st_size >
            static_cast<off_t>(MaxResponseBytes))
        return false;

    content.resize(
        static_cast<size_t>(information.st_size));

    size_t offset = 0;

    while (offset < content.size()) {
        const ssize_t count = pread(
            fd,
            content.data() + offset,
            content.size() - offset,
            static_cast<off_t>(offset));

        if (count < 0 && errno == EINTR)
            continue;

        if (count <= 0)
            return false;

        offset += static_cast<size_t>(count);
    }

    return true;
}

bool largeRequestsSupported()
{
    const char* transport =
        std::getenv("NORD_USER_API_LARGE_REQUESTS");

    return transport &&
        std::string_view(transport) == "sealed-memfd-v1";
}

bool sendLargeRequest(
    int socketFd,
    const std::string& payload)
{
    const int fd = memfd_create(
        "nord-user-api-request",
        MFD_CLOEXEC | MFD_ALLOW_SEALING);

    if (fd < 0)
        return false;

    size_t offset = 0;

    while (offset < payload.size()) {
        const auto count = write(
            fd,
            payload.data() + offset,
            payload.size() - offset);

        if (count < 0 && errno == EINTR)
            continue;

        if (count <= 0) {
            close(fd);
            return false;
        }

        offset += static_cast<size_t>(count);
    }

    constexpr int seals =
        F_SEAL_WRITE |
        F_SEAL_SHRINK |
        F_SEAL_GROW |
        F_SEAL_SEAL;

    if (fcntl(fd, F_ADD_SEALS, seals) != 0) {
        close(fd);
        return false;
    }

    char marker[] = "NORD-USER-API-FD/1";

    iovec packet{};
    packet.iov_base = marker;
    packet.iov_len = sizeof(marker) - 1;

    alignas(cmsghdr)
        char control[CMSG_SPACE(sizeof(int))]{};

    msghdr message{};
    message.msg_iov = &packet;
    message.msg_iovlen = 1;
    message.msg_control = control;
    message.msg_controllen = sizeof(control);

    auto* descriptor = CMSG_FIRSTHDR(&message);

    descriptor->cmsg_level = SOL_SOCKET;
    descriptor->cmsg_type = SCM_RIGHTS;
    descriptor->cmsg_len = CMSG_LEN(sizeof(int));

    std::memcpy(
        CMSG_DATA(descriptor),
        &fd,
        sizeof(fd));

    ssize_t count;

    do {
        count = sendmsg(
            socketFd,
            &message,
            MSG_DONTWAIT | MSG_NOSIGNAL);
    } while (count < 0 && errno == EINTR);

    close(fd);

    return count ==
        static_cast<ssize_t>(sizeof(marker) - 1);
}

// A session uses a single request/response channel.
// Multiple client objects must not overlap requests.
std::atomic_flag sessionInUse = ATOMIC_FLAG_INIT;

int duplicateSessionChannel()
{
    int type = 0;
    socklen_t length = sizeof(type);

    if (getsockopt(
            STDIN_FILENO,
            SOL_SOCKET,
            SO_TYPE,
            &type,
            &length) != 0 ||
        type != SOCK_SEQPACKET)
        return -1;

    sockaddr_storage peer{};
    length = sizeof(peer);

    if (getpeername(
            STDIN_FILENO,
            reinterpret_cast<sockaddr*>(&peer),
            &length) != 0 ||
        peer.ss_family != AF_UNIX)
        return -1;

    return fcntl(
        STDIN_FILENO,
        F_DUPFD_CLOEXEC,
        3);
}

} // namespace

UserApiClient::UserApiClient(
    std::string application,
    std::string executable,
    EventLoop* loop)
    : application_(std::move(application))
    , executable_(std::move(executable))
    , loop_(loop ? loop : EventLoop::current())
    , process_(loop)
{
    const char* transport =
        std::getenv("NORD_USER_API_CHANNEL");

    sessionAdvertised_ = transport != nullptr;

    if (transport &&
        std::string_view(transport) == "stdin-seqpacket-v1")
        sessionFd_ = duplicateSessionChannel();
}

UserApiClient::~UserApiClient()
{
    // An abandoned outstanding request must not leave
    // a stale response for another client to consume.
    clearSession(sessionActive_);

    if (sessionFd_ >= 0)
        close(sessionFd_);
}

bool UserApiClient::isBusy() const
{
    return sessionActive_ || process_.isRunning();
}

bool UserApiClient::request(
    const std::string& operation,
    json::Value::Object parameters,
    Completion completion)
{
    if (isBusy() || operation.empty() ||
        application_.empty() || !completion)
        return false;

    auto payload = json::Value::object();

    for (auto& [key, value] : parameters) {
        if (key == "version" ||
            key == "application" ||
            key == "operation" ||
            key == "response_transport")
            continue;

        payload.insert(key, std::move(value));
    }

    payload.insert("version", 1);
    if (!sessionAdvertised_)
        payload.insert("application", application_);
    payload.insert("operation", operation);

    if (sessionAdvertised_) {
        const bool acceptLargeResponse =
            operation == "documents.import_text";

        if (acceptLargeResponse)
            payload.insert(
                "response_transport",
                "sealed-memfd-v1");

        return requestSession(
            payload.serialize(),
            std::move(completion),
            acceptLargeResponse);
    }

    process_.setStandardInput(payload.serialize());

    process_.onFinished = [
        this,
        completion = std::move(completion)
    ](int code, bool crashed) {

        Result result;

        const auto response =
            json::Value::parse(
                process_.standardOutput());

        if (crashed) {
            result.error =
                "The User API stopped unexpectedly.";
        }
        else if (
            !response ||
            !response->isObject() ||
            (*response)["version"].toDouble() != 1 ||
            !(*response)["ok"].isBool()
        ) {
            result.error =
                "Invalid response from the User API.";
        }
        else if (
            code == 0 &&
            (*response)["ok"].toBool() &&
            response->contains("result")
        ) {
            result.ok = true;
            result.data = (*response)["result"];
        }
        else {
            result.error =
                (*response)["error"].toString(
                    "The User API refused or "
                    "could not complete the request.");
        }

        completion(std::move(result));
    };

    if (!process_.start(executable_, {"request"})) {
        process_.onFinished = {};
        return false;
    }

    return true;
}

bool UserApiClient::requestCapability(
    const std::string& capability,
    const std::string& resourceKind,
    const std::string& access,
    const std::string& duration,
    Completion completion)
{
    auto resource = json::Value::object();
    resource.insert("kind", resourceKind);

    json::Value::Object parameters;

    parameters.emplace_back(
        "capability", json::Value(capability));

    parameters.emplace_back(
        "resource", std::move(resource));

    parameters.emplace_back(
        "access", json::Value(access));

    parameters.emplace_back(
        "duration", json::Value(duration));

    return request(
        "capabilities.request",
        std::move(parameters),
        std::move(completion));
}

bool UserApiClient::requestSession(
    const std::string& payload,
    Completion completion,
    bool acceptLargeResponse)
{
    // Never fall back to unrestricted CLI execution
    // when a confined transport has been advertised.
    if (sessionFd_ < 0 ||
        !loop_ ||
        payload.empty() ||
        payload.size() > MaxRequestBytes)
        return false;

    const bool large =
        payload.size() > MaxMessageBytes;

    if (large && !largeRequestsSupported())
        return false;

    if (sessionInUse.test_and_set(
            std::memory_order_acquire))
        return false;

    sessionActive_ = true;
    sessionAcceptsLargeResponse_ = acceptLargeResponse;
    sessionCompletion_ = std::move(completion);

    sessionWatch_ = loop_->watch(
        sessionFd_,
        EPOLLIN | EPOLLERR | EPOLLHUP,
        [this](uint32_t events) {
            receiveSession(events);
        });

    if (!sessionWatch_) {
        clearSession(false);
        return false;
    }

    // The native authorization prompt permits up
    // to 120 seconds for a user decision.
    sessionTimer_ = loop_->startTimer(
        std::chrono::seconds(130),
        false,
        [this] {
            sessionTimer_ = 0;

            Result result;
            result.error =
                "The User API request timed out.";

            finishSession(std::move(result), true);
        });

    if (!sessionTimer_) {
        clearSession(false);
        return false;
    }

    bool sent = false;

    if (large) {
        sent = sendLargeRequest(
            sessionFd_, payload);
    }
    else {
        ssize_t count;

        do {
            count = send(
                sessionFd_,
                payload.data(),
                payload.size(),
                MSG_DONTWAIT | MSG_NOSIGNAL);
        } while (count < 0 && errno == EINTR);

        sent = count ==
            static_cast<ssize_t>(payload.size());
    }

    if (!sent) {
        clearSession(true);
        return false;
    }

    return true;
}

void UserApiClient::receiveSession(uint32_t events)
{
    if (!sessionActive_)
        return;

    std::array<char, MaxMessageBytes + 1> buffer{};

    alignas(cmsghdr)
        char control[CMSG_SPACE(8 * sizeof(int))]{};

    iovec packet{};
    packet.iov_base = buffer.data();
    packet.iov_len = buffer.size();

    msghdr message{};
    message.msg_iov = &packet;
    message.msg_iovlen = 1;
    message.msg_control = control;

    ssize_t count;

    do {
        message.msg_controllen = sizeof(control);
        message.msg_flags = 0;

        count = recvmsg(
            sessionFd_,
            &message,
            MSG_DONTWAIT | MSG_CMSG_CLOEXEC);
    } while (count < 0 && errno == EINTR);

    if (count < 0 &&
        (errno == EAGAIN || errno == EWOULDBLOCK) &&
        !(events & (EPOLLERR | EPOLLHUP)))
        return;

    Result result;
    ReceivedDescriptors received;

    bool invalid = false;

    if (count >= 0) {
        for (auto* entry = CMSG_FIRSTHDR(&message);
             entry;
             entry = CMSG_NXTHDR(&message, entry)) {

            if (entry->cmsg_level != SOL_SOCKET ||
                entry->cmsg_type != SCM_RIGHTS ||
                entry->cmsg_len < CMSG_LEN(0)) {

                invalid = true;
                continue;
            }

            const size_t bytes =
                entry->cmsg_len - CMSG_LEN(0);

            if (bytes % sizeof(int) != 0)
                invalid = true;

            for (size_t offset = 0;
                 offset + sizeof(int) <= bytes;
                 offset += sizeof(int)) {

                int fd = -1;

                std::memcpy(
                    &fd,
                    CMSG_DATA(entry) + offset,
                    sizeof(fd));

                if (!received.add(fd))
                    invalid = true;
            }
        }

        if (message.msg_flags &
            (MSG_TRUNC | MSG_CTRUNC))
            invalid = true;
    }

    const auto fail = [&] {
        result.error =
            "The User API session returned "
            "an invalid response.";

        finishSession(std::move(result), true);
    };

    if (count <= 0 ||
        count > static_cast<ssize_t>(MaxMessageBytes) ||
        invalid) {

        fail();
        return;
    }

    std::string_view payload(
        buffer.data(),
        static_cast<size_t>(count));

    std::string largeContent;

    if (payload == LargeResponseMarker) {
        if (!sessionAcceptsLargeResponse_ ||
            received.count != 1 ||
            !readSealedResponse(
                received.descriptors[0],
                largeContent)) {

            fail();
            return;
        }

        payload = largeContent;
    }
    else if (received.count != 0) {
        fail();
        return;
    }

    const auto response = json::Value::parse(payload);

    if (!response ||
        !response->isObject() ||
        (*response)["version"].toDouble() != 1 ||
        !(*response)["ok"].isBool()) {

        result.error =
            "Invalid response from the User API.";

        finishSession(std::move(result), true);
        return;
    }

    if ((*response)["ok"].toBool()) {
        if (!response->contains("result")) {
            result.error =
                "Incomplete response from the User API.";

            finishSession(std::move(result), true);
            return;
        }

        result.ok = true;
        result.data = (*response)["result"];
    }
    else {
        result.error =
            (*response)["error"].toString(
                "The User API refused or "
                "could not complete the request.");
    }

    finishSession(std::move(result), false);
}

void UserApiClient::clearSession(bool invalidate)
{
    if (sessionWatch_) {
        loop_->unwatch(sessionWatch_);
        sessionWatch_ = 0;
    }

    if (sessionTimer_) {
        loop_->stopTimer(sessionTimer_);
        sessionTimer_ = 0;
    }

    sessionCompletion_ = {};
    sessionAcceptsLargeResponse_ = false;

    if (invalidate && sessionFd_ >= 0) {
        shutdown(sessionFd_, SHUT_RDWR);
        close(sessionFd_);
        sessionFd_ = -1;
    }

    if (sessionActive_) {
        sessionActive_ = false;

        sessionInUse.clear(
            std::memory_order_release);
    }
}

void UserApiClient::finishSession(
    Result result,
    bool invalidate)
{
    auto completion = std::move(sessionCompletion_);

    clearSession(invalidate);

    if (completion)
        completion(std::move(result));
}

} // namespace nord::base
