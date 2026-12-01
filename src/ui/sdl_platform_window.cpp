// SPDX-License-Identifier: BSD-3-Clause

#include "ui/sdl_platform_window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <string_view>

#include "base/event_loop.h"
#include "include/core/SkSurface.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/keys.h"
#include "ui/text_context.h"

namespace nord::ui {
namespace {

class SdlWindow;

std::unordered_map<SDL_WindowID, SdlWindow*> windows;
int eventTimer = 0;

std::unordered_map<int, SDL_Cursor*> cursors;

SDL_SystemCursor systemCursor(CursorShape shape)
{
    switch (shape) {
        case CursorShape::Pointer:
            return SDL_SYSTEM_CURSOR_POINTER;
        case CursorShape::Text:
            return SDL_SYSTEM_CURSOR_TEXT;
        case CursorShape::Move:
            return SDL_SYSTEM_CURSOR_MOVE;
        case CursorShape::Grab:
        case CursorShape::Grabbing:
            return SDL_SYSTEM_CURSOR_MOVE;
        case CursorShape::NotAllowed:
            return SDL_SYSTEM_CURSOR_NOT_ALLOWED;
        case CursorShape::ResizeHorizontal:
            return SDL_SYSTEM_CURSOR_EW_RESIZE;
        case CursorShape::ResizeVertical:
            return SDL_SYSTEM_CURSOR_NS_RESIZE;
        default:
            return SDL_SYSTEM_CURSOR_DEFAULT;
    }
}

void applyCursor(CursorShape shape)
{
    if (shape == CursorShape::Blank) {
        SDL_HideCursor();
        return;
    }

    const auto type = systemCursor(shape);
    auto& cursor = cursors[int(type)];

    if (!cursor)
        cursor = SDL_CreateSystemCursor(type);

    SDL_SetCursor(
        cursor ? cursor : SDL_GetDefaultCursor());

    SDL_ShowCursor();
}

uint32_t modifiers(SDL_Keymod mod)
{
    uint32_t result = NoModifier;

    if (mod & SDL_KMOD_SHIFT) result |= ShiftModifier;
    if (mod & SDL_KMOD_CTRL)  result |= ControlModifier;
    if (mod & SDL_KMOD_ALT)   result |= AltModifier;
    if (mod & SDL_KMOD_GUI)   result |= SuperModifier;

    return result;
}

// SDL composition offsets count Unicode characters.
// Nord Toolkit's text editing interface uses UTF-8 bytes.
int utf8ByteOffset(std::string_view text, int64_t characters)
{
    if (characters < 0)
        return -1;

    size_t offset = 0;

    while (offset < text.size() && characters > 0) {
        ++offset;

        while (offset < text.size() &&
               (static_cast<unsigned char>(text[offset])
                & 0xc0) == 0x80)
            ++offset;

        --characters;
    }

    return int(offset);
}

uint32_t translateKey(SDL_Keycode code)
{
    switch (code) {
        case SDLK_BACKSPACE: return key::BackSpace;
        case SDLK_TAB: return key::Tab;
        case SDLK_RETURN: return key::Return;
        case SDLK_ESCAPE: return key::Escape;
        case SDLK_HOME: return key::Home;
        case SDLK_END: return key::End;
        case SDLK_LEFT: return key::Left;
        case SDLK_RIGHT: return key::Right;
        case SDLK_UP: return key::Up;
        case SDLK_DOWN: return key::Down;
        case SDLK_PAGEUP: return key::PageUp;
        case SDLK_PAGEDOWN: return key::PageDown;
        case SDLK_INSERT: return key::Insert;
        case SDLK_DELETE: return key::Delete;
        case SDLK_KP_ENTER: return key::KeypadEnter;
        case SDLK_F1: return key::F1;
        case SDLK_F4: return key::F4;
        default:
            return code <= 0x7f ? code : 0;
    }
}

PointF anchorFraction(PopupAnchor anchor)
{
    switch (anchor) {
        case PopupAnchor::Top:
            return {0.5, 0.0};
        case PopupAnchor::Bottom:
            return {0.5, 1.0};
        case PopupAnchor::Left:
            return {0.0, 0.5};
        case PopupAnchor::Right:
            return {1.0, 0.5};
        case PopupAnchor::TopLeft:
            return {0.0, 0.0};
        case PopupAnchor::BottomLeft:
            return {0.0, 1.0};
        case PopupAnchor::TopRight:
            return {1.0, 0.0};
        case PopupAnchor::BottomRight:
            return {1.0, 1.0};
        default:
            return {0.5, 0.5};
    }
}

SDL_Point popupPosition(
    const PopupPlacement& placement,
    int width,
    int height)
{
    const auto anchor = anchorFraction(placement.anchor);
    const auto gravity = anchorFraction(placement.gravity);
    const auto& rect = placement.anchorRect;

    return {
        int(std::lround(
            rect.x + rect.width * anchor.x +
            placement.offset.x -
            width * (1.0 - gravity.x))),
        int(std::lround(
            rect.y + rect.height * anchor.y +
            placement.offset.y -
            height * (1.0 - gravity.y)))
    };
}

class SdlWindow final : public PlatformWindow
{
public:
    SdlWindow(
        Window* window,
        PlatformWindow* parent,
        const PopupPlacement& placement)
        : PlatformWindow(window),
          m_parent(static_cast<SdlWindow*>(parent)),
          m_placement(placement)
    {
    }

