// SPDX-License-Identifier: BSD-3-Clause

#include "base/local_socket.h"
#include "base/event_loop.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <utility>
#include <unistd.h>

namespace nord::base {

using namespace std::chrono_literals;

namespace {

bool makeAddress(const std::string& path,
                 sockaddr_un& address)
{
    if (path.empty() ||
        path.size() >= sizeof(address.sun_path) ||
        path.find('\0') != std::string::npos) {
        errno = EINVAL;
        return false;
    }

    address = {};
    address.sun_family = AF_UNIX;

    std::memcpy(address.sun_path,
                path.c_str(), path.size() + 1);

    address.sun_len = static_cast<unsigned char>(
        offsetof(sockaddr_un, sun_path) +
        path.size() + 1);

    return true;
}

bool configureSocket(int fd)
{
    const int descriptorFlags = fcntl(fd, F_GETFD);
    const int statusFlags = fcntl(fd, F_GETFL);
    const int enabled = 1;

    return descriptorFlags >= 0 &&
           statusFlags >= 0 &&
           fcntl(fd, F_SETFD,
                 descriptorFlags | FD_CLOEXEC) == 0 &&
           fcntl(fd, F_SETFL,
                 statusFlags | O_NONBLOCK) == 0 &&
           setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE,
                      &enabled, sizeof(enabled)) == 0;
}

int createSocket()
{
    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);

    if (fd < 0)
        return -1;

    if (!configureSocket(fd)) {
        const int error = errno;
        ::close(fd);
        errno = error;
        return -1;
    }

    return fd;
}

bool sameSocket(const std::string& path,
                uint64_t device,
                uint64_t inode)
{
    struct stat current{};

    return lstat(path.c_str(), &current) == 0 &&
           S_ISSOCK(current.st_mode) &&
           uint64_t(current.st_dev) == device &&
           uint64_t(current.st_ino) == inode;
}

} // namespace

LocalSocket::LocalSocket(EventLoop* loop)
    : m_loop(loop ? *loop : *EventLoop::current())
{
}

LocalSocket::~LocalSocket()
{
    abort();
}

bool LocalSocket::connectToPath(
    const std::string& path)
{
    abort();
    m_error.clear();

    sockaddr_un address{};

    if (!makeAddress(path, address)) {
        m_error = std::strerror(errno);
        return false;
    }

    const int fd = createSocket();

    if (fd < 0) {
        m_error = std::strerror(errno);
        return false;
    }

    if (::connect(
            fd,
            reinterpret_cast<const sockaddr*>(&address),
            address.sun_len) != 0) {

        m_error = std::strerror(errno);
        ::close(fd);
        return false;
    }

    return adopt(fd);
}

bool LocalSocket::adopt(int fd)
{
    abort();
    m_error.clear();
    m_input.clear();

    if (fd < 0)
        return false;

    if (!configureSocket(fd)) {
        m_error = std::strerror(errno);
        ::close(fd);
        return false;
    }

    m_fd = fd;
    m_alive = std::make_shared<bool>(true);

    std::weak_ptr<bool> alive = m_alive;

    m_watch = m_loop.startTimer(
        8ms, true, [this, alive] {
            if (auto token = alive.lock();
                token && *token)
                handleEvents(0);
        });

    return true;
}

bool LocalSocket::write(std::string_view bytes)
{
    if (m_fd < 0)
        return false;

    m_output.append(bytes);
    return flush();
}

std::string LocalSocket::readAll()
{
    return std::exchange(m_input, {});
}

void LocalSocket::abort()
{
    *m_alive = false;

    if (m_watch)
        m_loop.stopTimer(m_watch);

    m_watch = 0;

    if (m_fd >= 0)
        ::close(std::exchange(m_fd, -1));

    m_output.clear();
}

void LocalSocket::fail(int error)
{
    m_error = std::strerror(error);

    abort();

    if (auto callback = onError)
        callback();
}

bool LocalSocket::flush()
{
    size_t sent = 0;

    // Bound work per dispatch to preserve UI responsiveness.
    for (int i = 0;
         i < 8 && sent < m_output.size();
         ++i) {

        const size_t size =
            std::min(m_output.size() - sent,
                     size_t(65536));

        const ssize_t n = ::send(
            m_fd, m_output.data() + sent, size, 0);

        if (n > 0) {
            sent += size_t(n);
            continue;
        }

        if (n < 0 && errno == EINTR)
            continue;

        if (n < 0 &&
            (errno == EAGAIN || errno == EWOULDBLOCK))
            break;

        const int error = n < 0 ? errno : EPIPE;

        m_output.erase(0, sent);

        // Deliver errors asynchronously, not from write().
        std::weak_ptr<bool> alive = m_alive;

        m_loop.post([this, alive, error] {
            if (auto token = alive.lock();
                token && *token)
                fail(error);
        });

        return false;
    }

    m_output.erase(0, sent);
    return true;
}

void LocalSocket::updateWatch()
{
    // The portable event loop uses timer-driven polling.
}

