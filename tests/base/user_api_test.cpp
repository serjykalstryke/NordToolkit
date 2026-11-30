#include <gtest/gtest.h>

#include "base/event_loop.h"
#include "base/file.h"
#include "base/timer.h"
#include "base/user_api.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <optional>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace nord::base;
using namespace std::chrono_literals;

namespace fs = std::filesystem;

namespace {

class UserApiClientTest : public testing::Test {
protected:
    EventLoop loop;

    file::TemporaryDirectory directory{
        fs::temp_directory_path().string()
    };

    std::string executable;

    void SetUp() override
    {
        ASSERT_TRUE(directory.isValid());

        executable = directory.path() + "/user-api";

        std::ofstream script(executable);

        script << R"PY(#!/usr/bin/python3
import json
import sys

request = json.load(sys.stdin)

assert sys.argv[1:] == ["request"]
assert request["version"] == 1
assert request["application"] == "nord-write"

operation = request["operation"]

if operation == "documents.export_text":
    print(json.dumps({
        "version": 1,
        "ok": True,
        "result": {
            "filename": request["filename"],
            "text": request["text"]
        }
    }))
elif operation == "denied":
    print(json.dumps({
        "version": 1,
        "ok": False,
        "error": "Permission denied."
    }))
    sys.exit(1)
elif operation == "malformed":
    print("not JSON")
else:
    print(json.dumps({
        "version": 99,
        "ok": True,
        "result": {}
    }))
)PY";

        script.close();

        fs::permissions(
            executable,
            fs::perms::owner_all,
            fs::perm_options::replace);
    }

    UserApiClient::Result run(
        UserApiClient& client,
        const std::string& operation,
        json::Value::Object parameters = {})
    {
        UserApiClient::Result result;
        bool completed = false;

        const bool started = client.request(
            operation,
            std::move(parameters),
            [&](auto response) {
                result = std::move(response);
                completed = true;
                loop.quit();
            });

        EXPECT_TRUE(started);

        if (!started)
            return result;

        Timer timeout(&loop);
        timeout.setSingleShot(true);
        timeout.onTimeout = [&] { loop.quit(); };
        timeout.start(5s);

        loop.run();

        EXPECT_TRUE(completed);

        return result;
    }
};

}

TEST_F(UserApiClientTest, ExportRequest)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    const std::string text =
        "# Chapter One\n\nA winter morning.";

    auto response = run(client,
        "documents.export_text", {
            {"filename", "Chapter One.md"},
            {"text", text},
            {"version", 99},
            {"application", "other"},
            {"operation", "denied"}
        });

    EXPECT_TRUE(response.ok);

    EXPECT_EQ(
        response.data["filename"].toString(),
        "Chapter One.md");

    EXPECT_EQ(
        response.data["text"].toString(),
        text);
}

TEST_F(UserApiClientTest, PermissionDenied)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    auto response = run(client, "denied");

    EXPECT_FALSE(response.ok);
    EXPECT_EQ(response.error, "Permission denied.");
}

TEST_F(UserApiClientTest, InvalidResponse)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    auto response = run(client, "malformed");

    EXPECT_FALSE(response.ok);
    EXPECT_FALSE(response.error.empty());
}

TEST_F(UserApiClientTest, UnsupportedVersion)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    auto response = run(client, "unknown");

    EXPECT_FALSE(response.ok);
    EXPECT_FALSE(response.error.empty());
}

TEST_F(UserApiClientTest, UnavailableService)
{
    UserApiClient client(
        "nord-write",
        "/nonexistent/nord-user-api",
        &loop);

    EXPECT_FALSE(client.request(
        "documents.export_text", {},
        [](auto) {}));
}


namespace {

class SessionTransportTest : public UserApiClientTest {
protected:
    int savedInput = -1;
    int peer = -1;
    std::optional<std::string> previousTransport;
    std::optional<std::string> previousLargeTransport;

    void SetUp() override
    {
        UserApiClientTest::SetUp();

        if (const char* value =
                std::getenv("NORD_USER_API_CHANNEL"))
            previousTransport = value;

        if (const char* value =
                std::getenv("NORD_USER_API_LARGE_REQUESTS"))
            previousLargeTransport = value;

        unsetenv("NORD_USER_API_LARGE_REQUESTS");

        savedInput = dup(STDIN_FILENO);
        ASSERT_GE(savedInput, 0);

        int channels[2];

        ASSERT_EQ(socketpair(
            AF_UNIX,
            SOCK_SEQPACKET | SOCK_CLOEXEC,
            0,
            channels), 0);

        peer = channels[0];

        const int installed =
            dup2(channels[1], STDIN_FILENO);

        close(channels[1]);

        ASSERT_EQ(installed, STDIN_FILENO);

        ASSERT_EQ(setenv(
            "NORD_USER_API_CHANNEL",
            "stdin-seqpacket-v1",
            1), 0);
    }