    ~SdlWindow() override
    {
        if (m_native)
            windows.erase(SDL_GetWindowID(m_native));

        if (m_texture)
            SDL_DestroyTexture(m_texture);

        if (m_renderer)
            SDL_DestroyRenderer(m_renderer);

        if (m_native)
            SDL_DestroyWindow(m_native);
    }

    bool isHeadless() const override { return false; }

    Window* toolkitWindow() const { return m_window; }

    void setTitle(const std::string& title) override
    {
        m_title = title;
        if (m_native)
            SDL_SetWindowTitle(m_native, title.c_str());
    }

    void setAppId(const std::string&) override {}

    void setMinimumSize(int width, int height) override
    {
        m_minWidth = width;
        m_minHeight = height;

        if (m_native)
            SDL_SetWindowMinimumSize(m_native, width, height);
    }

    void setMaximumSize(int width, int height) override
    {
        m_maxWidth = width;
        m_maxHeight = height;

        if (m_native)
            SDL_SetWindowMaximumSize(m_native, width, height);
    }

    void setMaximized(bool enabled) override
    {
        m_maximized = enabled;

        if (!m_native)
            return;

        if (enabled)
            SDL_MaximizeWindow(m_native);
        else
            SDL_RestoreWindow(m_native);
    }

    void setFullScreen(bool enabled) override
    {
        m_fullScreen = enabled;

        if (m_native)
            SDL_SetWindowFullscreen(m_native, enabled);
    }

    void minimize() override
    {
        if (m_native)
            SDL_MinimizeWindow(m_native);
    }

    void activate() override
    {
        if (m_native)
            SDL_RaiseWindow(m_native);
    }

    void setTransientParent(PlatformWindow* parent, bool modal) override
    {
        m_transient = static_cast<SdlWindow*>(parent);
        m_modal = modal;
    }

    void setUserResizable(bool enabled) override
    {
        m_resizable = enabled;

        if (m_native)
            SDL_SetWindowResizable(m_native, enabled);
    }

    void startMove() override {}
    void setCursorShape(CursorShape shape) override
    {
        m_cursorShape = shape;

        if (m_native && SDL_GetMouseFocus() == m_native)
            applyCursor(shape);
    }
    void setBlur(const RectF&, double) override {}

