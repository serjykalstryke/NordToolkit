// SPDX-License-Identifier: BSD-3-Clause

#include "base/process_macos_spawn.h"
#include "base/process.h"

#include <array>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <crt_externs.h>
#include <spawn.h>
#include <unistd.h>

namespace nord::base::detail {

namespace {

struct SpawnResources
{
    posix_spawn_file_actions_t actions{};
    posix_spawnattr_t attributes{};

    bool actionsReady = false;
    bool attributesReady = false;

    std::array<int, 4> descriptors{-1, -1, -1, -1};

    ~SpawnResources()
    {
        if (actionsReady)
            posix_spawn_file_actions_destroy(&actions);

        if (attributesReady)
            posix_spawnattr_destroy(&attributes);

        for (const int fd : descriptors) {
            if (fd >= 0)
                ::close(fd);
        }
    }
};

} // namespace

int spawnMacProcess(
    const std::string& program,
    const std::vector<std::string>& arguments,
    const MacSpawnOptions& options,
    pid_t& pid)
{
    pid = -1;

    if (program.empty())
        return EINVAL;

    SpawnResources resources;

    int result =
        posix_spawn_file_actions_init(&resources.actions);

    if (result)
        return result;

    resources.actionsReady = true;

    result = posix_spawnattr_init(&resources.attributes);

    if (result)
        return result;

    resources.attributesReady = true;

    sigset_t empty;
    sigset_t defaults;

    sigemptyset(&empty);
    sigfillset(&defaults);
    sigdelset(&defaults, SIGKILL);
    sigdelset(&defaults, SIGSTOP);

    result = posix_spawnattr_setsigmask(
        &resources.attributes, &empty);

    if (result)
        return result;

    result = posix_spawnattr_setsigdefault(
        &resources.attributes, &defaults);

    if (result)
        return result;

    short flags =
        POSIX_SPAWN_CLOEXEC_DEFAULT |
        POSIX_SPAWN_SETSIGMASK |
        POSIX_SPAWN_SETSIGDEF;

    if (options.newSession) {
#ifdef POSIX_SPAWN_SETSID
        flags |= POSIX_SPAWN_SETSID;
#else
        return ENOTSUP;
#endif
    }

    result = posix_spawnattr_setflags(
        &resources.attributes, flags);

    if (result)
        return result;

    const std::array<int, 4> sources{
        options.input,
        options.output,
        options.error,
        options.inherited
    };

    const std::array<int, 4> destinations{
        STDIN_FILENO,
        STDOUT_FILENO,
        STDERR_FILENO,
        Process::kInheritedFd
    };

    // Duplicate descriptors above all destination numbers.
    // This prevents collisions between file actions.
    for (size_t i = 0; i < sources.size(); ++i) {
        if (sources[i] < 0)
            continue;

        resources.descriptors[i] =
            fcntl(sources[i], F_DUPFD_CLOEXEC, 10);

        if (resources.descriptors[i] < 0)
            return errno;
    }

    for (size_t i = 0; i < sources.size(); ++i) {
        if (resources.descriptors[i] >= 0) {
            result = posix_spawn_file_actions_adddup2(
                &resources.actions,
                resources.descriptors[i],
                destinations[i]);

            if (result)
                return result;
        } else if (i < 3) {
            // Preserve existing standard streams explicitly.
            if (fcntl(destinations[i], F_GETFD) >= 0) {
                result =
                    posix_spawn_file_actions_addinherit_np(
                        &resources.actions,
                        destinations[i]);

                if (result)
                    return result;
            }
        }
    }

    if (!options.workingDirectory.empty()) {
        result = posix_spawn_file_actions_addchdir_np(
            &resources.actions,
            options.workingDirectory.c_str());

        if (result)
            return result;
    }

    std::vector<char*> argv;

    argv.push_back(const_cast<char*>(program.c_str()));

    for (const auto& argument : arguments)
        argv.push_back(const_cast<char*>(argument.c_str()));

    argv.push_back(nullptr);

    std::vector<char*> environment;

    for (const auto& entry : options.environment)
        environment.push_back(const_cast<char*>(entry.c_str()));

    environment.push_back(nullptr);

    char** envp = options.environment.empty()
        ? *_NSGetEnviron()
        : environment.data();

    pid_t child = -1;

    result = posix_spawnp(
        &child,
        program.c_str(),
        &resources.actions,
        &resources.attributes,
        argv.data(),
        envp);

    if (!result)
        pid = child;

    return result;
}

} // namespace nord::base::detail
