// SPDX-License-Identifier: BSD-3-Clause

#include "base/process.h"
#include "base/process_windows_spawn.h"
#include "base/event_loop.h"
#include "base/uuid.h"
#include "base/auto_reset.h"

#include <algorithm>
#include <array>
#include <csignal>
#include <thread>
#include <utility>

namespace nord::base {

using namespace std::chrono_literals;

namespace {

struct Handle
{
    HANDLE value = INVALID_HANDLE_VALUE;

    Handle() = default;
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    ~Handle() { reset(); }

    bool valid() const
    {
        return value && value != INVALID_HANDLE_VALUE;
    }

    void reset(HANDLE replacement = INVALID_HANDLE_VALUE)
    {
        if (valid())
            CloseHandle(value);

        value = replacement;
    }
};

struct Attributes
{
    LPPROC_THREAD_ATTRIBUTE_LIST list = nullptr;
    bool initialized = false;

    ~Attributes()
    {
        if (initialized)
            DeleteProcThreadAttributeList(list);

        if (list)
            HeapFree(GetProcessHeap(), 0, list);
    }

    bool configure(std::array<HANDLE, 3>& handles)
    {
        SIZE_T size = 0;

        InitializeProcThreadAttributeList(
            nullptr, 1, 0, &size);

        if (!size)
            return false;

        list = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(
            HeapAlloc(GetProcessHeap(), 0, size));

        if (!list)
            return false;

        initialized = InitializeProcThreadAttributeList(
            list, 1, 0, &size) != FALSE;

        return initialized &&
            UpdateProcThreadAttribute(
                list, 0,
                PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                handles.data(), sizeof(handles),
                nullptr, nullptr);
    }
};

struct Pipe
{
    Handle server;
    Handle event;

    OVERLAPPED operation{};
    std::array<char, 65536> buffer{};

    bool pending = false;

    ~Pipe() { close(); }

    bool open(bool input, Handle& child)
    {
        const auto id = Uuid::generate().toString();

        const std::wstring name =
            L"\\\\.\\pipe\\NordToolkit-" +
            std::wstring(id.begin(), id.end());

        server.reset(CreateNamedPipeW(
            name.c_str(),
            (input ? PIPE_ACCESS_OUTBOUND
                   : PIPE_ACCESS_INBOUND) |
                FILE_FLAG_OVERLAPPED |
                FILE_FLAG_FIRST_PIPE_INSTANCE,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE |
                PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
            1, 65536, 65536, 0, nullptr));

        if (!server.valid())
            return false;

        event.reset(CreateEventW(
            nullptr, TRUE, FALSE, nullptr));

        if (!event.valid())
            return false;

        SECURITY_ATTRIBUTES security{
            sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE
        };

        child.reset(CreateFileW(
            name.c_str(),
            input ? GENERIC_READ : GENERIC_WRITE,
            0, &security, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL |
                SECURITY_SQOS_PRESENT |
                SECURITY_IDENTIFICATION,
            nullptr));

        if (!child.valid())
            return false;

        prepare();

        if (ConnectNamedPipe(server.value, &operation))
            return true;

        const DWORD error = GetLastError();

        if (error == ERROR_PIPE_CONNECTED)
            return true;

        if (error == ERROR_IO_PENDING) {
            pending = true;
            close();
        }

        return false;
    }

    void prepare()
    {
        ResetEvent(event.value);

        operation = {};
        operation.hEvent = event.value;
    }

    void close()
    {
        if (server.valid() && pending) {
            CancelIoEx(server.value, &operation);

            DWORD transferred = 0;

            GetOverlappedResult(
                server.value, &operation,
                &transferred, TRUE);
        }

        pending = false;
        server.reset();
        event.reset();
    }

    // Reads a bounded amount per dispatch, so a child
    // producing continuous output cannot monopolize the UI.
    bool read(std::string& output, bool exited)
    {
        if (!server.valid())
            return true;

        for (int iteration = 0; iteration < 8; ++iteration) {
            DWORD count = 0;

            if (pending) {
                if (!GetOverlappedResult(
                        server.value, &operation,
                        &count, FALSE)) {
                    if (GetLastError() == ERROR_IO_INCOMPLETE
                        && !exited)
                        return false;

                    close();
                    return true;
                }

                pending = false;
            } else {
                prepare();

                if (!ReadFile(
                        server.value, buffer.data(),
                        static_cast<DWORD>(buffer.size()),
                        &count, &operation)) {

                    if (GetLastError() == ERROR_IO_PENDING) {
                        pending = true;

                        if (exited) {
                            close();
                            return true;
                        }

                        return false;
                    }

                    close();
                    return true;
                }
            }

            if (!count) {
                close();
                return true;
            }

            output.append(buffer.data(), count);
        }

        return false;
    }

