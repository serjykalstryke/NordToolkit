// SPDX-License-Identifier: BSD-3-Clause

#include "base/process.h"
#include "base/process_macos_spawn.h"
#include "base/event_loop.h"
#include "base/file.h"
#include "base/auto_reset.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <crt_externs.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <thread>
#include <utility>
#include <unistd.h>

namespace nord::base {

using namespace std::chrono_literals;

namespace {

struct Descriptor
{
    int fd = -1;

    Descriptor() = default;
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;

    ~Descriptor() { close(); }

    void close()
    {
        if (fd >= 0)
            ::close(std::exchange(fd, -1));
    }
};

bool openPipe(
    Descriptor& parent,
    Descriptor& child,
    bool input)
{
    int ends[2];

    if (::pipe(ends) != 0)
        return false;

    // Keep pipe descriptors away from standard streams
    // and the explicitly inherited descriptor.
    int first = fcntl(ends[0], F_DUPFD_CLOEXEC, 10);
    int second = fcntl(ends[1], F_DUPFD_CLOEXEC, 10);

    ::close(ends[0]);
    ::close(ends[1]);

    if (first < 0 || second < 0) {
        if (first >= 0)
            ::close(first);
        if (second >= 0)
            ::close(second);
        return false;
    }

    parent.fd = input ? second : first;
    child.fd = input ? first : second;

    const int flags = fcntl(parent.fd, F_GETFL);

    return flags >= 0 &&
        fcntl(parent.fd, F_SETFL,
              flags | O_NONBLOCK) == 0;
}

void reapChild(pid_t pid)
{
    while (waitpid(pid, nullptr, 0) < 0
           && errno == EINTR) {}
}

bool readPipe(
    Descriptor& pipe,
    std::string& output,
    bool exited)
{
    if (pipe.fd < 0)
        return true;

    char buffer[65536];

    for (int i = 0; i < 8; ++i) {
        const ssize_t n =
            ::read(pipe.fd, buffer, sizeof(buffer));

        if (n > 0) {
            output.append(buffer, size_t(n));
            continue;
        }

        if (n < 0 && errno == EINTR)
            continue;

        if (n < 0 &&
            (errno == EAGAIN || errno == EWOULDBLOCK)
            && !exited)
            return false;

        pipe.close();
        return true;
    }

    return false;
}

void writePipe(
    Descriptor& pipe,
    std::string& input,
    size_t& offset,
    bool keepOpen)
{
    if (pipe.fd < 0)
        return;

    for (int i = 0;
         i < 8 && offset < input.size();
         ++i) {

        const auto size = std::min(
            input.size() - offset, size_t(65536));

        const ssize_t n = file::writeWithoutSigpipe(
            pipe.fd, input.data() + offset, size);

        if (n > 0) {
            offset += size_t(n);
            continue;
        }

        if (n < 0 && errno == EINTR)
            continue;

        if (n < 0 &&
            (errno == EAGAIN || errno == EWOULDBLOCK))
            return;

        input.clear();
        offset = 0;
        pipe.close();
        return;
    }

    if (offset == input.size()) {
        input.clear();
        offset = 0;

        if (!keepOpen)
            pipe.close();
    }
}

} // namespace

struct Process::MacState
{
    Process* owner = nullptr;
    pid_t child = -1;

    Descriptor input;
    Descriptor output;
    Descriptor error;

    std::string queuedInput;
    size_t inputOffset = 0;

    int timer = 0;
    int status = 0;

