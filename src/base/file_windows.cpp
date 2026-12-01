// SPDX-License-Identifier: BSD-3-Clause

#include "base/file.h"
#include "base/uuid.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <share.h>
#include <sys/stat.h>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace nord::base::file {

namespace fs = std::filesystem;

static fs::path nativePath(const std::string& path)
{
    return fs::u8path(path);
}

static std::string utf8Path(const fs::path& path)
{
    const auto text = path.generic_u8string();
    return std::string(text.begin(), text.end());
}

std::optional<std::string> read(const std::string& path)
{
    std::ifstream stream(nativePath(path), std::ios::binary);

    if (!stream)
        return std::nullopt;

    std::string contents;
    char buffer[16384];

    while (stream.read(buffer, sizeof(buffer)) ||
           stream.gcount() > 0)
        contents.append(buffer, size_t(stream.gcount()));

    if (stream.bad() || !stream.eof())
        return std::nullopt;

    return contents;
}

ssize_t writeWithoutSigpipe(
    int fd, const void* data, size_t size)
{
    return _write(
        fd, data,
        static_cast<unsigned int>(
            std::min(size, size_t(INT_MAX))));
}

static bool writeAll(int fd, std::string_view contents)
{
    while (!contents.empty()) {
        const auto written = writeWithoutSigpipe(
            fd, contents.data(), contents.size());

        if (written < 0 && errno == EINTR)
            continue;

        if (written <= 0)
            return false;

        contents.remove_prefix(size_t(written));
    }

    return true;
}

static int createTemporaryFile(
    const fs::path& directory,
    const std::string& prefix,
    fs::path& result)
{
    for (int attempt = 0; attempt < 128; ++attempt) {
        const auto candidate = directory / nativePath(
            prefix + Uuid::generate().toString());

        int fd = -1;

        const auto error = _wsopen_s(
            &fd,
            candidate.c_str(),
            _O_CREAT | _O_EXCL | _O_RDWR |
            _O_BINARY | _O_NOINHERIT,
            _SH_DENYNO,
            _S_IREAD | _S_IWRITE);

        if (error == 0) {
            result = candidate;
            return fd;
        }

        if (error != EEXIST)
            break;
    }

    return -1;
}

static bool resolveLink(fs::path& path)
{
    for (int hop = 0; hop < 40; ++hop) {
        std::error_code error;
        const auto status = fs::symlink_status(path, error);

        if (error) {
            return error ==
                std::errc::no_such_file_or_directory;
        }

        if (!fs::is_symlink(status))
            return true;

        const auto target = fs::read_symlink(path, error);

        if (error)
            return false;

        path = target.is_absolute()
            ? target
            : path.parent_path() / target;
    }

    return false;
}

bool writeAtomically(
    const std::string& path,
    std::string_view contents)
{
    if (path.empty())
        return false;

    auto target = nativePath(path);

    if (!resolveLink(target))
        return false;

    const auto directory = target.has_parent_path()
        ? target.parent_path()
        : fs::path(L".");

    std::error_code error;

    fs::create_directories(directory, error);

    if (error)
        return false;

    fs::path temporary;

    const int fd = createTemporaryFile(
        directory, ".nord-", temporary);

    if (fd < 0)
        return false;

    const bool written =
        writeAll(fd, contents) && _commit(fd) == 0;

    const bool closed = _close(fd) == 0;

    bool replaced = false;

    if (written && closed) {
        if (fs::exists(target, error) && !error) {
            // Preserve existing Windows file metadata
            // and access controls where supported.
            replaced = ReplaceFileW(
                target.c_str(),
                temporary.c_str(),
                nullptr, 0, nullptr, nullptr);
        } else if (!error) {
            replaced = MoveFileExW(
                temporary.c_str(),
                target.c_str(),
                MOVEFILE_WRITE_THROUGH);
        }
    }

    if (!replaced)
        fs::remove(temporary, error);

    return replaced;
}

TemporaryDirectory::TemporaryDirectory(
    const std::string& parent,
    const std::string& prefix)
{
    for (int attempt = 0; attempt < 128; ++attempt) {
        const auto path = nativePath(parent) / nativePath(
            prefix + Uuid::generate().toString());

        std::error_code error;

        if (fs::create_directory(path, error)) {
            m_path = utf8Path(path);
            return;
        }

        if (error && error != std::errc::file_exists)
            return;
    }
}

TemporaryDirectory::~TemporaryDirectory()
{
    if (m_autoRemove && !m_path.empty()) {
        std::error_code error;
        fs::remove_all(nativePath(m_path), error);
    }
}

TemporaryFile::TemporaryFile(
    const std::string& directory,
    const std::string& prefix)
{
    fs::path path;

    m_fd = createTemporaryFile(
        nativePath(directory), prefix, path);

    if (m_fd >= 0)
        m_path = utf8Path(path);
}

TemporaryFile::~TemporaryFile()
{
    if (m_fd >= 0) {
        _close(m_fd);

        std::error_code error;
        fs::remove(nativePath(m_path), error);
    }
}

bool TemporaryFile::write(std::string_view contents)
{
    return m_fd >= 0 && writeAll(m_fd, contents);
}

} // namespace nord::base::file
