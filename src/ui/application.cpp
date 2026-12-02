// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/application.h"

#include <clocale>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <utility>

#ifndef NORD_TOOLKIT_PORTABLE_ONLY
#include "base/dbus.h"
#endif
#include "base/event_loop.h"
#include "base/locale.h"
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
#include "base/session_language.h"
#include "gpu/egl_context.h"
#endif
#include "ui/nord_appearance.h"
#include "ui/platform_window.h"

#ifdef NORD_TOOLKIT_HAS_SDL3
#include "ui/sdl_platform_window.h"
#endif
#include "ui/text_context.h"
#include "ui/text_lines.h"
#include "ui/translation.h"
#include "ui/window.h"
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
#include "wayland/connection.h"
#endif

namespace nord::ui {

static Application* s_instance = nullptr;
static bool s_wholeScaleRendering = false;

Application::Application(int argc, char** argv, Platform platform)
    : m_arguments(argv, argv + argc)
    , m_platform(platform)
{
    if (platform == Platform::Automatic) {
#ifdef NORD_TOOLKIT_HAS_SDL3
        platform = Platform::Sdl3;
#else
        platform = Platform::Wayland;
#endif
    }

    m_platform = platform;

#ifndef NORD_TOOLKIT_HAS_SDL3
    if (platform == Platform::Sdl3)
        std::exit(1);
#endif

#ifdef NORD_TOOLKIT_PORTABLE_ONLY
    if (platform != Platform::Sdl3 &&
        platform != Platform::Headless) {
        std::fprintf(stderr,
            "Requested platform is unavailable in this toolkit build.\n");
        std::exit(1);
    }
#endif

    s_instance = this;
    base::Locale::setProcessLocale();
    i18n::bindDomain(kTranslationDomain);
#ifdef NORD_TOOLKIT_PORTABLE_ONLY
    if (!m_arguments.empty()) {
        m_applicationId = m_arguments.front();
        const auto separator =
            m_applicationId.find_last_of("/\\\\");
        if (separator != std::string::npos)
            m_applicationId.erase(0, separator + 1);
    }
#else
    std::error_code error;
    m_applicationId = std::filesystem::read_symlink("/proc/self/exe", error).filename();
    // The xdg-activation contract: the token is this process's alone, not
    // its children's. Taken before the font thread starts, as unsetenv() is
    // not thread-safe.
    const char* token = platform == Platform::Wayland ? std::getenv("XDG_ACTIVATION_TOKEN") : nullptr;
    if (token) {
        m_activationToken = token;
        unsetenv("XDG_ACTIVATION_TOKEN");
    }
#endif

    const char* ctype = std::setlocale(LC_CTYPE, nullptr);
    const std::string ctypeLocale = ctype ? ctype : "";
    // Fontconfig reads its configuration and caches while the compositor
    // connection, the appearance settings and the application's views are
    // set up.
    if (platform == Platform::Wayland)
        m_textLoader = std::thread([this, ctypeLocale] { m_text = std::make_unique<TextContext>(ctypeLocale); });
    else
        m_text = std::make_unique<TextContext>(ctypeLocale);

    m_loop = platform == Platform::Embedded ? base::EventLoop::current() : nullptr;
    if (!m_loop) {
        m_ownedLoop = std::make_unique<base::EventLoop>();
        m_loop = m_ownedLoop.get();
    }
#ifdef NORD_TOOLKIT_HAS_SDL3
    if (platform == Platform::Sdl3) {
        if (!initializeSdlBackend(*m_loop))
            std::exit(1);
    }
#endif

    // The appearance settings are on their way and the driver loads while
    // the fonts are read.
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (platform == Platform::Wayland) {
        m_sessionBus = base::dbus::Connection::session(m_loop);
        m_connection = wayland::Connection::open(*m_loop);
        if (!m_connection)
            std::exit(1);
        m_gpu = gpu::EglContext::createInBackground(m_connection->display());
        m_connection->onOutputsChanged = [this] {
            screensChanged();
        };
    }
#endif

    if (platform == Platform::Wayland ||
        platform == Platform::Sdl3) {
        const auto path = nordAppearancePath();

        std::error_code configError;

        std::filesystem::create_directories(
            std::filesystem::path(path).parent_path(),
            configError);

        if (!configError) {
            m_appearanceWatch = base::FileWatch::file(
                path,
                [path] {
                    Theme::setCurrent(
                        loadNordAppearance(path));
                },
                m_loop);
        }

        Theme::setCurrent(loadNordAppearance(path));
    }

#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (m_sessionBus)
        followSessionLanguage(m_sessionBus);
#endif
}

Application::~Application()
{
    m_appearanceWatch.reset();
    if (m_textLoader.joinable())
        m_textLoader.join();
    // Posted tasks may own windows, whose views still need the loop, the
    // connection and the GPU context while they are destroyed. A host's loop
    // keeps its tasks.
    if (m_ownedLoop)
        m_loop->dropPosted();
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    m_languageWatch.reset();
#endif
    m_sessionBus = nullptr;
    clearSubpixelCoverage();
    m_text.reset();
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    m_gpu.reset();
    m_connection.reset();
#endif
#ifdef NORD_TOOLKIT_HAS_SDL3
    if (m_platform == Platform::Sdl3)
        shutdownSdlBackend(*m_loop);
#endif
    m_ownedLoop.reset();
    m_loop = nullptr;
    s_instance = nullptr;
}

Application* Application::instance()
{
    return s_instance;
}

void Application::setWholeScaleRendering(bool enabled)
{
    s_wholeScaleRendering = enabled;
}

bool Application::wholeScaleRendering()
{
    return s_wholeScaleRendering;
}

TextContext& Application::text() const
{
    if (m_textLoader.joinable()) {
        m_textLoader.join();
        if (m_fontsChangedWhileLoading)
            m_text->clearFontCaches();
    }
    return *m_text;
}

void Application::fontsChanged()
{
    if (m_textLoader.joinable())
        m_fontsChangedWhileLoading = true;
    else
        m_text->clearFontCaches();
}

int Application::run()
{
    return m_loop->run();
}

void Application::setMainMenu(Menu* menu)
{
    m_mainMenu = menu;
    for (Window* window : m_windows) {
        if (!window->m_mainMenu && !window->m_transientParent)
            window->updateMainMenu();
    }
}

void Application::setApplicationId(std::string applicationId)
{
    m_applicationId = std::move(applicationId);
    for (Window* window : m_windows) {
        if (!window->m_parent)
            window->m_platform->setAppId(m_applicationId);
    }
}

#ifndef NORD_TOOLKIT_PORTABLE_ONLY
void Application::followSessionLanguage(base::dbus::Connection* bus)
{
    m_languageWatch = std::make_unique<base::SessionLanguage>(bus);
    m_languageChanged = m_languageWatch->changed.connect([this] { languageEnvironmentChanged(); });
}

#endif

void Application::setLanguageEnvironment(const std::map<std::string, std::string>& variables)
{
#ifdef NORD_TOOLKIT_PORTABLE_ONLY
    bool changed = false;

    for (const auto& [name, value] : variables) {
        const char* current = std::getenv(name.c_str());

        if (value.empty() ? current == nullptr
                          : current && value == current)
            continue;

#ifdef _WIN32
        const int result =
            _putenv_s(name.c_str(), value.c_str());
#else
        const int result = value.empty()
            ? unsetenv(name.c_str())
            : setenv(name.c_str(), value.c_str(), 1);
#endif

        if (result != 0)
            throw std::system_error(
                errno ? errno : result,
                std::generic_category(),
                "Unable to update language environment");

        changed = true;
    }

    if (changed) {
        base::Locale::setProcessLocale();
        base::Locale::reloadSystem();
        languageEnvironmentChanged();
    }
#else
    if (base::SessionLanguage::apply(variables))
        languageEnvironmentChanged();
#endif
}

void Application::languageEnvironmentChanged()
{
    const char* ctype = std::setlocale(LC_CTYPE, nullptr);
    text().setLocale(ctype ? ctype : "");
    languageChanged.emit();
    themeChanged();
}

void Application::themeChanged()
{
    clearSubpixelCoverage();
    for (Window* window : m_windows)
        window->handleThemeChanged();
}

void Application::scheduleActiveUpdate()
{
    if (m_activeUpdatePending)
        return;
    m_activeUpdatePending = true;
    const auto update = [this] {
        m_activeUpdatePending = false;
        for (Window* window : std::vector<Window*>(m_windows))
            window->updateActive();
    };
    // Headless windows have no compositor to wait for.
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (m_connection)
        m_connection->sync(update);
    else
#endif
        update();
}

std::vector<Application::Screen> Application::screens() const
{
    std::vector<Screen> screens;
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (!m_connection)
        return screens;
    for (const wayland::Connection::OutputInfo& output : m_connection->outputs()) {
        screens.push_back({output.name,
                           {output.position.x, output.position.y, output.logicalSize.width,
                            output.logicalSize.height},
                           output.workArea, output.scale, output.primary});
    }
#endif
    return screens;
}

bool Application::isConnectionLost() const
{
#ifdef NORD_TOOLKIT_PORTABLE_ONLY
    return false;
#else
    return m_connection && m_connection->isLost();
#endif
}

void Application::quit(int exitCode)
{
    m_loop->quit(exitCode);
}

} // namespace nord::ui
