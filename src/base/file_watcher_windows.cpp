// SPDX-License-Identifier: BSD-3-Clause

#include "base/file_watcher.h"
#include "base/event_loop.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <thread>
#include <utility>

namespace nord::base {

namespace fs = std::filesystem;

// Private implementation type retained for compatibility.
struct FileWatch::Inotify
{
    struct Delivery
    {
        bool enabled = true;
        std::function<void(const std::string&)> changed;
        std::function<void()> overflowed;
    };

    LoopHandle loop;
    std::shared_ptr<Delivery> delivery =
        std::make_shared<Delivery>();

    HANDLE directory = INVALID_HANDLE_VALUE;
    HANDLE ready = nullptr;
    HANDLE stopping = nullptr;

    OVERLAPPED operation{};

    alignas(DWORD) std::array<char, 65536> buffer{};

    std::wstring filename;
    std::thread worker;

    explicit Inotify(EventLoop& eventLoop)
        : loop(eventLoop.handle())
    {
    }

    ~Inotify()
    {
        stop();

        if (directory != INVALID_HANDLE_VALUE)
            CloseHandle(directory);

        if (ready)
            CloseHandle(ready);

        if (stopping)
            CloseHandle(stopping);
    }

    bool arm()
    {
        ResetEvent(ready);

        operation = {};
        operation.hEvent = ready;

        return ReadDirectoryChangesW(
            directory,
            buffer.data(),
            static_cast<DWORD>(buffer.size()),
            FALSE,
            FILE_NOTIFY_CHANGE_FILE_NAME |
            FILE_NOTIFY_CHANGE_DIR_NAME |
            FILE_NOTIFY_CHANGE_LAST_WRITE |
            FILE_NOTIFY_CHANGE_SIZE |
            FILE_NOTIFY_CHANGE_ATTRIBUTES,
            nullptr,
            &operation,
            nullptr
        ) != FALSE;
    }

    void cancelPending()
    {
        CancelIoEx(directory, &operation);

        DWORD bytes = 0;

        GetOverlappedResult(
            directory, &operation, &bytes, TRUE);
    }

    bool start(const fs::path& path)
    {
        directory = CreateFileW(
            path.c_str(),
            FILE_LIST_DIRECTORY,
            FILE_SHARE_READ |
            FILE_SHARE_WRITE |
            FILE_SHARE_DELETE,
            nullptr,
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS |
            FILE_FLAG_OVERLAPPED,
            nullptr);

        if (directory == INVALID_HANDLE_VALUE)
            return false;

        ready = CreateEventW(
            nullptr, TRUE, FALSE, nullptr);

        stopping = CreateEventW(
            nullptr, TRUE, FALSE, nullptr);

        if (!ready || !stopping)
            return false;

        // Arm before returning to the caller so immediate
        // filesystem changes are not missed at startup.
        if (!arm())
            return false;

        try {
            worker = std::thread([this] { run(); });
        } catch (...) {
            cancelPending();
            return false;
        }

        return true;
    }

    void stop()
    {
        delivery->enabled = false;

        if (worker.joinable()) {
            SetEvent(stopping);
            worker.join();
        }
    }

    bool notify(std::string name, bool overflow = false)
    {
        std::weak_ptr<Delivery> weak = delivery;

        return loop.post(
            [weak, name = std::move(name), overflow] {
                auto state = weak.lock();

                if (!state || !state->enabled)
                    return;

                if (overflow) {
                    if (state->overflowed)
                        state->overflowed();
                } else if (state->changed) {
                    state->changed(name);
                }
            });
    }