    bool exited = false;
    bool statusKnown = false;
    bool busy = false;
};

void dropOomProtection(const char*)
{
    // Linux oom_score_adj has no macOS equivalent.
}

Process::Process(EventLoop* loop)
    : m_loop(loop ? *loop : *EventLoop::current())
{
}

Process::~Process()
{
    auto state = std::move(m_mac);

    if (!state)
        return;

    state->owner = nullptr;

    if (state->timer)
        m_loop.stopTimer(state->timer);

    if (state->child > 0) {
        ::kill(state->child, SIGKILL);
        reapChild(state->child);
        state->child = -1;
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
    if (isRunning())
        return false;

    auto state = std::make_shared<MacState>();

    Descriptor childInput;
    Descriptor childOutput;
    Descriptor childError;

    if (!openPipe(state->input, childInput, true))
        return false;

    if (!m_outputForwarded &&
        !openPipe(state->output, childOutput, false))
        return false;

    if (!m_outputForwarded && !m_errorForwarded &&
        !openPipe(state->error, childError, false))
        return false;

    detail::MacSpawnOptions options;

    options.workingDirectory = m_workingDirectory;
    options.environment = m_environment;
    options.input = childInput.fd;
    options.output = childOutput.fd;
    options.error = childError.fd;
    options.inherited = m_inheritedFd;

    pid_t child = -1;

    const int result = detail::spawnMacProcess(
        program, arguments, options, child);

    if (result) {
        errno = result;
        return false;
    }

    childInput.close();
    childOutput.close();
    childError.close();

    state->owner = this;
    state->child = child;
    state->queuedInput = std::move(m_input);

    m_input.clear();
    m_output.clear();
    m_error.clear();

    m_pid = child;
    m_mac = state;

    if (state->queuedInput.empty() && !m_inputOpen)
        state->input.close();

    std::weak_ptr<MacState> weak = state;

    state->timer = m_loop.startTimer(
        8ms, true, [weak] {
            if (auto current = weak.lock())
                Process::pollMac(std::move(current));
        });

    return true;
}

bool Process::writeStandardInput(std::string_view data)
{
    if (!m_mac || !m_inputOpen ||
        m_mac->input.fd < 0 || m_mac->exited)
        return false;

    auto& state = *m_mac;

    state.queuedInput.erase(0, state.inputOffset);
    state.inputOffset = 0;
    state.queuedInput.append(data);

    return true;
}

void Process::closeStandardInput()
{
    m_inputOpen = false;
}

void Process::pollMac(std::shared_ptr<MacState> state)
{
    if (!state->owner || state->busy)
        return;

    AutoReset<bool> busy(state->busy, true);

    auto* owner = state->owner;

    if (!state->exited) {
        int status = 0;

        const pid_t result =
            waitpid(state->child, &status, WNOHANG);

        if (result == state->child ||
            (result < 0 && errno != EINTR)) {

            state->statusKnown = result == state->child;
            state->status = status;
            state->exited = true;

            // Never signal a PID after reaping it.
            state->child = -1;
            state->input.close();
        }
    }

    if (!state->exited)
        writePipe(
            state->input,
            state->queuedInput,
            state->inputOffset,
            owner->m_inputOpen);

    std::string out;
    std::string err;

    const bool outputDrained =
        readPipe(state->output, out, state->exited);

    const bool errorDrained =
        readPipe(state->error, err, state->exited);

    if (!out.empty()) {
        owner->m_output.append(out);

        if (auto callback = owner->onStandardOutput)
            callback(out);
    }

    // Callbacks are allowed to destroy the Process.
    if (!state->owner)
        return;

    if (!err.empty()) {
        owner->m_error.append(err);

        if (auto callback = owner->onStandardError)
            callback(err);
    }

    if (!state->owner || !state->exited ||
        !outputDrained || !errorDrained)
        return;

    int result = -1;
    bool crashed = true;

    if (state->statusKnown) {
        if (WIFEXITED(state->status)) {
            result = WEXITSTATUS(state->status);
            crashed = false;
        } else if (WIFSIGNALED(state->status)) {
            result = WTERMSIG(state->status);
        }
    }

    owner->m_loop.stopTimer(state->timer);

    state->timer = 0;
    state->owner = nullptr;

    owner->m_pid = -1;
    owner->m_mac.reset();

    if (auto callback = owner->onFinished)
        callback(result, crashed);
}

bool Process::sendSignal(int signal)
{
    return m_mac && m_mac->child > 0 &&
        ::kill(m_mac->child, signal) == 0;
}

bool Process::terminate()
{
    return sendSignal(SIGTERM);
}

bool Process::kill()
{
    return sendSignal(SIGKILL);
}

bool Process::waitForFinished(
    std::chrono::milliseconds timeout)
{
    auto state = m_mac;

    if (!state)
        return true;

    if (state->busy)
        return false;

    const auto deadline =
        std::chrono::steady_clock::now() + timeout;

    for (;;) {
        pollMac(state);

        if (!state->owner)
            return true;

        const auto remaining =
            std::chrono::ceil<std::chrono::milliseconds>(
                deadline -
                std::chrono::steady_clock::now());

        if (remaining <= 0ms)
            return false;

        std::this_thread::sleep_for(
            std::min(remaining, 8ms));
    }
}

pid_t Process::startDetached(
    const std::string& program,
    const std::vector<std::string>& arguments,
    const std::string& workingDirectory,
    const std::vector<std::string>& environment)
{
    detail::MacSpawnOptions options;

    options.workingDirectory = workingDirectory;
    options.newSession = true;

    if (!environment.empty()) {
        for (char** entry = *_NSGetEnviron();
             entry && *entry; ++entry) {

            const std::string_view current(*entry);

            const auto name =
                current.substr(0, current.find('=') + 1);

            const bool overridden = std::any_of(
                environment.begin(), environment.end(),
                [name](const std::string& replacement) {
                    return replacement.starts_with(name);
                });

            if (!overridden)
                options.environment.emplace_back(current);
        }

        options.environment.insert(
            options.environment.end(),
            environment.begin(),
            environment.end());
    }

    pid_t child = -1;

    const int result = detail::spawnMacProcess(
        program, arguments, options, child);

    if (result) {
        errno = result;
        return -1;
    }

    // Collect detached children even when there is no event loop.
    try {
        std::thread([child] {
            reapChild(child);
        }).detach();
    } catch (...) {
        ::kill(child, SIGKILL);
        reapChild(child);
        return -1;
    }

    return child;
}

} // namespace nord::base