    void setTextInput(const TextInputState* state) override
    {
        if (!m_native)
            return;

        if (state) {
            if (!SDL_TextInputActive(m_native)) {
                if (!SDL_StartTextInput(m_native)) {
                    std::fprintf(stderr,
                        "SDL text input: %s\\n",
                        SDL_GetError());
                    return;
                }
            }

            const auto& r = state->cursorRectangle;

            SDL_Rect area{
                int(r.x), int(r.y),
                std::max(1, int(r.width)),
                std::max(1, int(r.height))
            };

            SDL_SetTextInputArea(m_native, &area, 0);
        } else {
            if (SDL_TextInputActive(m_native))
                SDL_StopTextInput(m_native);
        }
    }

    SizeF screenSize() const override
    {
        const auto display = m_native
            ? SDL_GetDisplayForWindow(m_native)
            : SDL_GetPrimaryDisplay();

        SDL_Rect bounds{};

        if (!SDL_GetDisplayUsableBounds(display, &bounds) &&
            !SDL_GetDisplayBounds(display, &bounds))
            return {};

        return {
            double(bounds.w),
            double(bounds.h)
        };
    }

    void setPopupPlacement(
        const PopupPlacement& placement,
        int width,
        int height) override
    {
        m_placement = placement;

        if (!m_native || !m_parent || m_popupHidden)
            return;

        width = std::max(1, width);
        height = std::max(1, height);

        const auto position =
            popupPosition(placement, width, height);

        SDL_SetWindowSize(m_native, width, height);
        SDL_SetWindowPosition(
            m_native, position.x, position.y);
    }

    void hide() override
    {
        if (!m_native || !m_parent)
            return;

        m_popupHidden = true;
        SDL_HideWindow(m_native);
    }

    void show(int width, int height) override
    {
        if (m_native) {
            m_popupHidden = false;
            SDL_ShowWindow(m_native);
            return;
        }

        width = std::max(1, width);
        height = std::max(1, height);

        if (m_parent && m_parent->m_native) {
            const auto position =
                popupPosition(m_placement, width, height);

            m_native = SDL_CreatePopupWindow(
                m_parent->m_native,
                position.x,
                position.y,
                width, height,
                SDL_WINDOW_POPUP_MENU |
                SDL_WINDOW_HIDDEN |
                SDL_WINDOW_HIGH_PIXEL_DENSITY);
        } else {
            SDL_WindowFlags flags =
                SDL_WINDOW_HIDDEN |
                SDL_WINDOW_BORDERLESS |
                SDL_WINDOW_HIGH_PIXEL_DENSITY;

            if (m_resizable)
                flags |= SDL_WINDOW_RESIZABLE;

            m_native = SDL_CreateWindow(
                m_title.c_str(), width, height, flags);
        }

        if (!m_native)
            fail("SDL_CreateWindow");

        if (!m_parent) {
            if (!SDL_SetWindowHitTest(
                    m_native, hitTest, this)) {

                std::fprintf(stderr,
                    "SDL3 window hit testing unavailable: %s\\n",
                    SDL_GetError());

                // Retain usable system decorations when
                // the platform cannot provide hit testing.
                if (!SDL_SetWindowBordered(m_native, true))
                    fail("SDL_SetWindowBordered");
            }
        }

        m_renderer = SDL_CreateRenderer(m_native, "software");

        if (!m_renderer)
            fail("SDL_CreateRenderer");

        windows.emplace(SDL_GetWindowID(m_native), this);

        if (m_minWidth > 0 && m_minHeight > 0)
            SDL_SetWindowMinimumSize(
                m_native, m_minWidth, m_minHeight);

        if (m_maxWidth > 0 && m_maxHeight > 0)
            SDL_SetWindowMaximumSize(
                m_native, m_maxWidth, m_maxHeight);

        if (m_transient && m_transient->m_native) {
            SDL_SetWindowParent(m_native, m_transient->m_native);
            SDL_SetWindowModal(m_native, m_modal);
        }

        SDL_ShowWindow(m_native);

        if (m_maximized)
            SDL_MaximizeWindow(m_native);

        if (m_fullScreen)
            SDL_SetWindowFullscreen(m_native, true);

        configure();
    }