    bool process(DWORD bytes)
    {
        if (bytes == 0)
            return notify({}, true);

        constexpr size_t header =
            offsetof(FILE_NOTIFY_INFORMATION, FileName);

        size_t offset = 0;

        while (offset + header <= bytes) {
            const auto* event =
                reinterpret_cast<
                    const FILE_NOTIFY_INFORMATION*>(
                        buffer.data() + offset);

            if (event->FileNameLength % sizeof(wchar_t) ||
                event->FileNameLength >
                    bytes - offset - header)
                return notify({}, true);

            const std::wstring name(
                event->FileName,
                event->FileNameLength / sizeof(wchar_t));

            const bool matches =
                filename.empty() ||
                CompareStringOrdinal(
                    name.c_str(), -1,
                    filename.c_str(), -1,
                    TRUE) == CSTR_EQUAL;

            if (matches) {
                const auto utf8 =
                    fs::path(name).generic_u8string();

                if (!notify(
                    std::string(utf8.begin(), utf8.end())))
                    return false;
            }

            if (event->NextEntryOffset == 0)
                break;

            if (event->NextEntryOffset < header ||
                event->NextEntryOffset > bytes - offset ||
                event->NextEntryOffset % alignof(DWORD))
                return notify({}, true);

            offset += event->NextEntryOffset;
        }

        return true;
    }

    void run()
    {
        const HANDLE events[] = {stopping, ready};

        while (true) {
            const DWORD result = WaitForMultipleObjects(
                2, events, FALSE, INFINITE);

            if (result != WAIT_OBJECT_0 + 1) {
                cancelPending();
                return;
            }

            DWORD bytes = 0;

            if (!GetOverlappedResult(
                    directory, &operation, &bytes, FALSE)) {

                if (GetLastError() == ERROR_NOTIFY_ENUM_DIR) {
                    if (!notify({}, true))
                        return;
                } else {
                    notify({});
                    return;
                }
            } else if (!process(bytes)) {
                return;
            }

            if (WaitForSingleObject(stopping, 0) ==
                    WAIT_OBJECT_0)
                return;

            if (!arm()) {
                notify({});
                return;
            }
        }
    }
};

FileWatch::~FileWatch()
{
    reset();
}

FileWatch::FileWatch(FileWatch&& other) noexcept
    : m_inotify(std::move(other.m_inotify)),
      m_id(std::exchange(other.m_id, 0))
{
}

FileWatch& FileWatch::operator=(
    FileWatch&& other) noexcept
{
    if (this != &other) {
        reset();
        m_inotify = std::move(other.m_inotify);
        m_id = std::exchange(other.m_id, 0);
    }

    return *this;
}

void FileWatch::reset()
{
    if (m_inotify)
        m_inotify->stop();

    m_inotify.reset();
    m_id = 0;
}

FileWatch FileWatch::file(
    const std::string& path,
    std::function<void()> changed,
    EventLoop* loop)
{
    if (!loop)
        loop = EventLoop::current();

    if (!loop || path.empty())
        return {};

    const auto target = fs::u8path(path);

    if (target.filename().empty())
        return {};

    auto parent = target.parent_path();

    if (parent.empty())
        parent = L".";

    auto backend = std::make_shared<Inotify>(*loop);

    backend->filename = target.filename().wstring();

    backend->delivery->changed =
        [changed](const std::string&) { changed(); };

    backend->delivery->overflowed = std::move(changed);

    if (!backend->start(parent))
        return {};

    FileWatch result;
    result.m_inotify = std::move(backend);
    result.m_id = 1;

    return result;
}

FileWatch FileWatch::directory(
    const std::string& path,
    std::function<void(const std::string&)> changed,
    EventLoop* loop)
{
    return directory(
        path, std::move(changed), nullptr, loop);
}

FileWatch FileWatch::directory(
    const std::string& path,
    std::function<void(const std::string&)> changed,
    std::function<void()> overflowed,
    EventLoop* loop)
{
    if (!loop)
        loop = EventLoop::current();

    if (!loop || path.empty())
        return {};

    auto backend = std::make_shared<Inotify>(*loop);

    backend->delivery->changed = std::move(changed);
    backend->delivery->overflowed = std::move(overflowed);

    if (!backend->start(fs::u8path(path)))
        return {};

    FileWatch result;
    result.m_inotify = std::move(backend);
    result.m_id = 1;

    return result;
}

} // namespace nord::base
