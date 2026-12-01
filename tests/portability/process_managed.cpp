#include "base/process.h"
#include "base/event_loop.h"
#include "base/file.h"

#include <array>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

#include <fcntl.h>
#include <io.h>

using namespace nord::base;
using namespace std::chrono_literals;

namespace fs = std::filesystem;

static void check(bool result, const char* name)
{
    if (!result)
        throw std::runtime_error(name);

    std::cout << "PASS: " << name << std::endl;
}

static std::string utf8(const fs::path& path)
{
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

int wmain(int argc, wchar_t** argv)
{
    if (argc > 1) {
        const std::wstring_view mode(argv[1]);

        if (mode == L"--echo") {
            _setmode(_fileno(stdin), _O_BINARY);
            _setmode(_fileno(stdout), _O_BINARY);
            _setmode(_fileno(stderr), _O_BINARY);

            std::array<char, 4096> buffer{};

            while (std::cin.read(
                       buffer.data(), buffer.size()) ||
                   std::cin.gcount() > 0) {

                std::cout.write(
                    buffer.data(), std::cin.gcount());

                std::cout.flush();
            }

            std::cerr << "child stderr";
            return 23;
        }

        if (mode == L"--sleep") {
            std::this_thread::sleep_for(30s);
            return 0;
        }

        if (mode == L"--marker" && argc == 3) {
            return file::writeAtomically(
                utf8(fs::path(argv[2])), "detached")
                ? 0 : 1;
        }
    }

    const auto executable =
        utf8(fs::absolute(fs::path(argv[0])));

    {
        EventLoop loop;
        Process process(&loop);

        const std::string input(1000000, 'x');

        process.setStandardInput(input);

        int code = -1;
        bool crashed = true;
        std::string received;

        process.onStandardOutput =
            [&](std::string_view text) {
                received.append(text);
            };

        process.onFinished = [&](int result, bool failed) {
            code = result;
            crashed = failed;
        };

        check(process.start(executable, {"--echo"}),
              "Managed process starts");

        check(process.pid() > 0,
              "Process identifier available");

        check(process.waitForFinished(10s),
              "Managed process completes");

        check(process.standardOutput() == input,
              "One megabyte stdin/stdout round-trip");

        check(received == input,
              "Standard output callbacks");

        check(process.standardError() == "child stderr",
              "Standard error collection");

        check(code == 23 && !crashed,
              "Normal exit status");

        check(!process.isRunning(),
              "Process no longer running");
    }

    {
        EventLoop loop;
        Process process(&loop);

        process.setStandardInput("first");
        process.setStandardInputOpen(true);

        check(process.start(executable, {"--echo"}),
              "Interactive process starts");

        bool written = false;
        bool finished = false;

        loop.startTimer(50ms, false, [&] {
            written = process.writeStandardInput("second");
            process.closeStandardInput();
        });

        loop.startTimer(5s, false, [&] {
            loop.quit(1);
        });

        process.onFinished = [&](int code, bool crashed) {
            finished = code == 23 && !crashed;
            loop.quit();
        };

        check(loop.run() == 0 && finished,
              "Asynchronous process completion");

        check(written, "Interactive stdin accepted");

        check(process.standardOutput() == "firstsecond",
              "Interactive stdin round-trip");
    }

    {
        EventLoop loop;
        Process process(&loop);

        int code = -1;
        bool crashed = false;

        process.onFinished = [&](int result, bool failed) {
            code = result;
            crashed = failed;
        };

        check(process.start(executable, {"--sleep"}),
              "Long-running process starts");

        check(!process.waitForFinished(50ms),
              "Process wait timeout");

        check(process.isRunning(),
              "Timeout preserves running process");

        check(process.kill(), "Process termination");

        check(process.waitForFinished(5s),
              "Terminated process collected");

        check(code == 9 && crashed,
              "Termination status");
    }

    {
        EventLoop loop;
        Process process(&loop);

        check(!process.start(
            "nord-nonexistent-managed-process"),
            "Missing process rejected");

        process.setInheritedFd(3);

        check(!process.start(executable, {"--echo"}),
              "Unsupported descriptor inheritance rejected");
    }

    {
        file::TemporaryDirectory directory(
            utf8(fs::temp_directory_path()));

        check(directory.isValid(),
              "Detached process test directory");

        const auto marker =
            directory.path() + "/marker.txt";

        check(Process::startDetached(
            executable, {"--marker", marker}) > 0,
            "Detached process starts");

        const auto deadline =
            std::chrono::steady_clock::now() + 5s;

        while (file::read(marker) != "detached" &&
               std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(20ms);

        check(file::read(marker) == "detached",
              "Detached process completes independently");
    }

    std::cout << "ALL MANAGED PROCESS TESTS PASSED\n";
}