    bool present(
        SizeF size,
        double scale,
        bool,
        const PaintFunction& paint) override
    {
        const int width = int(std::lround(size.width * scale));
        const int height = int(std::lround(size.height * scale));

        if (width <= 0 || height <= 0 || !m_renderer)
            return false;

        if (!m_texture ||
            m_buffer.width() != width ||
            m_buffer.height() != height) {

            if (m_texture)
                SDL_DestroyTexture(m_texture);

            m_texture = SDL_CreateTexture(
                m_renderer,
                SDL_PIXELFORMAT_BGRA32,
                SDL_TEXTUREACCESS_STREAMING,
                width,
                height);

            if (!m_texture)
                fail("SDL_CreateTexture");

            SDL_SetTextureBlendMode(
                m_texture, SDL_BLENDMODE_NONE);

            m_buffer = Image(width, height);
        }

        const auto info = SkImageInfo::Make(
            width, height,
            kBGRA_8888_SkColorType,
            kPremul_SkAlphaType);

        const auto props =
            Application::instance()->text().surfaceProps();

        auto surface = SkSurfaces::WrapPixels(
            info,
            m_buffer.bits(),
            size_t(width) * 4,
            &props);

        if (!surface)
            return false;

        // Full repaint for the initial raster backend.
        paint(surface->getCanvas(), 0);

        if (!SDL_UpdateTexture(
                m_texture, nullptr,
                m_buffer.bits(), width * 4))
            fail("SDL_UpdateTexture");

        if (!SDL_RenderClear(m_renderer) ||
            !SDL_RenderTexture(
                m_renderer, m_texture, nullptr, nullptr) ||
            !SDL_RenderPresent(m_renderer))
            fail("SDL presentation");

        // Deliver frame completion asynchronously.
        m_frameDue = SDL_GetTicksNS() + 16000000;

        return true;
    }

    void completeFrame()
    {
        if (m_frameDue && SDL_GetTicksNS() >= m_frameDue) {
            m_frameDue = 0;
            notifyFrameDone();
        }
    }

    void configure()
    {
        int width = 0, height = 0, pixels = 0, pixelsY = 0;

        SDL_GetWindowSize(m_native, &width, &height);
        SDL_GetWindowSizeInPixels(m_native, &pixels, &pixelsY);

        if (width > 0 && pixels > 0)
            notifyScaleChanged(double(pixels) / width);

        const auto flags = SDL_GetWindowFlags(m_native);

        WindowStates states;
        states.activated = bool(flags & SDL_WINDOW_INPUT_FOCUS);
        states.maximized = bool(flags & SDL_WINDOW_MAXIMIZED);
        states.fullScreen = bool(flags & SDL_WINDOW_FULLSCREEN);

        notifyConfigure(width, height, states);
    }