    void TearDown() override
    {
        if (peer >= 0)
            close(peer);

        if (savedInput >= 0) {
            dup2(savedInput, STDIN_FILENO);
            close(savedInput);
        }

        if (previousTransport)
            setenv(
                "NORD_USER_API_CHANNEL",
                previousTransport->c_str(),
                1);
        else
            unsetenv("NORD_USER_API_CHANNEL");

        if (previousLargeTransport)
            setenv(
                "NORD_USER_API_LARGE_REQUESTS",
                previousLargeTransport->c_str(),
                1);
        else
            unsetenv("NORD_USER_API_LARGE_REQUESTS");
    }

    void reply(const std::string& response)
    {
        ASSERT_EQ(
            send(
                peer,
                response.data(),
                response.size(),
                MSG_NOSIGNAL),
            static_cast<ssize_t>(response.size()));
    }

    void verifyRequest(const std::string& operation)
    {
        char buffer[65537];

        const auto count = recv(
            peer,
            buffer,
            sizeof(buffer),
            MSG_DONTWAIT);

        ASSERT_GT(count, 0);

        const auto request = json::Value::parse(
            std::string_view(
                buffer,
                static_cast<size_t>(count)));

        ASSERT_TRUE(request.has_value());

        EXPECT_EQ(
            (*request)["version"].toInt(), 1);

        EXPECT_EQ(
            (*request)["operation"].toString(),
            operation);

        EXPECT_FALSE(
            request->contains("application"));
    }

    void dispatchResponse(bool& completed)
    {
        Timer timeout(&loop);

        timeout.setSingleShot(true);
        timeout.onTimeout = [&] { loop.quit(); };
        timeout.start(5s);

        loop.run();

        EXPECT_TRUE(completed);
    }
};

}

TEST_F(SessionTransportTest, SessionRequest)
{
    UserApiClient client(
        "nord-write",
        "/nonexistent/nord-user-api",
        &loop);

    for (int i = 0; i < 2; ++i) {
        bool completed = false;

        ASSERT_TRUE(client.request(
            "documents.folders",
            {{"application", "forged"}},
            [&](auto result) {
                EXPECT_TRUE(result.ok);
                EXPECT_FALSE(client.isBusy());

                completed = true;
                loop.quit();
            }));

        EXPECT_TRUE(client.isBusy());

        verifyRequest("documents.folders");

        reply(
            R"({"version":1,"ok":true,"result":{"directories":[]}})");

        dispatchResponse(completed);
    }
}

TEST_F(SessionTransportTest, PermissionDenied)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    bool completed = false;

    ASSERT_TRUE(client.request(
        "documents.export_text",
        {},
        [&](auto result) {
            EXPECT_FALSE(result.ok);
            EXPECT_EQ(
                result.error, "Permission denied.");

            completed = true;
            loop.quit();
        }));

    verifyRequest("documents.export_text");

    reply(
        R"({"version":1,"ok":false,"error":"Permission denied."})");

    dispatchResponse(completed);
}

TEST_F(SessionTransportTest, ConcurrentRequestsRejected)
{
    UserApiClient first(
        "nord-write", executable, &loop);

    UserApiClient second(
        "nord-write", executable, &loop);

    bool completed = false;

    ASSERT_TRUE(first.request(
        "documents.folders", {},
        [&](auto result) {
            EXPECT_TRUE(result.ok);
            completed = true;
            loop.quit();
        }));

    EXPECT_FALSE(second.request(
        "documents.folders", {},
        [](auto) {}));

    verifyRequest("documents.folders");

    reply(R"({"version":1,"ok":true,"result":{}})");

    dispatchResponse(completed);
}

TEST_F(SessionTransportTest, InvalidResponseClosesChannel)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    bool completed = false;

    ASSERT_TRUE(client.request(
        "documents.folders", {},
        [&](auto result) {
            EXPECT_FALSE(result.ok);
            completed = true;
            loop.quit();
        }));

    verifyRequest("documents.folders");

    reply("not JSON");

    dispatchResponse(completed);

    EXPECT_FALSE(client.request(
        "documents.folders", {},
        [](auto) {}));
}

TEST_F(SessionTransportTest, UnknownTransportNeverFallsBack)
{
    ASSERT_EQ(setenv(
        "NORD_USER_API_CHANNEL",
        "unsupported",
        1), 0);

    UserApiClient client(
        "nord-write", executable, &loop);

    EXPECT_FALSE(client.request(
        "documents.export_text", {},
        [](auto) {}));
}

