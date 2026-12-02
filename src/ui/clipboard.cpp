// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/clipboard.h"
#include "ui/clipboard_mime_types.h"

#include <algorithm>
#include <cstdio>
#include <memory>

#ifdef NORD_TOOLKIT_HAS_SDL3
#include <SDL3/SDL.h>
#endif

#include "base/event_loop.h"
#include "ui/application.h"
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
#include "wayland/connection.h"
#include "wayland/data_device.h"
#include "wayland/primary_selection.h"

#endif

namespace nord::ui {

void MimeData::setData(const std::string& mimeType, std::string bytes)
{
    for (auto& [type, data] : m_formats) {
        if (type == mimeType) {
            data = std::move(bytes);
            return;
        }
    }
    m_formats.emplace_back(mimeType, std::move(bytes));
}

const std::string* MimeData::data(const std::string& mimeType) const
{
    for (const auto& [type, data] : m_formats) {
        if (type == mimeType)
            return &data;
    }
    return nullptr;
}

std::vector<std::string> MimeData::formats() const
{
    std::vector<std::string> types;
    types.reserve(m_formats.size());
    for (const auto& [type, data] : m_formats)
        types.push_back(type);
    return types;
}

void MimeData::setText(const std::string& text)
{
    setData(kClipboardTextMimeTypes[0], text);
}

std::optional<std::string> MimeData::text() const
{
    for (const char* type : kClipboardTextMimeTypes) {
        if (const std::string* bytes = data(type))
            return *bytes;
    }
    return std::nullopt;
}

void MimeData::setUrls(const std::vector<std::string>& urls)
{
    std::string list;
    for (const std::string& url : urls)
        list += url + "\r\n";
    setData("text/uri-list", std::move(list));
}

std::vector<std::string> MimeData::urls() const
{
    std::vector<std::string> urls;
    const std::string* list = data("text/uri-list");
    if (!list)
        return urls;
    size_t start = 0;
    while (start < list->size()) {
        size_t end = list->find('\n', start);
        if (end == std::string::npos)
            end = list->size();
        std::string line = list->substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!line.empty() && line.front() != '#')
            urls.push_back(std::move(line));
        start = end + 1;
    }
    return urls;
}

// Without a compositor connection both selections stay within the process.
static MimeData s_headless[2];

#ifdef NORD_TOOLKIT_HAS_SDL3

static std::unique_ptr<MimeData> s_sdlOffer;

static bool sdlClipboard(ClipboardMode mode)
{
    const auto* app = Application::instance();

    return app &&
        app->platform() == Application::Platform::Sdl3 &&
        mode == ClipboardMode::Clipboard;
}

static bool isTextType(const std::string& type)
{
    for (const char* candidate : kClipboardTextMimeTypes) {
        if (type == candidate)
            return true;
    }

    return false;
}

static const void* SDLCALL sdlClipboardData(
    void* userdata, const char* type, size_t* size)
{
    *size = 0;

    if (!type)
        return nullptr;

    const auto* data = static_cast<const MimeData*>(userdata);
    const auto* bytes = data->data(type);

    if (!bytes)
        return nullptr;

    *size = bytes->size();

    return bytes->data();
}

static void SDLCALL sdlClipboardCleanup(void* userdata)
{
    if (s_sdlOffer.get() == userdata)
        s_sdlOffer.reset();
}

static void setSdlClipboard(const MimeData& data)
{
    if (data.isEmpty()) {
        SDL_ClearClipboardData();
        s_sdlOffer.reset();
        return;
    }

    auto offer = std::make_unique<MimeData>(data);

    if (const auto text = data.text()) {
        for (const char* type : kClipboardTextMimeTypes) {
            if (!offer->hasFormat(type))
                offer->setData(type, *text);
        }
    }

    const auto formats = offer->formats();

    std::vector<const char*> types;

    for (const auto& format : formats)
        types.push_back(format.c_str());

    if (!SDL_SetClipboardData(
            sdlClipboardData,
            sdlClipboardCleanup,
            offer.get(),
            types.data(),
            types.size())) {

        std::fprintf(stderr,
            "Nord clipboard: %s\\n", SDL_GetError());

        SDL_ClearClipboardData();
        return;
    }

    s_sdlOffer = std::move(offer);
}

static std::optional<std::string> getSdlData(
    const std::string& type)
{
    size_t size = 0;

    void* bytes = SDL_GetClipboardData(
        type.c_str(), &size);

    if (!bytes)
        return std::nullopt;

    std::string result(
        static_cast<const char*>(bytes), size);

    SDL_free(bytes);

    return result;
}

#endif

#ifndef NORD_TOOLKIT_PORTABLE_ONLY
static wayland::Selection* selectionFor(ClipboardMode mode)
{
    Application* application = Application::instance();
    if (!application->hasConnection())
        return nullptr;
    wayland::Connection* connection = wayland::Connection::withKeyboardFocus();
    if (!connection)
        connection = &application->connection();
    if (mode == ClipboardMode::Selection)
        return connection->primarySelection();
    return connection->dataDevice();
}

#endif

#ifndef NORD_TOOLKIT_PORTABLE_ONLY
static bool headless()
{
    return !Application::instance()->hasConnection();
}

#endif

base::Signal<ClipboardMode>& Clipboard::changed()
{
    static base::Signal<ClipboardMode> signal;
    return signal;
}

void Clipboard::setText(const std::string& text)
{
    setText(text, ClipboardMode::Clipboard);
}

void Clipboard::setText(const std::string& text, ClipboardMode mode)
{
    MimeData data;
    data.setText(text);
    setMimeData(data, mode);
}