    void handleEvent(const SDL_Event& event)
    {
        // A dismissed menu may still have queued events
        // before its deferred destruction.
        if (m_popupHidden)
            return;

        switch (event.type) {
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                notifyCloseRequested();
                break;

            case SDL_EVENT_WINDOW_RESIZED:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            case SDL_EVENT_WINDOW_EXPOSED:
            case SDL_EVENT_WINDOW_MAXIMIZED:
            case SDL_EVENT_WINDOW_RESTORED:
            case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
            case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
                configure();
                break;

            case SDL_EVENT_WINDOW_FOCUS_GAINED:
                configure();
                notifyKeyboardEnter();
                break;

            case SDL_EVENT_WINDOW_FOCUS_LOST:
                notifyKeyboardLeave();
                configure();
                break;

            case SDL_EVENT_WINDOW_MOUSE_ENTER: {
                float x, y;
                SDL_GetMouseState(&x, &y);
                applyCursor(m_cursorShape);
                notifyPointerEnter(x, y);
                break;
            }

            case SDL_EVENT_WINDOW_MOUSE_LEAVE:
                notifyPointerLeave();
                break;

            case SDL_EVENT_MOUSE_MOTION:
                notifyPointerMotion(event.motion.x, event.motion.y);
                break;

            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP: {
                MouseButton button;

                switch (event.button.button) {
                    case SDL_BUTTON_LEFT:
                        button = MouseButton::Left;
                        break;
                    case SDL_BUTTON_RIGHT:
                        button = MouseButton::Right;
                        break;
                    case SDL_BUTTON_MIDDLE:
                        button = MouseButton::Middle;
                        break;
                    default:
                        return;
                }

                notifyPointerMotion(
                    event.button.x, event.button.y);

                notifyPointerButton(
                    button,
                    event.type == SDL_EVENT_MOUSE_BUTTON_DOWN,
                    modifiers(SDL_GetModState()));

                break;
            }

            case SDL_EVENT_MOUSE_WHEEL: {
                const double direction =
                    event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED
                    ? -1.0 : 1.0;

                ScrollEvent scroll;
                scroll.deltaX = -event.wheel.x * 40 * direction;
                scroll.deltaY = -event.wheel.y * 40 * direction;
                scroll.value120X = int(-event.wheel.x * 120 * direction);
                scroll.value120Y = int(-event.wheel.y * 120 * direction);
                scroll.modifiers = modifiers(SDL_GetModState());

                notifyPointerScroll(scroll);
                break;
            }

            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP: {
                KeyEvent keyEvent;
                keyEvent.key = translateKey(event.key.key);
                keyEvent.modifiers = modifiers(event.key.mod);
                keyEvent.repeat = event.key.repeat;

                // Controls without active IME input still need
                // printable keys for menu navigation and editing.
                // Never duplicate committed SDL text input.
                if (event.type == SDL_EVENT_KEY_DOWN &&
                    !SDL_TextInputActive(m_native) &&
                    !(keyEvent.modifiers &
                      (ControlModifier |
                       AltModifier |
                       SuperModifier))) {

                    const auto character = SDL_GetKeyFromScancode(
                        event.key.scancode,
                        event.key.mod,
                        false);

                    if (character >= 0x20 &&
                        character <= 0x7e)
                        keyEvent.text =
                            std::string(1, char(character));
                }

                notifyKey(
                    keyEvent,
                    event.type == SDL_EVENT_KEY_DOWN);
                break;
            }

            case SDL_EVENT_TEXT_EDITING: {
                if (!SDL_TextInputActive(m_native))
                    break;

                TextInputEvent textEvent;

                textEvent.preedit =
                    event.edit.text ? event.edit.text : "";

                textEvent.preeditCursorBegin =
                    utf8ByteOffset(
                        textEvent.preedit,
                        event.edit.start);

                textEvent.preeditCursorEnd =
                    event.edit.length >= 0 &&
                    event.edit.start >= 0
                    ? utf8ByteOffset(
                        textEvent.preedit,
                        int64_t(event.edit.start) +
                            event.edit.length)
                    : textEvent.preeditCursorBegin;

                notifyTextInput(textEvent);
                break;
            }

            case SDL_EVENT_TEXT_INPUT: {
                if (!SDL_TextInputActive(m_native))
                    break;

                TextInputEvent textEvent;
                textEvent.commit =
                    event.text.text ? event.text.text : "";

                notifyTextInput(textEvent);
                break;
            }

            default:
                break;
        }
    }

private:
    static SDL_HitTestResult SDLCALL hitTest(
        SDL_Window* native,
        const SDL_Point* point,
        void* data)
    {
        auto* self = static_cast<SdlWindow*>(data);

        const auto flags = SDL_GetWindowFlags(native);

        if (flags & SDL_WINDOW_FULLSCREEN)
            return SDL_HITTEST_NORMAL;

        int width = 0;
        int height = 0;

        if (!SDL_GetWindowSize(native, &width, &height))
            return SDL_HITTEST_NORMAL;

        // Resize handles use logical pixels, independent
        // of the display's physical pixel density.
        constexpr int edge = 6;

        if (self->m_resizable &&
            !(flags & SDL_WINDOW_MAXIMIZED)) {

            const bool left = point->x < edge;
            const bool right = point->x >= width - edge;
            const bool top = point->y < edge;
            const bool bottom = point->y >= height - edge;

            if (top && left)
                return SDL_HITTEST_RESIZE_TOPLEFT;

            if (top && right)
                return SDL_HITTEST_RESIZE_TOPRIGHT;

            if (bottom && left)
                return SDL_HITTEST_RESIZE_BOTTOMLEFT;

            if (bottom && right)
                return SDL_HITTEST_RESIZE_BOTTOMRIGHT;

            if (left)
                return SDL_HITTEST_RESIZE_LEFT;

            if (right)
                return SDL_HITTEST_RESIZE_RIGHT;

            if (top)
                return SDL_HITTEST_RESIZE_TOP;

            if (bottom)
                return SDL_HITTEST_RESIZE_BOTTOM;
        }

        if (self->isWindowDragRegion({
                double(point->x), double(point->y)}))
            return SDL_HITTEST_DRAGGABLE;

        return SDL_HITTEST_NORMAL;
    }

