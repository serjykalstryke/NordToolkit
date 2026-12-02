
#include "base/process_macos_spawn.h"
#include "base/process.h"

#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

using nord::base::detail::MacSpawnOptions;
using nord::base::detail::spawnMacProcess;

namespace fs = std::filesystem;

static void check(bool passed, const char* name)
{
    if (!passed) {
        std::cerr << "FAIL: " << name << std::endl;
        std::exit(EXIT_FAILURE);
    }

    std::cout << "PASS: " << name << std::endl;
}

static int collect(pid_t pid)
{
    int status = 0;
    pid_t result;

    do {
        result = waitpid(pid, &status, 0);
    } while (result < 0 && errno == EINTR);

    check(result == pid, "Child process collected");
    check(WIFEXITED(status), "Child exited normally");

    return WEXITSTATUS(status);
}

static std::string readAll(int fd)
{
    std::string result;
    char buffer[1024];

    for (;;) {
        const ssize_t n = read(fd, buffer, sizeof(buffer));

        if (n > 0)
            result.append(buffer, size_t(n));
        else if (n < 0 && errno == EINTR)
            continue;
        else {
            check(n == 0, "Read redirected stream");
            return result;
        }
    }
}

int main(int argc, char** argv)
{
    if (argc > 1 && std::string(argv[1]) == "--child") {
        if (argc != 6)
            return 10;

        if (std::string(argv[2]) != "argument with spaces")
            return 11;

        if (std::string(argv[3]) != "Nord \"Toolkit\"")
            return 12;

        const char* value = std::getenv("NORD_SPAWN_TEST");

        if (!value || std::string(value) != "portable")
            return 13;

        if (fs::current_path() != fs::path(argv[4]))
            return 14;

        if (fcntl(std::stoi(argv[5]), F_GETFD) != -1
            || errno != EBADF)
            return 15;

        char inherited = '\0';

        if (read(nord::base::Process::kInheritedFd,
                 &inherited, 1) != 1
            || inherited != 'N')
            return 16;

        std::cout << "Nord stdout" << std::endl;
        std::cerr << "Nord stderr" << std::endl;

        return 23;
    }

    std::cout << std::unitbuf;

    const auto executable = fs::canonical(argv[0]).string();

    MacSpawnOptions options;

    options.workingDirectory =
        fs::canonical(fs::temp_directory_path()).string();

    options.environment = {"NORD_SPAWN_TEST=portable"};

    int output[2];
    int error[2];
    int inherited[2];

    check(pipe(output) == 0, "Output pipe");
    check(pipe(error) == 0, "Error pipe");
    check(pipe(inherited) == 0, "Inherited descriptor pipe");

    const int unwanted = fcntl(
        inherited[0], F_DUPFD, 70);

    check(unwanted >= 70, "Unwanted descriptor created");

    // Deliberately leave an unrelated descriptor inheritable.
    check(fcntl(unwanted, F_SETFD, 0) == 0,
          "Unwanted descriptor is not close-on-exec");

    check(write(inherited[1], "N", 1) == 1,
          "Inherited descriptor payload");

    close(inherited[1]);

    options.output = output[1];
    options.error = error[1];
    options.inherited = inherited[0];

    pid_t pid = -1;

    check(spawnMacProcess(
        executable,
        {
            "--child",
            "argument with spaces",
            "Nord \"Toolkit\"",
            options.workingDirectory,
            std::to_string(unwanted)
        },
        options,
        pid) == 0 && pid > 0,
        "Spawn configured child");

    close(output[1]);
    close(error[1]);
    close(inherited[0]);
    close(unwanted);

    check(collect(pid) == 23,
          "Arguments, environment, working directory and descriptor isolation");

    check(readAll(output[0]) == "Nord stdout\n",
          "Standard output redirection");

    check(readAll(error[0]) == "Nord stderr\n",
          "Standard error redirection");

    close(output[0]);
    close(error[0]);

    options = {};

    check(spawnMacProcess("true", {}, options, pid) == 0,
          "Executable lookup on PATH");

    check(collect(pid) == 0, "PATH executable exit status");

    check(spawnMacProcess(
        "/nonexistent/nord-test-program",
        {}, options, pid) != 0 && pid == -1,
        "Missing executable rejected");

    options.workingDirectory =
        "/nonexistent/nord-test-directory";

    check(spawnMacProcess(
        "/usr/bin/true", {}, options, pid) != 0
        && pid == -1,
        "Invalid working directory rejected");

    std::cout << "ALL MACOS SPAWN TESTS PASSED\n";

    return 0;
}