    void write(std::string& queue, bool keepOpen)
    {
        if (!server.valid())
            return;

        DWORD count = 0;

        if (pending) {
            if (!GetOverlappedResult(
                    server.value, &operation,
                    &count, FALSE)) {

                if (GetLastError() == ERROR_IO_INCOMPLETE)
                    return;

                queue.clear();
                close();
                return;
            }

            pending = false;
            queue.erase(0, count);
        }

        if (queue.empty()) {
            if (!keepOpen)
                close();

            return;
        }

        const auto size = std::min(
            queue.size(), buffer.size());

        std::copy_n(
            queue.data(), size, buffer.data());

        prepare();

        if (!WriteFile(
                server.value, buffer.data(),
                static_cast<DWORD>(size),
                &count, &operation)) {

            if (GetLastError() == ERROR_IO_PENDING) {
                pending = true;
                return;
            }

            queue.clear();
            close();
            return;
        }

        queue.erase(0, count);

        if (queue.empty() && !keepOpen)
            close();
    }
};

bool forwardHandle(DWORD standard, Handle& result)
{
    HANDLE duplicate = nullptr;

    const HANDLE source = GetStdHandle(standard);

    if (source && source != INVALID_HANDLE_VALUE &&
        DuplicateHandle(
            GetCurrentProcess(), source,
            GetCurrentProcess(), &duplicate,
            0, TRUE, DUPLICATE_SAME_ACCESS)) {

        result.reset(duplicate);
        return true;
    }

    SECURITY_ATTRIBUTES security{
        sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE
    };

    result.reset(CreateFileW(
        L"NUL", GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        &security, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr));

    return result.valid();
}

} // namespace

struct Process::WindowsState
{
    Process* owner = nullptr;

    Handle process;

    Pipe input;
    Pipe output;
    Pipe error;

    std::string queuedInput;

    int timer = 0;
    int requestedSignal = 0;