    [[noreturn]] static void fail(const char* operation)
    {
        std::fprintf(stderr, "%s: %s\n",
                     operation, SDL_GetError());
        std::exit(1);
    }

    SDL_Window* m_native = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    SDL_Texture* m_texture = nullptr;

    Image m_buffer;
    SdlWindow* m_parent = nullptr;
    SdlWindow* m_transient = nullptr;
    PopupPlacement m_placement;

    std::string m_title = "Nord Software";

    CursorShape m_cursorShape = CursorShape::Default;

    uint64_t m_frameDue = 0;

    int m_minWidth = 0, m_minHeight = 0;
    int m_maxWidth = 0, m_maxHeight = 0;

    bool m_popupHidden = false;
    bool m_modal = false;
    bool m_resizable = true;
    bool m_maximized = false;
    bool m_fullScreen = false;
};

// Find the root of a popup hierarchy.
SDL_Window* popupRoot(SDL_Window* window)
{
    while (window) {
        auto* parent = SDL_GetWindowParent(window);

        if (!parent)
            break;

        window = parent;
    }

    return window;
}

void dismissOutsidePopups(
    SDL_Window* keep,
    bool keepFamily)
{
    struct Candidate {
        SDL_WindowID id;
        int depth;
    };

    std::vector<Candidate> candidates;

    for (const auto& entry : windows) {
        auto* native = SDL_GetWindowFromID(entry.first);

        if (!native)
            continue;

        const auto flags = SDL_GetWindowFlags(native);

        if (!(flags & SDL_WINDOW_POPUP_MENU) ||
            (flags & SDL_WINDOW_HIDDEN))
            continue;

        bool preserve = false;

        if (keepFamily) {
            preserve = keep &&
                popupRoot(native) == popupRoot(keep);
        } else {
            // Clicking inside a submenu preserves
            // that submenu and all of its ancestors.
            for (auto* current = keep; current;
                 current = SDL_GetWindowParent(current)) {

                if (current == native) {
                    preserve = true;
                    break;
                }
            }
        }

        if (preserve)
            continue;

        int depth = 0;

        for (auto* parent = SDL_GetWindowParent(native);
             parent;
             parent = SDL_GetWindowParent(parent))
            ++depth;

        candidates.push_back({entry.first, depth});
    }

    // Dismiss children before their parents.
    std::sort(
        candidates.begin(),
        candidates.end(),
        [](const Candidate& a, const Candidate& b) {
            return a.depth > b.depth;
        });

    for (const auto& candidate : candidates) {
        auto it = windows.find(candidate.id);

        if (it == windows.end())
            continue;

        auto* native = SDL_GetWindowFromID(candidate.id);

        if (!native ||
            (SDL_GetWindowFlags(native) & SDL_WINDOW_HIDDEN))
            continue;

        SDL_Event close{};
        close.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        close.window.windowID = candidate.id;

        it->second->handleEvent(close);
    }
}

void pumpEvents()
{
    SDL_Event event;
    bool focusChanged = false;

    while (SDL_PollEvent(&event)) {

        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST ||
            event.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
            focusChanged = true;

        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            dismissOutsidePopups(
                SDL_GetWindowFromID(event.button.windowID),
                false);
        }
        if (event.type == SDL_EVENT_CLIPBOARD_UPDATE) {
            Clipboard::changed().emit(
                ClipboardMode::Clipboard);
            continue;
        }

        if (event.type == SDL_EVENT_QUIT) {
            Application::instance()->quit();
            return;
        }

        SDL_WindowID id = 0;

        if (event.type >= SDL_EVENT_WINDOW_FIRST &&
            event.type <= SDL_EVENT_WINDOW_LAST) {
            id = event.window.windowID;
        } else {
            switch (event.type) {
                case SDL_EVENT_MOUSE_MOTION:
                    id = event.motion.windowID;
                    break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    id = event.button.windowID;
                    break;
                case SDL_EVENT_MOUSE_WHEEL:
                    id = event.wheel.windowID;
                    break;
                case SDL_EVENT_KEY_DOWN:
                case SDL_EVENT_KEY_UP:
                    id = event.key.windowID;
                    break;
                case SDL_EVENT_TEXT_EDITING:
                    id = event.edit.windowID;
                    break;
                case SDL_EVENT_TEXT_INPUT:
                    id = event.text.windowID;
                    break;
                default:
                    break;
            }
        }

        if (auto it = windows.find(id); it != windows.end())
            it->second->handleEvent(event);
    }