void LocalSocket::handleEvents(uint32_t)
{
    const auto alive = m_alive;

    if (!flush())
        return;

    bool received = false;
    bool closed = false;
    int error = 0;

    char buffer[65536];

    for (int i = 0; i < 8; ++i) {
        const ssize_t n =
            ::recv(m_fd, buffer, sizeof(buffer), 0);

        if (n > 0) {
            m_input.append(buffer, size_t(n));
            received = true;
            continue;
        }

        if (n < 0 && errno == EINTR)
            continue;

        if (n < 0 &&
            (errno == EAGAIN || errno == EWOULDBLOCK))
            break;

        if (n < 0)
            error = errno;
        else
            closed = true;

        break;
    }

    if (received) {
        if (auto callback = onReadyRead)
            callback();
    }

    // The callback may destroy, abort or reconnect the socket.
    if (!*alive)
        return;

    if (error) {
        fail(error);
        return;
    }

    if (closed) {
        abort();

        if (auto callback = onDisconnected)
            callback();
    }
}

LocalServer::LocalServer(EventLoop* loop)
    : m_loop(loop ? *loop : *EventLoop::current())
{
}

LocalServer::~LocalServer()
{
    close();
}

bool LocalServer::listen(const std::string& path)
{
    close();
    m_error.clear();

    sockaddr_un address{};

    if (!makeAddress(path, address)) {
        m_error = std::strerror(errno);
        return false;
    }

    struct stat previous{};

    if (lstat(path.c_str(), &previous) == 0) {
        // Never replace regular files, symlinks, or sockets
        // belonging to another user.
        if (!S_ISSOCK(previous.st_mode) ||
            previous.st_uid != geteuid()) {
            m_error = std::strerror(EADDRINUSE);
            return false;
        }

        const int probe = createSocket();

        if (probe < 0) {
            m_error = std::strerror(errno);
            return false;
        }

        const int result = ::connect(
            probe,
            reinterpret_cast<const sockaddr*>(&address),
            address.sun_len);

        const int error = errno;

        ::close(probe);

        // Only ECONNREFUSED indicates a potentially stale socket.
        // Permission failures or a full backlog are not stale.
        if (result == 0 || error != ECONNREFUSED) {
            m_error = std::strerror(EADDRINUSE);
            return false;
        }

        if (!sameSocket(path,
                        uint64_t(previous.st_dev),
                        uint64_t(previous.st_ino)) ||
            ::unlink(path.c_str()) != 0) {
            m_error = "Socket endpoint changed or cannot be removed";
            return false;
        }
    } else if (errno != ENOENT) {
        m_error = std::strerror(errno);
        return false;
    }

    const int fd = createSocket();

    if (fd < 0) {
        m_error = std::strerror(errno);
        return false;
    }

    if (::bind(
            fd,
            reinterpret_cast<const sockaddr*>(&address),
            address.sun_len) != 0) {

        m_error = std::strerror(errno);
        ::close(fd);
        return false;
    }

    struct stat created{};

    if (lstat(path.c_str(), &created) != 0 ||
        !S_ISSOCK(created.st_mode)) {
        m_error = "Bound socket endpoint unavailable";
        ::close(fd);
        return false;
    }

    if (::listen(fd, SOMAXCONN) != 0) {
        m_error = std::strerror(errno);

        if (sameSocket(path,
                       uint64_t(created.st_dev),
                       uint64_t(created.st_ino)))
            ::unlink(path.c_str());

        ::close(fd);
        return false;
    }

    m_fd = fd;
    m_path = path;
    m_socketDevice = uint64_t(created.st_dev);
    m_socketInode = uint64_t(created.st_ino);

    m_alive = std::make_shared<bool>(true);
    std::weak_ptr<bool> alive = m_alive;

    m_watch = m_loop.startTimer(
        8ms, true, [this, alive] {
            if (auto token = alive.lock();
                token && *token)
                acceptPending();
        });

    return true;
}

void LocalServer::close()
{
    *m_alive = false;

    if (m_watch)
        m_loop.stopTimer(m_watch);

    m_watch = 0;

    if (m_fd < 0)
        return;

    if (sameSocket(m_path,
                   m_socketDevice,
                   m_socketInode))
        ::unlink(m_path.c_str());

    ::close(std::exchange(m_fd, -1));

    m_path.clear();
    m_socketDevice = 0;
    m_socketInode = 0;
}

void LocalServer::acceptPending()
{
    const auto alive = m_alive;

    // Bound the number of accepts per event-loop dispatch.
    for (int i = 0; i < 32; ++i) {
        const int client =
            ::accept(m_fd, nullptr, nullptr);

        if (client < 0) {
            if (errno == EINTR ||
                errno == ECONNABORTED)
                continue;

            if (errno != EAGAIN &&
                errno != EWOULDBLOCK)
                m_error = std::strerror(errno);

            return;
        }

        if (!configureSocket(client)) {
            ::close(client);
            continue;
        }

        if (auto callback = onNewConnection)
            callback(client);
        else
            ::close(client);

        // The callback may destroy or restart the server.
        if (!*alive)
            return;
    }
}

} // namespace nord::base
