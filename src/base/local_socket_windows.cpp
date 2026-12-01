// SPDX-License-Identifier: BSD-3-Clause

#include "base/local_socket.h"
#include "base/event_loop.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <bcrypt.h>
#include <sddl.h>
#include <io.h>
#include <fcntl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <utility>
#include <vector>

namespace nord::base {

using namespace std::chrono_literals;

namespace {

struct Endpoint
{
    std::wstring name;
    std::wstring security;
};

Endpoint endpoint(const std::string& path)
{
    if (path.empty() ||
        path.size() > 32768 ||
        path.find('\0') != std::string::npos)
        return {};

    HANDLE token = nullptr;

    if (!OpenProcessToken(
            GetCurrentProcess(), TOKEN_QUERY, &token))
        return {};

    DWORD size = 0;

    GetTokenInformation(
        token, TokenUser, nullptr, 0, &size);

    std::vector<unsigned char> bytes(size);

    const bool obtained = size &&
        GetTokenInformation(
            token, TokenUser,
            bytes.data(), size, &size);

    CloseHandle(token);

    if (!obtained)
        return {};

    const auto* user =
        reinterpret_cast<const TOKEN_USER*>(bytes.data());

    LPWSTR rawSid = nullptr;

    if (!ConvertSidToStringSidW(
            user->User.Sid, &rawSid))
        return {};

    const std::wstring sid(rawSid);

    LocalFree(rawSid);

    std::string key(sid.begin(), sid.end());
    key += ':';
    key += path;

    BCRYPT_ALG_HANDLE algorithm = nullptr;

    if (BCryptOpenAlgorithmProvider(
            &algorithm, BCRYPT_SHA256_ALGORITHM,
            nullptr, 0) != 0)
        return {};

    std::array<unsigned char, 32> digest{};

    const auto status = BCryptHash(
        algorithm, nullptr, 0,
        reinterpret_cast<PUCHAR>(key.data()),
        static_cast<ULONG>(key.size()),
        digest.data(),
        static_cast<ULONG>(digest.size()));

    BCryptCloseAlgorithmProvider(algorithm, 0);

    if (status != 0)
        return {};

    Endpoint result;

    result.name = L"\\\\.\\pipe\\NordToolkit-";

    constexpr wchar_t hex[] = L"0123456789abcdef";

    for (auto byte : digest) {
        result.name += hex[byte >> 4];
        result.name += hex[byte & 15];
    }

    result.security =
        L"D:P(A;;GA;;;SY)(A;;GA;;;" + sid + L")";

    return result;
}

std::string errorText(DWORD error)
{
    return "Windows pipe error " + std::to_string(error);
}

bool disconnected(DWORD error)
{
    return error == ERROR_BROKEN_PIPE ||
           error == ERROR_PIPE_NOT_CONNECTED ||
           error == ERROR_NO_DATA;
}

HANDLE nativeHandle(int fd)
{
    return reinterpret_cast<HANDLE>(_get_osfhandle(fd));
}

int descriptor(HANDLE handle)
{
    if (handle == INVALID_HANDLE_VALUE)
        return -1;

    const int fd = _open_osfhandle(
        reinterpret_cast<intptr_t>(handle),
        _O_RDWR | _O_BINARY | _O_NOINHERIT);

    if (fd < 0)
        CloseHandle(handle);

    return fd;
}

struct Operation
{
    HANDLE event = CreateEventW(
        nullptr, TRUE, FALSE, nullptr);

    OVERLAPPED value{};
    bool pending = false;

    std::array<char, 65536> buffer{};

    ~Operation()
    {
        if (event)
            CloseHandle(event);
    }

    void prepare()
    {
        ResetEvent(event);
        value = {};
        value.hEvent = event;
    }

    void cancel(HANDLE handle)
    {
        if (!pending)
            return;

        CancelIoEx(handle, &value);

        DWORD count = 0;

        GetOverlappedResult(
            handle, &value, &count, TRUE);

        pending = false;
    }
};

} // namespace

struct LocalSocket::WindowsState
{
    int fd = -1;

    Operation input;
    Operation output;

    ~WindowsState() { close(); }

