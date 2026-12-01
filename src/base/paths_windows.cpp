// SPDX-License-Identifier: BSD-3-Clause

#include "base/paths.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>

#include <cstdlib>
#include <filesystem>
#include <stdexcept>

namespace nord::base::paths {

namespace fs = std::filesystem;

static std::string utf8Path(const fs::path& path)
{
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

static std::string knownFolder(REFKNOWNFOLDERID id)
{
    PWSTR raw = nullptr;

    const HRESULT result = SHGetKnownFolderPath(
        id, KF_FLAG_DONT_VERIFY, nullptr, &raw);

    std::wstring path;

    if (SUCCEEDED(result) && raw)
        path = raw;

    CoTaskMemFree(raw);

    if (path.empty())
        throw std::runtime_error(
            "Windows Known Folder unavailable");

    return utf8Path(fs::path(path));
}

std::string home()
{
    return knownFolder(FOLDERID_Profile);
}

std::string configHome()
{
    return knownFolder(FOLDERID_RoamingAppData);
}

std::string dataHome()
{
    return knownFolder(FOLDERID_LocalAppData);
}

std::string cacheHome()
{
    return dataHome() + "/Nord Software/Cache";
}

std::string stateHome()
{
    return dataHome() + "/Nord Software/State";
}

std::string runtimeDirectory()
{
    return dataHome() + "/Nord Software/Runtime";
}

std::vector<std::string> dataDirectories()
{
    return {knownFolder(FOLDERID_ProgramData)};
}

std::vector<std::string> configDirectories()
{
    return {
        knownFolder(FOLDERID_ProgramData)
        + "/Nord Software"
    };
}

std::string userDirectory(UserDirectory directory)
{
    switch (directory) {
    case UserDirectory::Desktop:
        return knownFolder(FOLDERID_Desktop);
    case UserDirectory::Documents:
        return knownFolder(FOLDERID_Documents);
    case UserDirectory::Downloads:
        return knownFolder(FOLDERID_Downloads);
    case UserDirectory::Music:
        return knownFolder(FOLDERID_Music);
    case UserDirectory::Pictures:
        return knownFolder(FOLDERID_Pictures);
    case UserDirectory::PublicShare:
        return knownFolder(FOLDERID_Public);
    case UserDirectory::Templates:
        return knownFolder(FOLDERID_Templates);
    case UserDirectory::Videos:
        return knownFolder(FOLDERID_Videos);
    }

    return {};
}

static std::string executable(fs::path path)
{
    if (!path.has_extension())
        path += L".exe";

    std::error_code error;

    if (!fs::is_regular_file(path, error))
        return {};

    DWORD type = 0;

    if (!GetBinaryTypeW(path.c_str(), &type))
        return {};

    return utf8Path(path);
}

std::string findExecutable(const std::string& program)
{
    if (program.empty())
        return {};

    const auto path = fs::u8path(program);

    if (path.has_parent_path() || path.has_root_path())
        return executable(path);

    const auto system = fs::u8path(
        knownFolder(FOLDERID_System));

    if (auto result = executable(system / path);
        !result.empty())
        return result;

    const auto windows = fs::u8path(
        knownFolder(FOLDERID_Windows));

    if (auto result = executable(windows / path);
        !result.empty())
        return result;

    const wchar_t* environment = _wgetenv(L"PATH");

    if (!environment)
        return {};

    const std::wstring directories(environment);

    size_t start = 0;

    while (start < directories.size()) {
        auto end = directories.find(L';', start);

        if (end == std::wstring::npos)
            end = directories.size();

        auto entry = directories.substr(start, end - start);
        start = end + 1;

        if (entry.size() >= 2 &&
            entry.front() == L'"' &&
            entry.back() == L'"')
            entry = entry.substr(1, entry.size() - 2);

        const fs::path directory(entry);

        // Never implicitly search the working directory.
        if (!directory.is_absolute())
            continue;

        if (auto result = executable(directory / path);
            !result.empty())
            return result;
    }

    return {};
}

} // namespace nord::base::paths
