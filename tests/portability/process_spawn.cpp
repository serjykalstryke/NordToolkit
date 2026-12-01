#include "base/process_windows_spawn.h"
#include "base/file.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace fs = std::filesystem;

using nord::base::windows::spawn;

static void check(bool result, const char* name)
{
    if (!result)
        throw std::runtime_error(name);

    std::cout << "PASS: " << name << '\n';
}

static std::string utf8(const fs::path& path)
{
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

int wmain(int argc, wchar_t** argv)
{
    if (argc > 1 &&
        std::wstring_view(argv[1]) == L"--probe") {

        if (argc != 7)
            return 11;

        if (std::wstring_view(argv[2]) != L"")
            return 12;

        if (std::wstring_view(argv[3]) !=
            L"space \"quote\" \\")
            return 13;

        if (std::wstring_view(argv[4]) != L"caf\u00e9")
            return 14;

        if (!fs::equivalent(
                fs::current_path(), fs::path(argv[5])))
            return 15;

        wchar_t value[128]{};

        if (!GetEnvironmentVariableW(
                L"NORD_PROCESS_TEST",
                value, 128))
            return 16;

        if (std::wstring_view(value) != L"caf\u00e9")
            return 17;

        const bool inherited =
            GetEnvironmentVariableW(
                L"NORD_PARENT_TEST", value, 128) > 0;

        const bool expected =
            std::wstring_view(argv[6]) == L"merge";

        if (inherited != expected)
            return 18;

        return 23;
    }

    nord::base::file::TemporaryDirectory directory(
        utf8(fs::temp_directory_path()));

    check(directory.isValid(), "Process test directory");

    const auto executable =
        utf8(fs::absolute(fs::path(argv[0])));

    check(SetEnvironmentVariableW(
        L"NORD_PARENT_TEST", L"inherited"),
        "Parent environment setup");

    for (bool merge : {false, true}) {
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);

        PROCESS_INFORMATION process{};

        check(spawn(
            executable,
            {
                "--probe",
                "",
                "space \"quote\" \\",
                "caf\xc3\xa9",
                directory.path(),
                merge ? "merge" : "replace"
            },
            directory.path(),
            {"NORD_PROCESS_TEST=caf\xc3\xa9"},
            merge,
            CREATE_NO_WINDOW,
            startup,
            false,
            process),
            "Windows process creation");

        CloseHandle(process.hThread);

        const DWORD waited =
            WaitForSingleObject(process.hProcess, 5000);

        DWORD code = 0;

        const bool completed =
            waited == WAIT_OBJECT_0 &&
            GetExitCodeProcess(process.hProcess, &code);

        if (waited != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 5000);
        }

        CloseHandle(process.hProcess);

        check(completed, "Process completes");

        if (code != 23)
            std::cerr << "Child exit code: " << code << '\n';

        check(code == 23,
            merge
                ? "Arguments, working directory and merged environment"
                : "Arguments, working directory and replaced environment");
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);

    PROCESS_INFORMATION process{};

    check(!spawn(
        "nord-nonexistent-process-72f19",
        {}, {}, {}, false, 0,
        startup, false, process),
        "Missing executable rejected");

    check(!spawn(
        executable,
        {}, directory.path(),
        {"INVALID_ENVIRONMENT_ENTRY"},
        false, 0,
        startup, false, process),
        "Malformed environment rejected");

    SetEnvironmentVariableW(L"NORD_PARENT_TEST", nullptr);

    std::cout << "ALL WINDOWS SPAWN TESTS PASSED\n";
}