    void close()
    {
        if (fd < 0)
            return;

        const auto handle = nativeHandle(fd);

        input.cancel(handle);
        output.cancel(handle);

        _close(fd);
        fd = -1;
    }
};

struct LocalServer::WindowsState
{
    int fd = -1;
    Operation connection;

    ~WindowsState()
    {
        if (fd >= 0) {
            connection.cancel(nativeHandle(fd));
            _close(fd);
        }
    }

    bool open(const Endpoint& address, bool first)
    {
        if (address.name.empty() || !connection.event)
            return false;

        PSECURITY_DESCRIPTOR security = nullptr;

        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
                address.security.c_str(),
                SDDL_REVISION_1,
                &security, nullptr))
            return false;

        SECURITY_ATTRIBUTES attributes{
            sizeof(SECURITY_ATTRIBUTES),
            security, FALSE
        };

        const HANDLE pipe = CreateNamedPipeW(
            address.name.c_str(),
            PIPE_ACCESS_DUPLEX |
                FILE_FLAG_OVERLAPPED |
                (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
            PIPE_TYPE_BYTE |
                PIPE_READMODE_BYTE |
                PIPE_WAIT |
                PIPE_REJECT_REMOTE_CLIENTS,
            PIPE_UNLIMITED_INSTANCES,
            65536, 65536, 0, &attributes);

        LocalFree(security);

        fd = descriptor(pipe);

        if (fd < 0)
            return false;

        connection.prepare();

        if (ConnectNamedPipe(
                nativeHandle(fd), &connection.value))
            return true;

        const DWORD error = GetLastError();

        if (error == ERROR_PIPE_CONNECTED)
            return true;

        if (error == ERROR_IO_PENDING) {
            connection.pending = true;
            return true;
        }

        return false;
    }

    int release()
    {
        return std::exchange(fd, -1);
    }
};

LocalSocket::LocalSocket(EventLoop* loop)
    : m_loop(loop ? *loop : *EventLoop::current())
{
}

LocalSocket::~LocalSocket()
{
    *m_alive = false;
    abort();
}

bool LocalSocket::connectToPath(const std::string& path)
{
    abort();
    m_input.clear();
    m_error.clear();

    const auto address = endpoint(path);

    if (address.name.empty()) {
        m_error = "Invalid local endpoint";
        return false;
    }

    const HANDLE pipe = CreateFileW(
        address.name.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0, nullptr, OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED |
            SECURITY_SQOS_PRESENT |
            SECURITY_IDENTIFICATION,
        nullptr);

    if (pipe == INVALID_HANDLE_VALUE) {
        m_error = ::nord::base::errorText(GetLastError());
        return false;
    }

    return adopt(descriptor(pipe));
}

bool LocalSocket::adopt(int fd)
{
    abort();
    m_input.clear();
    m_error.clear();

    if (fd < 0)
        return false;

    auto state = std::make_shared<WindowsState>();

    state->fd = fd;

    if (!state->input.event || !state->output.event ||
        GetFileType(nativeHandle(fd)) != FILE_TYPE_PIPE) {
        m_error = "Invalid pipe descriptor";
        return false;
    }

    m_windows = state;
    m_fd = fd;

    m_watch = m_loop.startTimer(
        8ms, true, [this] { handleEvents(0); });

    if (!m_watch) {
        abort();
        return false;
    }

    return true;
}

bool LocalSocket::write(std::string_view bytes)
{
    if (!isConnected())
        return false;

    m_output.append(bytes);
    return true;
}

std::string LocalSocket::readAll()
{
    return std::exchange(m_input, {});
}

void LocalSocket::abort()
{
    if (m_watch)
        m_loop.stopTimer(m_watch);

    m_watch = 0;

    if (m_windows)
        m_windows->close();

    m_windows.reset();
    m_fd = -1;
    m_output.clear();
}

void LocalSocket::fail(int error)
{
    m_error = ::nord::base::errorText(
        static_cast<DWORD>(error));

    abort();

    if (auto callback = onError)
        callback();
}