TEST_F(SessionTransportTest, OversizedRequestRejected)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    EXPECT_FALSE(client.request(
        "documents.export_text",
        {{"text", std::string(65537, 'x')}},
        [](auto) {}));

    EXPECT_FALSE(client.isBusy());
}

TEST_F(SessionTransportTest, DisconnectedChannelNeverFallsBack)
{
    UserApiClient client(
        "nord-write", executable, &loop);

    close(peer);
    peer = -1;

    EXPECT_FALSE(client.request(
        "documents.export_text", {},
        [](auto) {}));
}


TEST_F(SessionTransportTest, LargeSealedRequest)
{
    ASSERT_EQ(setenv(
        "NORD_USER_API_LARGE_REQUESTS",
        "sealed-memfd-v1",
        1), 0);

    UserApiClient client(
        "nord-write", executable, &loop);

    const std::string manuscript(
        1024 * 1024, 'N');

    bool completed = false;

    ASSERT_TRUE(client.request(
        "documents.export_text",
        {
            {"filename", "manuscript.txt"},
            {"text", manuscript}
        },
        [&](auto result) {
            EXPECT_TRUE(result.ok);
            completed = true;
            loop.quit();
        }));

    char packet[128]{};

    iovec input{};
    input.iov_base = packet;
    input.iov_len = sizeof(packet);

    alignas(cmsghdr)
        char control[CMSG_SPACE(sizeof(int))]{};

    msghdr message{};
    message.msg_iov = &input;
    message.msg_iovlen = 1;
    message.msg_control = control;
    message.msg_controllen = sizeof(control);

    const auto count = recvmsg(
        peer,
        &message,
        MSG_DONTWAIT | MSG_CMSG_CLOEXEC);

    ASSERT_GT(count, 0);

    auto* descriptor = CMSG_FIRSTHDR(&message);

    ASSERT_NE(descriptor, nullptr);
    ASSERT_EQ(descriptor->cmsg_level, SOL_SOCKET);
    ASSERT_EQ(descriptor->cmsg_type, SCM_RIGHTS);
    ASSERT_EQ(
        descriptor->cmsg_len,
        CMSG_LEN(sizeof(int)));

    int fd = -1;

    std::memcpy(
        &fd,
        CMSG_DATA(descriptor),
        sizeof(fd));

    ASSERT_GE(fd, 0);

    struct DescriptorGuard {
        int fd;
        ~DescriptorGuard() { close(fd); }
    } guard{fd};

    EXPECT_EQ(
        std::string(packet, count),
        "NORD-USER-API-FD/1");

    constexpr int required =
        F_SEAL_WRITE |
        F_SEAL_SHRINK |
        F_SEAL_GROW |
        F_SEAL_SEAL;

    const int seals = fcntl(fd, F_GET_SEALS);

    ASSERT_GE(seals, 0);
    EXPECT_EQ(seals & required, required);

    struct stat metadata{};

    ASSERT_EQ(fstat(fd, &metadata), 0);
    ASSERT_GT(metadata.st_size, 65536);
    ASSERT_LE(
        metadata.st_size,
        32 * 1024 * 1024);

    std::string encoded(
        static_cast<size_t>(metadata.st_size),
        '\0');

    size_t offset = 0;

    while (offset < encoded.size()) {
        const auto received = pread(
            fd,
            encoded.data() + offset,
            encoded.size() - offset,
            static_cast<off_t>(offset));

        ASSERT_GT(received, 0);

        offset += static_cast<size_t>(received);
    }

    const auto request =
        json::Value::parse(encoded);

    ASSERT_TRUE(request.has_value());

    EXPECT_EQ(
        (*request)["text"].toString(),
        manuscript);

    EXPECT_FALSE(
        request->contains("application"));

    EXPECT_EQ(
        (*request)["filename"].toString(),
        "manuscript.txt");

    reply(R"({"version":1,"ok":true,"result":{}})");

    dispatchResponse(completed);
}

TEST_F(SessionTransportTest, LargeRequestHardLimit)
{
    ASSERT_EQ(setenv(
        "NORD_USER_API_LARGE_REQUESTS",
        "sealed-memfd-v1",
        1), 0);

    UserApiClient client(
        "nord-write", executable, &loop);

    EXPECT_FALSE(client.request(
        "documents.export_text",
        {{"text", std::string(
            32 * 1024 * 1024 + 1, 'x')}},
        [](auto) {}));

    EXPECT_FALSE(client.isBusy());
}
