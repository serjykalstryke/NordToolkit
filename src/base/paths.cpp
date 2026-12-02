// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "base/paths.h"

#include <optional>
#include <regex>
#ifndef _WIN32
#include <pwd.h>
#include <unistd.h>
#endif

#include "base/file.h"

namespace nord::base::paths {

#ifndef _WIN32
std::string home()
{
    static const std::string directory = [] {
        passwd entry{};
        passwd* result = nullptr;
        char buffer[4096];
        if (getpwuid_r(getuid(), &entry, buffer, sizeof(buffer), &result) == 0 && result && result->pw_dir)
            return std::string(result->pw_dir);
        return std::string("/");
    }();
    return directory;
}

std::string configHome()
{
#ifdef __APPLE__
    return home() + "/Library/Preferences/Nord Software";
#else
    return home() + "/.config";
#endif
}

std::string dataHome()
{
#ifdef __APPLE__
    return home() + "/Library/Application Support/Nord Software";
#else
    return home() + "/.local/share";
#endif
}

std::string cacheHome()
{
#ifdef __APPLE__
    return home() + "/Library/Caches/Nord Software";
#else
    return home() + "/.cache";
#endif
}

std::string stateHome()
{
#ifdef __APPLE__
    return home() + "/Library/Application Support/Nord Software/State";
#else
    return home() + "/.local/state";
#endif
}

std::string runtimeDirectory()
{
#ifdef __APPLE__
    const size_t size = confstr(
        _CS_DARWIN_USER_TEMP_DIR, nullptr, 0);

    if (size == 0)
        return {};

    std::string directory(size, '\0');

    if (confstr(_CS_DARWIN_USER_TEMP_DIR,
                directory.data(), size) == 0)
        return {};

    directory.resize(size - 1);

    if (directory.size() > 1 && directory.back() == '/')
        directory.pop_back();

    return directory;
#else
    return "/run/user/" + std::to_string(getuid());
#endif
}

std::vector<std::string> dataDirectories()
{
#ifdef __APPLE__
    return {
        dataHome(),
        "/Library/Application Support",
        "/System/Library"
    };
#else
    // Where Flatpak exports its installed applications' entries and icons,
    // ahead of the system's as Flatpak orders them. Snap exports its entries
    // and icons under /var/lib/snapd/desktop, after the system's directories.
    return {dataHome() + "/flatpak/exports/share", "/var/lib/flatpak/exports/share", "/usr/local/share", "/usr/share",
            "/var/lib/snapd/desktop"};
#endif
}

std::vector<std::string> configDirectories()
{
#ifdef __APPLE__
    return {"/Library/Preferences"};
#else
    return {"/etc/xdg"};
#endif
}

#endif

std::string cutefishConfig(const std::string& name)
{
    return configHome() + "/cutefish/" + name + ".conf";
}

#ifndef _WIN32
std::string userDirectory(UserDirectory directory)
{
#ifdef __APPLE__
    if (directory == UserDirectory::Videos)
        return home() + "/Movies";

    return userDirectory(directory, "");
#else
    return userDirectory(directory, configHome() + "/user-dirs.dirs");
#endif
}

#endif

std::string userDirectory(UserDirectory directory, const std::string& userDirsFile)
{
    static const struct
    {
        const char* key;
        const char* fallback;
    } names[] = {
        {"DESKTOP", "/Desktop"},     {"DOCUMENTS", "/Documents"}, {"DOWNLOAD", "/Downloads"},
        {"MUSIC", "/Music"},         {"PICTURES", "/Pictures"},   {"PUBLICSHARE", "/Public"},
        {"TEMPLATES", "/Templates"}, {"VIDEOS", "/Videos"},
    };
    const auto& name = names[size_t(directory)];

    // The last line of the form XDG_<KEY>_DIR=<value> counts, its quotes and
    // one trailing slash go, and a leading $HOME is the home directory, whether
    // a slash follows or not.
    if (const std::optional<std::string> contents = file::read(userDirsFile)) {
        static const std::regex line("^XDG_(.*)_DIR=(.*)$");
        std::optional<std::string> result;
        size_t start = 0;
        while (start < contents->size()) {
            size_t end = contents->find('\n', start);
            if (end == std::string::npos)
                end = contents->size();
            std::string text = contents->substr(start, end - start);
            start = end + 1;
            if (!text.empty() && text.back() == '\r')
                text.pop_back();
            std::smatch match;
            if (!std::regex_match(text, match, line) || match[1].str() != name.key)
                continue;
            std::string value = match[2].str();
            if (value.size() > 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);
            if (value.starts_with("$HOME"))
                value = home() + value.substr(5);
            if (value.size() > 1 && value.back() == '/')
                value.pop_back();
            result = value;
        }
        if (result)
            return *result;
    }
    return home() + name.fallback;
}

#ifndef _WIN32
std::string findExecutable(const std::string& program)
{
    if (program.empty())
        return {};
    if (program.find('/') != std::string::npos)
        return access(program.c_str(), X_OK) == 0 ? program : std::string();

    const std::string directories[] = {
#ifdef __APPLE__
        "/opt/homebrew/bin",
        "/opt/homebrew/sbin",
#endif
        home() + "/.local/bin", "/usr/local/sbin", "/usr/local/bin",
                                       "/usr/sbin", "/usr/bin", "/sbin", "/bin", "/snap/bin"};
    for (const std::string& directory : directories) {
        const std::string path = directory + "/" + program;
        if (access(path.c_str(), X_OK) == 0)
            return path;
    }
    return {};
}

#endif

} // namespace nord::base::paths
