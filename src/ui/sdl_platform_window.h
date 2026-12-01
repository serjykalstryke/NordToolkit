// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/platform_window.h"

struct SDL_Window;

namespace nord::base {
class EventLoop;
}

namespace nord::ui {

SDL_Window* sdlNativeWindow(Window* window);

bool initializeSdlBackend(base::EventLoop& loop);
void shutdownSdlBackend(base::EventLoop& loop);

std::unique_ptr<PlatformWindow> createSdlPlatformWindow(
    Window* window,
    PlatformWindow* parent,
    const PopupPlacement& placement,
    bool grab);

}
