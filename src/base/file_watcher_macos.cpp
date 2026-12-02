// SPDX-License-Identifier: BSD-3-Clause

#include "base/file_watcher.h"
#include "base/event_loop.h"

#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>

#include <filesystem>
#include <utility>

namespace nord::base {

namespace fs = std::filesystem;

// Retain the existing private implementation type
// without changing the public FileWatch class layout.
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

    FSEventStreamRef stream = nullptr;
    dispatch_queue_t queue = nullptr;

    bool started = false;

    fs::path root;
    fs::path filename;

    explicit Inotify(EventLoop& eventLoop)
        : loop(eventLoop.handle())
    {
    }

    ~Inotify()
    {
        stop();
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

    static void events(
        ConstFSEventStreamRef,
        void* context,
        size_t count,
        void* paths,
        const FSEventStreamEventFlags flags[],
        const FSEventStreamEventId[])
    {
        auto& self = *static_cast<Inotify*>(context);
        auto names = static_cast<char**>(paths);

        constexpr auto lostEvents =
            kFSEventStreamEventFlagMustScanSubDirs |
            kFSEventStreamEventFlagUserDropped |
            kFSEventStreamEventFlagKernelDropped |
            kFSEventStreamEventFlagEventIdsWrapped;

        try {
            for (size_t i = 0; i < count; ++i) {
                if (flags[i] & lostEvents) {
                    self.notify({}, true);
                    continue;
                }

                if (flags[i] &
                    kFSEventStreamEventFlagRootChanged) {
                    self.notify({});
                    continue;
                }

                if (flags[i] &
                    kFSEventStreamEventFlagHistoryDone)
                    continue;

                const auto path =
                    fs::path(names[i]).lexically_normal();

                // FSEvents observes a hierarchy.
                // FileWatch only observes immediate entries.
                if (path.parent_path() != self.root)
                    continue;

                if (!self.filename.empty() &&
                    path.filename() != self.filename)
                    continue;

                self.notify(path.filename().string());
            }
        } catch (...) {
            // Never propagate a C++ exception through
            // Apple's C callback interface.
            try {
                self.notify({}, true);
            } catch (...) {
            }
        }
    }

    bool start(const fs::path& path)
    {
        std::error_code error;

        root = fs::canonical(path, error);

        if (error || !fs::is_directory(root, error))
            return false;

        CFStringRef directory =
            CFStringCreateWithFileSystemRepresentation(
                kCFAllocatorDefault, root.c_str());

        if (!directory)
            return false;

        const void* values[] = {directory};

        CFArrayRef directories = CFArrayCreate(
            kCFAllocatorDefault,
            values,
            1,
            &kCFTypeArrayCallBacks);

        CFRelease(directory);

        if (!directories)
            return false;

        FSEventStreamContext context{};
        context.info = this;

        stream = FSEventStreamCreate(
            kCFAllocatorDefault,
            &Inotify::events,
            &context,
            directories,
            kFSEventStreamEventIdSinceNow,
            0.05,
            kFSEventStreamCreateFlagFileEvents |
            kFSEventStreamCreateFlagNoDefer |
            kFSEventStreamCreateFlagWatchRoot);

        CFRelease(directories);

        if (!stream)
            return false;

        queue = dispatch_queue_create(
            "org.nordsoftware.toolkit.filewatch",
            DISPATCH_QUEUE_SERIAL);

        if (!queue) {
            FSEventStreamRelease(stream);
            stream = nullptr;
            return false;
        }

        FSEventStreamSetDispatchQueue(stream, queue);

        started = FSEventStreamStart(stream);

        return started;
    }

    void stop()
    {
        // Delivery state is accessed on the toolkit
        // event-loop thread, not the dispatch queue.
        delivery->enabled = false;

        if (stream) {
            if (started)
                FSEventStreamStop(stream);

            if (queue) {
                FSEventStreamInvalidate(stream);

                // Drain callbacks before destroying
                // the backend referenced by context.info.
                dispatch_sync_f(
                    queue, nullptr, [](void*) {});
            }

            FSEventStreamRelease(stream);
            stream = nullptr;
        }

        if (queue) {
            dispatch_release(queue);
            queue = nullptr;
        }

        started = false;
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

    const fs::path target(path);

    if (target.filename().empty())
        return {};

    auto parent = target.parent_path();

    if (parent.empty())
        parent = ".";

    auto backend = std::make_shared<Inotify>(*loop);

    backend->filename = target.filename();

    backend->delivery->changed =
        [changed](const std::string&) {
            if (changed)
                changed();
        };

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

    if (!backend->start(fs::path(path)))
        return {};

    FileWatch result;
    result.m_inotify = std::move(backend);
    result.m_id = 1;

    return result;
}

} // namespace nord::base
