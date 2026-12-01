// SPDX-License-Identifier: BSD-3-Clause

#include "base/process_windows_spawn.h"
#include "base/paths.h"

#include <climits>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string_view>

namespace nord::base::windows {

namespace fs = std::filesystem;

static std::optional<std::wstring> wide(
    std::string_view text)
{
    if (text.empty())
        return std::wstring();

    if (text.size() > INT_MAX ||
        text.find('\0') != std::string_view::npos)
        return std::nullopt;

    const int size = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS,
        text.data(), static_cast<int>(text.size()),
        nullptr, 0);

    if (size <= 0)
        return std::nullopt;

    std::wstring result(size, L'\0');

    if (MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS,
            text.data(), static_cast<int>(text.size()),
            result.data(), size) != size)
        return std::nullopt;

    return result;
}

static std::wstring quote(std::wstring_view argument)
{
    std::wstring result = L"\"";
    size_t slashes = 0;

    for (wchar_t character : argument) {
        if (character == L'\\') {
            ++slashes;
            continue;
        }

        if (character == L'"')
            result.append(slashes * 2 + 1, L'\\');
        else
            result.append(slashes, L'\\');

        slashes = 0;
        result += character;
    }

    result.append(slashes * 2, L'\\');
    result += L'"';

    return result;
}

struct EnvironmentOrder
{
    bool operator()(
        const std::wstring& a,
        const std::wstring& b) const
    {
        return CompareStringOrdinal(
            a.c_str(), -1,
            b.c_str(), -1,
            TRUE) == CSTR_LESS_THAN;
    }
};

static std::optional<std::vector<wchar_t>>
environmentBlock(
    const std::vector<std::string>& environment,
    bool merge)
{
    std::map<
        std::wstring,
        std::wstring,
        EnvironmentOrder> entries;

    if (merge) {
        std::unique_ptr<
            wchar_t,
            decltype(&FreeEnvironmentStringsW)> current(
                GetEnvironmentStringsW(),
                FreeEnvironmentStringsW);

        if (!current)
            return std::nullopt;

        const wchar_t* entry = current.get();

        while (*entry) {
            const std::wstring text(entry);
            entry += text.size() + 1;

            const auto separator = text.find(L'=', 1);

            if (separator != std::wstring::npos)
                entries[text.substr(0, separator)] =
                    text.substr(separator + 1);
        }
    }

    for (const auto& entry : environment) {
        const auto text = wide(entry);

        if (!text)
            return std::nullopt;

        const auto separator = text->find(L'=');

        if (separator == 0 ||
            separator == std::wstring::npos)
            return std::nullopt;

        entries[text->substr(0, separator)] =
            text->substr(separator + 1);
    }

    std::vector<wchar_t> block;

    for (const auto& [name, value] : entries) {
        block.insert(block.end(), name.begin(), name.end());
        block.push_back(L'=');
        block.insert(block.end(), value.begin(), value.end());
        block.push_back(L'\0');
    }

    if (block.empty())
        block.push_back(L'\0');

    block.push_back(L'\0');

    return block;
}

bool spawn(
    const std::string& program,
    const std::vector<std::string>& arguments,
    const std::string& workingDirectory,
    const std::vector<std::string>& environment,
    bool mergeEnvironment,
    DWORD flags,
    STARTUPINFOW& startup,
    bool inheritHandles,
    PROCESS_INFORMATION& result)
{
    result = {};

    if (!wide(program))
        return false;

    const auto executable = paths::findExecutable(program);

    if (executable.empty())
        return false;

    std::error_code error;

    const auto application = fs::absolute(
        fs::u8path(executable), error);

    if (error)
        return false;

    std::wstring commandLine =
        quote(application.native());

    for (const auto& argument : arguments) {
        const auto converted = wide(argument);

        if (!converted)
            return false;

        commandLine += L' ';
        commandLine += quote(*converted);
    }

    const auto directory = wide(workingDirectory);

    if (!directory)
        return false;

    std::vector<wchar_t> block;

    if (!environment.empty()) {
        auto converted = environmentBlock(
            environment, mergeEnvironment);

        if (!converted)
            return false;

        block = std::move(*converted);
    }

    return CreateProcessW(
        application.c_str(),
        commandLine.data(),
        nullptr,
        nullptr,
        inheritHandles ? TRUE : FALSE,
        flags | CREATE_UNICODE_ENVIRONMENT,
        block.empty() ? nullptr : block.data(),
        directory->empty() ? nullptr : directory->c_str(),
        &startup,
        &result) != FALSE;
}

} // namespace nord::base::windows