    bool busy = false;
};

void dropOomProtection(const char*)
{
    // Linux oom_score_adj has no Windows equivalent.
}

Process::Process(EventLoop* loop)
    : m_loop(loop ? *loop : *EventLoop::current())
{
}

Process::~Process()
{
    auto state = std::move(m_windows);

    if (!state)
        return;

    state->owner = nullptr;

    if (state->timer)
        m_loop.stopTimer(state->timer);

    if (state->process.valid()) {
        if (WaitForSingleObject(
                state->process.value, 0) == WAIT_TIMEOUT) {

            if (TerminateProcess(state->process.value, 9))
                WaitForSingleObject(
                    state->process.value, INFINITE);
        }
    }

    state->input.close();
    state->output.close();
    state->error.close();
}

void Process::setWorkingDirectory(std::string directory)
{
    m_workingDirectory = std::move(directory);
}

void Process::setStandardInput(std::string data)
{
    m_input = std::move(data);
}

void Process::setStandardInputOpen(bool open)
{
    m_inputOpen = open;
}

void Process::setEnvironment(
    std::vector<std::string> environment)
{
    m_environment = std::move(environment);
}

void Process::setOutputForwarded(bool forwarded)
{
    m_outputForwarded = forwarded;
}

void Process::setStandardErrorForwarded(bool forwarded)
{
    m_errorForwarded = forwarded;
}

void Process::setInheritedFd(int fd)
{
    m_inheritedFd = fd;
}

void Process::setOomProtectionDropped(bool dropped)
{
    m_dropsOomProtection = dropped;
}

bool Process::start(
    const std::string& program,
    const std::vector<std::string>& arguments)
{
    if (isRunning() || m_inheritedFd >= 0)
        return false;

    auto state = std::make_shared<WindowsState>();

    Handle childInput;
    Handle childOutput;
    Handle childError;

    if (!state->input.open(true, childInput))
        return false;

    if (m_outputForwarded) {
        if (!forwardHandle(STD_OUTPUT_HANDLE, childOutput))
            return false;
    } else if (!state->output.open(false, childOutput)) {
        return false;
    }

    if (m_outputForwarded || m_errorForwarded) {
        if (!forwardHandle(STD_ERROR_HANDLE, childError))
            return false;
    } else if (!state->error.open(false, childError)) {
        return false;
    }

    std::array<HANDLE, 3> handles{
        childInput.value,
        childOutput.value,
        childError.value
    };

    Attributes attributes;

    if (!attributes.configure(handles))
        return false;

    STARTUPINFOEXW startup{};

    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = childInput.value;
    startup.StartupInfo.hStdOutput = childOutput.value;
    startup.StartupInfo.hStdError = childError.value;
    startup.lpAttributeList = attributes.list;

    PROCESS_INFORMATION process{};

    if (!windows::spawn(
            program, arguments,
            m_workingDirectory, m_environment,
            false,
            EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW,
            startup.StartupInfo, true, process))
        return false;

    CloseHandle(process.hThread);

    state->process.reset(process.hProcess);

    // Only the child should retain these pipe ends.
    childInput.reset();
    childOutput.reset();
    childError.reset();

    state->owner = this;
    state->queuedInput = std::move(m_input);

    m_input.clear();
    m_output.clear();
    m_error.clear();

    m_pid = process.dwProcessId;
    m_windows = state;

    std::weak_ptr<WindowsState> weak = state;

    state->timer = m_loop.startTimer(
        8ms, true, [weak] {
            if (auto current = weak.lock())
                Process::pollWindows(std::move(current));
        });

    return true;
}

bool Process::writeStandardInput(std::string_view data)
{
    if (!m_windows || !m_inputOpen ||
        !m_windows->input.server.valid())
        return false;

    m_windows->queuedInput.append(data);

    return true;
}

void Process::closeStandardInput()
{
    m_inputOpen = false;
}

void Process::pollWindows(
    std::shared_ptr<WindowsState> state)
{
    if (!state->owner || state->busy)
        return;

    AutoReset<bool> busy(state->busy, true);

    auto* owner = state->owner;

    const bool exited =
        WaitForSingleObject(
            state->process.value, 0) == WAIT_OBJECT_0;

    if (!exited) {
        state->input.write(
            state->queuedInput, owner->m_inputOpen);
    } else {
        state->input.close();
    }

    std::string out;
    std::string err;

    const bool outputDrained =
        state->output.read(out, exited);

    const bool errorDrained =
        state->error.read(err, exited);

    if (!out.empty()) {
        owner->m_output += out;

        if (auto callback = owner->onStandardOutput)
            callback(out);
    }

    if (!state->owner)
        return;

    if (!err.empty()) {
        owner->m_error += err;

        if (auto callback = owner->onStandardError)
            callback(err);
    }

    if (!state->owner ||
        !exited || !outputDrained || !errorDrained)
        return;

    DWORD code = 0;

    GetExitCodeProcess(state->process.value, &code);

    const bool crashed =
        state->requestedSignal != 0 ||
        (code & 0xf0000000u) == 0xc0000000u;

    const int result = state->requestedSignal
        ? state->requestedSignal
        : static_cast<int>(code);

    owner->m_loop.stopTimer(state->timer);

    state->timer = 0;
    state->owner = nullptr;

    state->process.reset();

    owner->m_pid = -1;
    owner->m_windows.reset();

    if (auto finished = owner->onFinished)
        finished(result, crashed);
}

bool Process::sendSignal(int signal)
{
    if (!m_windows || (signal != SIGTERM && signal != 9))
        return false;

    if (!TerminateProcess(
            m_windows->process.value,
            static_cast<UINT>(signal)))
        return false;

    m_windows->requestedSignal = signal;

    return true;
}

bool Process::terminate()
{
    return sendSignal(SIGTERM);
}

bool Process::kill()
{
    return sendSignal(9);
}

bool Process::waitForFinished(
    std::chrono::milliseconds timeout)
{
    auto state = m_windows;

    if (!state)
        return true;

    if (state->busy)
        return false;

    const auto deadline =
        std::chrono::steady_clock::now() + timeout;

    do {
        pollWindows(state);

        if (!state->owner)
            return true;

        const auto remaining =
            std::chrono::ceil<std::chrono::milliseconds>(
                deadline - std::chrono::steady_clock::now());

        if (remaining <= 0ms)
            return false;

        std::this_thread::sleep_for(
            std::min(remaining, 8ms));
    } while (true);
}

pid_t Process::startDetached(
    const std::string& program,
    const std::vector<std::string>& arguments,
    const std::string& workingDirectory,
    const std::vector<std::string>& environment)
{
    STARTUPINFOW startup{};

    startup.cb = sizeof(startup);

    PROCESS_INFORMATION process{};

    if (!windows::spawn(
            program, arguments, workingDirectory,
            environment, true,
            DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP,
            startup, false, process))
        return -1;

    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return process.dwProcessId;
}

} // namespace nord::base
