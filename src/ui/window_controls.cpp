// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/window_controls.h"

#include <cmath>
#include <utility>

#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"

#include "ui/bitmap_private.h"
#include "ui/color_provider.h"
#include "ui/control_renderer.h"
#include "ui/icon_loader.h"
#include "ui/painter.h"
#include "ui/application.h"
#include "ui/header_button.h"
#include "ui/window.h"
#include "ui/theme.h"

namespace nord::ui::window_controls {


void paint(Painter& painter, const RectF& bounds, const State& state)
{
    const auto& theme = Theme::current();

    const auto& colors =
        ColorProvider::forMode(state.dark);

    controlRenderersFor(theme).paintWindowControl(
        painter, bounds, state, colors);
}

Bitmap render(const State& state, double scale, Bitmap::Format format)
{
    const int side = int(std::lround(kButton * scale));
    Bitmap bitmap(side, side, format);
    if (bitmap.isNull())
        return bitmap;
    SkBitmap target;
    const SkImageInfo info = SkImageInfo::Make(side, side, skColorType(format), kPremul_SkAlphaType);
    if (!target.installPixels(info, bitmap.bits(), bitmap.stride()))
        return {};
    SkCanvas canvas(target);
    Painter painter(&canvas, scale);
    paint(painter, {0, 0, kButton, kButton}, state);
    return bitmap;
}

} // namespace nord::ui::window_controls


namespace nord::ui {

namespace {

constexpr double kIntegratedButton = 26.;

class IntegratedMaximizeButton final : public HeaderButton
{
public:
    IntegratedMaximizeButton()
        : HeaderButton("maximize", kIntegratedButton)
    {}

protected:
    std::string currentArtwork() const override
    {
        const auto* w = window();

        return w && w->states().maximized
            ? "restore" : "maximize";
    }
};

}

WindowControls::WindowControls()
{
    setSpacing(3);

    m_close = addChild<HeaderButton>(
        "close", kIntegratedButton);

    m_minimize = addChild<HeaderButton>(
        "minimize", kIntegratedButton);

    m_maximize = addChild<IntegratedMaximizeButton>();

    m_tileGap = addChild<View>();
    m_tileGap->setLayoutHints({.preferredWidth = 3});

    m_tile = addChild<HeaderButton>(
        "tile", kIntegratedButton);

    for (auto* button : {
        m_close, m_minimize, m_maximize, m_tile
    }) {
        button->setWindowControl(true);
        button->setMovesWindow(false);
    }

    m_close->setToolTip("Close");
    m_minimize->setToolTip("Minimize");
    m_maximize->setToolTip("Maximize or restore");
    m_tile->setToolTip("Window tiling");

    m_close->onClicked = [this] {
        auto* w = window();

        if (w && w->onCloseRequested)
            w->onCloseRequested();
        else if (w && !w->isPopup())
            Application::instance()->quit();
    };

    m_minimize->onClicked = [this] {
        if (auto* w = window())
            w->minimize();
    };

    m_maximize->onClicked = [this] {
        if (auto* w = window())
            w->setMaximized(!w->states().maximized);
    };

    setTilingAction({});
}

void WindowControls::setCloseVisible(bool visible)
{
    m_close->setVisible(visible);
}

void WindowControls::setMinimizeVisible(bool visible)
{
    m_minimize->setVisible(visible);
}

void WindowControls::setMaximizeVisible(bool visible)
{
    m_maximize->setVisible(visible);
}

void WindowControls::setMinimizeEnabled(bool enabled)
{
    m_minimize->setEnabled(enabled);
}

void WindowControls::setMaximizeEnabled(bool enabled)
{
    m_maximize->setEnabled(enabled);
}

void WindowControls::setTilingAction(
    std::function<void()> action)
{
    const bool available = bool(action);

    m_tile->onClicked = std::move(action);
    m_tile->setVisible(available);
    m_tileGap->setVisible(available);

    requestLayout();
}

void WindowDragRegion::pointerPress(
    const PointerEvent& event)
{
    auto* w = window();

    if (!w || event.button != MouseButton::Left ||
        w->states().fullScreen)
        return;

    w->startMove();
}

} // namespace nord::ui