void LocalSocket::handleEvents(uint32_t)
{
    auto state = m_windows;
    auto alive = m_alive;

    if (!state)
        return;

    const HANDLE handle = nativeHandle(state->fd);

    auto& input = state->input;
    auto& output = state->output;

    DWORD failure = 0;
    bool received = false;

    // Bound work per iteration to keep the UI responsive.
    for (int i = 0; i < 8; ++i) {
        DWORD count = 0;

        if (input.pending) {
            if (!GetOverlappedResult(
                    handle, &input.value,
                    &count, FALSE)) {

                const DWORD error = GetLastError();

                if (error == ERROR_IO_INCOMPLETE)
                    break;

                input.pending = false;
                failure = error;
                break;
            }

            input.pending = false;
        } else {
            input.prepare();

            if (!ReadFile(
                    handle, input.buffer.data(),
                    static_cast<DWORD>(input.buffer.size()),
                    &count, &input.value)) {

                const DWORD error = GetLastError();

                if (error == ERROR_IO_PENDING)
                    input.pending = true;
                else
                    failure = error;

                break;
            }
        }

        if (count) {
            m_input.append(input.buffer.data(), count);
            received = true;
        } else {
            break;
        }
    }

    if (received) {
        if (auto callback = onReadyRead)
            callback();

        if (!*alive || m_windows != state)
            return;
    }

    if (!failure && output.pending) {
        DWORD count = 0;

        if (GetOverlappedResult(
                handle, &output.value, &count, FALSE)) {

            output.pending = false;
            m_output.erase(0, count);
        } else {
            const DWORD error = GetLastError();

            if (error != ERROR_IO_INCOMPLETE) {
                output.pending = false;
                failure = error;
            }
        }
    }

    if (!failure && !output.pending && !m_output.empty()) {
        const auto count = std::min(
            m_output.size(), output.buffer.size());

        std::copy_n(
            m_output.data(), count, output.buffer.data());

        output.prepare();

        DWORD written = 0;

        if (WriteFile(
                handle, output.buffer.data(),
                static_cast<DWORD>(count),
                &written, &output.value)) {

            m_output.erase(0, written);
        } else {
            const DWORD error = GetLastError();

            if (error == ERROR_IO_PENDING)
                output.pending = true;
            else
                failure = error;
        }
    }

    if (failure) {
        if (disconnected(failure)) {
            abort();

            if (auto callback = onDisconnected)
                callback();
        } else {
            fail(static_cast<int>(failure));
        }
    }
}

LocalServer::LocalServer(EventLoop* loop)
    : m_loop(loop ? *loop : *EventLoop::current())
{
}

LocalServer::~LocalServer()
{
    *m_alive = false;
    close();
}

bool LocalServer::listen(const std::string& path)
{
    close();
    m_error.clear();

    auto state = std::make_shared<WindowsState>();

    if (!state->open(endpoint(path), true)) {
        m_error = "Cannot create local pipe endpoint";
        return false;
    }

    m_windows = state;
    m_fd = state->fd;
    m_path = path;

    m_watch = m_loop.startTimer(
        8ms, true, [this] { acceptPending(); });

    if (!m_watch) {
        close();
        return false;
    }

    return true;
}

void LocalServer::close()
{
    if (m_watch)
        m_loop.stopTimer(m_watch);

    m_watch = 0;
    m_windows.reset();
    m_fd = -1;
    m_path.clear();
}

void LocalServer::acceptPending()
{
    auto state = m_windows;

    if (!state)
        return;

    bool connected = true;

    if (state->connection.pending) {
        DWORD count = 0;

        if (!GetOverlappedResult(
                nativeHandle(state->fd),
                &state->connection.value,
                &count, FALSE)) {

            const DWORD error = GetLastError();

            if (error == ERROR_IO_INCOMPLETE)
                return;

            connected = false;
        }

        state->connection.pending = false;
    }

    // Keep the endpoint listening before handing the
    // accepted connection to application code.
    auto next = std::make_shared<WindowsState>();

    if (!next->open(endpoint(m_path), false)) {
        close();
        m_error = "Cannot renew local pipe listener";
        return;
    }

    m_windows = next;
    m_fd = next->fd;

    if (!connected)
        return;

    const int client = state->release();

    if (auto callback = onNewConnection)
        callback(client);
    else
        _close(client);
}

} // namespace nord::base
