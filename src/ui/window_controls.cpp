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
#include "ui/icon_loader.h"
#include "ui/painter.h"
#include "ui/application.h"
#include "ui/header_button.h"
#include "ui/window.h"
#include "ui/theme.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"

namespace nord::ui::window_controls {

static constexpr double kPlate = 14;
static constexpr double kArtwork = 14;
static constexpr double kRim = 0.5;

void paint(Painter& painter, const RectF& bounds, const State& state)
{
    const auto& theme = Theme::current();

    if (theme.palette) {
        const auto appearance = softGlassTheme(
            theme, *theme.palette, state.dark);

        const auto roles = softGlassColors(
            *theme.palette, state.dark);

        const auto plate =
            bounds.adjusted(1, 1, -1, -1);

        const auto material =
            !state.enabled ? SoftGlassMaterial::Disabled :
            state.pressed ? SoftGlassMaterial::Pressed :
            state.hovered ? SoftGlassMaterial::Hovered :
            state.active ? SoftGlassMaterial::Resin :
            SoftGlassMaterial::Disabled;

        paintSoftGlassMaterial(
            painter, plate, 6.,
            material, appearance,
            SoftGlassProfile::Compact);

        const auto ink =
            state.pressed && state.enabled
                ? roles.engraved
                : appearance.text.withAlpha(
                    state.enabled ? .95 : .40);

        const double cx =
            bounds.x + bounds.width / 2;

        const double cy =
            bounds.y + bounds.height / 2;

        Path glyph;

        if (state.artwork == "close") {
            glyph.moveTo({cx - 4, cy - 4});
            glyph.lineTo({cx + 4, cy + 4});
            glyph.moveTo({cx + 4, cy - 4});
            glyph.lineTo({cx - 4, cy + 4});
        } else if (state.artwork == "minimize") {
            glyph.moveTo({cx - 4.5, cy + 2});
            glyph.lineTo({cx + 4.5, cy + 2});
        } else if (state.artwork == "maximize") {
            glyph.moveTo({cx - 4.5, cy - 4.5});
            glyph.lineTo({cx + 4.5, cy - 4.5});
            glyph.lineTo({cx + 4.5, cy + 4.5});
            glyph.lineTo({cx - 4.5, cy + 4.5});
            glyph.close();
        } else if (state.artwork == "restore") {
            glyph.moveTo({cx - 1.5, cy - 3});
            glyph.lineTo({cx - 1.5, cy - 5});
            glyph.lineTo({cx + 5, cy - 5});
            glyph.lineTo({cx + 5, cy + 1.5});
            glyph.lineTo({cx + 3, cy + 1.5});

            glyph.moveTo({cx - 5, cy - 2});
            glyph.lineTo({cx + 2, cy - 2});
            glyph.lineTo({cx + 2, cy + 5});
            glyph.lineTo({cx - 5, cy + 5});
            glyph.close();
        } else if (state.artwork == "tile") {
            glyph.moveTo({cx - 5.5, cy - 4});
            glyph.lineTo({cx + 5.5, cy - 4});
            glyph.lineTo({cx + 5.5, cy + 4});
            glyph.lineTo({cx - 5.5, cy + 4});
            glyph.close();

            glyph.moveTo({cx, cy - 4});
            glyph.lineTo({cx, cy + 4});
        }

        painter.save();
        painter.translate({0, .65});

        painter.strokePath(
            glyph, roles.rim.withAlpha(.35), 1.7);

        painter.restore();
        painter.strokePath(glyph, ink, 1.35);

        return;
    }

    const Color tint = ColorProvider::forMode(state.dark).get(ColorId::HeaderButtonTint);
    const auto centred = [&](double side) {
        return painter.snappedRect({bounds.x + std::round((bounds.width - side) / 2),
                                    bounds.y + std::round((bounds.height - side) / 2), side, side});
    };
    const Rect plate = centred(kPlate);
    // Coloured while the window is active or the pointer is on the row, grey
    // otherwise.
    Color fill = tint.withAlpha((state.dark ? 0.30 : 0.20) + (state.pressed ? 0.12 : 0));
    Color ink = tint;
    if ((state.active || state.hovered || state.pressed) && state.enabled) {
        const Color base = state.artwork == "close" ? Color::rgb(0xEE5A6A)
                : state.artwork == "minimize" ? Color::rgb(0xF4B63F)
                                              : Color::rgb(0x3CC68A);
        fill = state.pressed ? Color{uint8_t(base.r * 0.8), uint8_t(base.g * 0.8), uint8_t(base.b * 0.8), 255}
                             : base;
        ink = Color::rgb(0x000000).withAlpha(0.6);
    }
    painter.save();
    painter.multiplyOpacity(state.enabled ? 1.0 : 0.35);
    painter.fillDeviceRoundedRect(plate, plate.width / 2.0, fill);
    painter.strokeDeviceRoundedRect(plate, plate.width / 2.0, Color::rgb(0x000000).withAlpha(0.12),
                                    kRim * painter.scale());
    if (state.enabled && !state.artwork.empty() && (state.hovered || state.pressed)) {
        const Rect icon = centred(kArtwork);
        sk_sp<SkImage> image = IconLoader::instance().glyph("window-control-" + state.artwork, icon.width, ink);
        painter.drawImage(image.get(), icon.x, icon.y);
    }
    painter.restore();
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