void Clipboard::requestText(std::function<void(std::string text)> callback)
{
    requestText(std::move(callback), ClipboardMode::Clipboard);
}

void Clipboard::requestText(std::function<void(std::string text)> callback, ClipboardMode mode)
{
#ifdef NORD_TOOLKIT_HAS_SDL3
    if (sdlClipboard(mode)) {
        char* bytes = SDL_GetClipboardText();
        std::string result = bytes ? bytes : "";
        SDL_free(bytes);

        Application::instance()->loop().post(
            [callback = std::move(callback),
             result = std::move(result)] {
                callback(result);
            });

        return;
    }
#endif
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (!headless()) {
        wayland::Selection* selection = selectionFor(mode);
        const std::string type = selection ? selection->textMimeType() : std::string();
        if (type.empty()) {
            Application::instance()->loop().post([callback = std::move(callback)] { callback({}); });
            return;
        }
        selection->request(type, [callback = std::move(callback)](std::optional<std::string> text) {
            callback(text.value_or(std::string()));
        });
        return;
    }
#endif
    {
        callback(s_headless[int(mode)].text().value_or(std::string()));
        return;
    }

}

void Clipboard::setMimeData(const MimeData& data, ClipboardMode mode)
{
#ifdef NORD_TOOLKIT_HAS_SDL3
    if (sdlClipboard(mode)) {
        setSdlClipboard(data);
        return;
    }
#endif
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (!headless()) {
        if (wayland::Selection* selection = selectionFor(mode))
            selection->set(data);
        return;
    }
#endif
    {
        s_headless[int(mode)] = data;
        changed().emit(mode);
        return;
    }

}

void Clipboard::clear(ClipboardMode mode)
{
    setMimeData(MimeData(), mode);
}

std::vector<std::string> Clipboard::mimeTypes(ClipboardMode mode)
{
#ifdef NORD_TOOLKIT_HAS_SDL3
    if (sdlClipboard(mode)) {
        size_t count = 0;
        char** formats = SDL_GetClipboardMimeTypes(&count);

        std::vector<std::string> result;

        if (formats) {
            for (size_t i = 0; i < count; ++i)
                result.emplace_back(formats[i]);

            SDL_free(formats);
        }

        if (SDL_HasClipboardText()) {
            for (const char* type : kClipboardTextMimeTypes) {
                if (std::find(result.begin(), result.end(), type)
                    == result.end())
                    result.emplace_back(type);
            }
        }

        return result;
    }
#endif
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (!headless()) {
        wayland::Selection* selection = selectionFor(mode);
        return selection ? selection->mimeTypes() : std::vector<std::string>();
    }
#endif
    {
        // As offered on Wayland: text under every text type.
        std::vector<std::string> types = s_headless[int(mode)].formats();
        if (s_headless[int(mode)].text()) {
            for (const char* type : kClipboardTextMimeTypes) {
                if (std::find(types.begin(), types.end(), type) == types.end())
                    types.push_back(type);
            }
        }
        return types;
    }

}

bool Clipboard::hasText(ClipboardMode mode)
{
#ifdef NORD_TOOLKIT_HAS_SDL3
    if (sdlClipboard(mode))
        return SDL_HasClipboardText();
#endif
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (!headless()) {
        wayland::Selection* selection = selectionFor(mode);
        return selection && !selection->textMimeType().empty();
    }
#endif
    return s_headless[int(mode)].text().has_value();

}

void Clipboard::requestData(const std::string& mimeType,
                            std::function<void(std::optional<std::string> data)> callback, ClipboardMode mode)
{
#ifdef NORD_TOOLKIT_HAS_SDL3
    if (sdlClipboard(mode)) {
        auto result = getSdlData(mimeType);

        if (!result && isTextType(mimeType) &&
            SDL_HasClipboardText()) {

            char* text = SDL_GetClipboardText();

            if (text) {
                result = std::string(text);
                SDL_free(text);
            }
        }

        Application::instance()->loop().post(
            [callback = std::move(callback),
             result = std::move(result)] {
                callback(result);
            });

        return;
    }
#endif

#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (!headless()) {
        wayland::Selection* selection = selectionFor(mode);
        if (!selection) {
            Application::instance()->loop().post([callback = std::move(callback)] { callback(std::nullopt); });
            return;
        }
        selection->request(mimeType, std::move(callback));
        return;
    }
#endif
    {
        const MimeData& held = s_headless[int(mode)];
        if (const std::string* bytes = held.data(mimeType)) {
            callback(*bytes);
        } else {
            const bool textType = std::find(std::begin(kClipboardTextMimeTypes), std::end(kClipboardTextMimeTypes),
                                            mimeType) != std::end(kClipboardTextMimeTypes);
            callback(textType ? held.text() : std::nullopt);
        }
        return;
    }

}

bool Clipboard::ownsData(ClipboardMode mode)
{
#ifdef NORD_TOOLKIT_HAS_SDL3
    if (sdlClipboard(mode))
        return bool(s_sdlOffer);
#endif
#ifndef NORD_TOOLKIT_PORTABLE_ONLY
    if (!headless()) {
        wayland::Selection* selection = selectionFor(mode);
        return selection && selection->ownsData();
    }
#endif
    return !s_headless[int(mode)].isEmpty();

}

bool Clipboard::supportsSelection()
{
#ifdef NORD_TOOLKIT_PORTABLE_ONLY
    return true;
#else
    return headless() || selectionFor(ClipboardMode::Selection) != nullptr;
#endif
}

} // namespace nord::ui