    // Evaluate focus after processing the event batch.
    // Moving between a menu and its submenu must not
    // dismiss the entire popup family.
    if (focusChanged)
        dismissOutsidePopups(SDL_GetKeyboardFocus(), true);

    // A callback may destroy a window, so iterate over IDs.
    std::vector<SDL_WindowID> ids;

    for (const auto& entry : windows)
        ids.push_back(entry.first);

    for (auto id : ids) {
        if (auto it = windows.find(id); it != windows.end())
            it->second->completeFrame();
    }
}

} // namespace

SDL_Window* sdlNativeWindow(Window* window)
{
    if (!window)
        return nullptr;

    for (const auto& [id, backend] : windows) {
        if (backend->toolkitWindow() == window)
            return SDL_GetWindowFromID(id);
    }

    return nullptr;
}

bool initializeSdlBackend(base::EventLoop& loop)
{
    // Nord Toolkit renders composition text. The host
    // input method remains responsible for candidate UI.
    SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return false;
    }

    std::fprintf(stderr, "Nord Toolkit: SDL3 backend (%s)\n",
                 SDL_GetCurrentVideoDriver());

    eventTimer = loop.startTimer(
        std::chrono::milliseconds(8),
        true,
        pumpEvents);

    return true;
}

void shutdownSdlBackend(base::EventLoop& loop)
{
    if (eventTimer)
        loop.stopTimer(eventTimer);

    eventTimer = 0;

    SDL_SetCursor(SDL_GetDefaultCursor());
    SDL_ShowCursor();

    for (const auto& entry : cursors) {
        if (entry.second)
            SDL_DestroyCursor(entry.second);
    }

    cursors.clear();

    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

std::unique_ptr<PlatformWindow> createSdlPlatformWindow(
    Window* window,
    PlatformWindow* parent,
    const PopupPlacement& placement,
    bool)
{
    return std::make_unique<SdlWindow>(
        window, parent, placement);
}

} // namespace nord::ui
