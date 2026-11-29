// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/popup_glass.h"

#include "ui/theme.h"
#include "ui/softglass_palette.h"

namespace nord::ui {

GlassMaterial popupGlass(bool darkMode)
{
    GlassMaterial glass;
    glass.blurSigma = 6;
    glass.displacement = 20;
    glass.chroma = 0.03;
    glass.saturation = 1.2;
    // A white frost; the blur, not the tint, is what keeps text readable.
    if (darkMode) {
        glass.tintRed = 0.17;
        glass.tintGreen = 0.17;
        glass.tintBlue = 0.19;
    } else {
        glass.tintRed = 1;
        glass.tintGreen = 1;
        glass.tintBlue = 1;
    }
    glass.tintAlpha = 0.6;
    return glass;
}

bool PopupGlass::update(Window& window)
{
    const auto& theme = Theme::current();

    if (!window.backgroundGlassAvailable() ||
        theme.reduceTransparency) {
        if (m_material) {
            window.setBackgroundGlass(std::nullopt);
            m_material.reset();
        }
        return false;
    }

    auto glass = popupGlass(theme.darkMode);

    if (theme.palette) {
        const auto roles = softGlassColors(
            *theme.palette, theme.darkMode);

        glass.blurSigma = 20.;
        glass.bevel = 8.;
        glass.depth = 10.;
        glass.displacement = 3.;
        glass.chroma = .01;
        glass.saturation = .85;

        glass.tintRed = roles.surface.r / 255.;
        glass.tintGreen = roles.surface.g / 255.;
        glass.tintBlue = roles.surface.b / 255.;
        glass.tintAlpha = .20;
    }

    if (m_material != glass) {
        m_material = glass;
        window.setBackgroundGlass(glass);
        window.setTranslucentSubpixelText(false);
    }

    return true;
}

void PopupGlass::prepare(Window& window)
{
    window.setBackgroundColor(Color::rgb(0x000000).withAlpha(0));
    window.setTranslucentSubpixelText(!window.backgroundGlassAvailable());
}

} // namespace nord::ui
