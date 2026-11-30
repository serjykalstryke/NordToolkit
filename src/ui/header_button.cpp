// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/color_provider.h"
#include "ui/control_renderer.h"
#include "ui/header_button.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "include/core/SkImage.h"

#include "ui/icon_loader.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/window.h"
#include "ui/window_controls.h"

namespace nord::ui {

// The artwork is drawn on a 24-pixel grid; any other size would be soft.

HeaderButton::HeaderButton(std::string artwork, double size)
    : m_artwork(std::move(artwork))
    , m_size(size)
{
    setMovesWindow(true);
}

void HeaderButton::setArtwork(std::string artwork)
{
    m_artwork = std::move(artwork);
    requestPaint();
}

void HeaderButton::setGlyph(std::string name, double size)
{
    m_glyph = std::move(name);
    m_glyphSize = size;
    requestPaint();
}

void HeaderButton::setChecked(bool checked)
{
    if (m_checked == checked)
        return;
    m_checked = checked;
    requestPaint();
}

void HeaderButton::setHighlighted(bool highlighted)
{
    if (m_highlighted == highlighted)
        return;
    m_highlighted = highlighted;
    requestPaint();
}

void HeaderButton::setPlateAlphas(PlateAlphas light, PlateAlphas dark)
{
    m_light = light;
    m_dark = dark;
    requestPaint();
}

void HeaderButton::setGlyphColor(std::optional<Color> color)
{
    if (color == m_glyphColor)
        return;
    m_glyphColor = color;
    requestPaint();
}

void HeaderButton::setWindowControl(bool windowControl)
{
    if (m_windowControl == windowControl)
        return;
    m_windowControl = windowControl;
    requestPaint();
}

void HeaderButton::setGroupHovered(bool hovered)
{
    if (m_groupHovered == hovered)
        return;
    m_groupHovered = hovered;
    requestPaint();
}

void HeaderButton::paintWindowControl(Painter& painter)
{
    const Window* window = this->window();
    window_controls::State state;
    state.artwork = currentArtwork();
    state.dark = window ? window->headerDarkMode() : Theme::current().darkMode;
    state.active = window && window->isActive();
    state.enabled = isEnabled();
    state.hovered = m_hovered || m_groupHovered;
    state.pressed = m_pressed || m_checked;
    window_controls::paint(painter, localRect(), state);
}

void HeaderButton::paint(Painter& painter)
{
    if (m_windowControl) {
        paintWindowControl(painter);
        return;
    }

    const Window* window = this->window();

    const auto& theme = Theme::current();

    const bool dark = window
        ? window->headerDarkMode()
        : theme.darkMode;

    const auto& colors =
        ColorProvider::forMode(dark);

    const auto& alphas = dark ? m_dark : m_light;

    const HeaderButtonRenderState state{
        .artwork = currentArtwork(),
        .glyph = m_glyph,
        .glyphSize = m_glyphSize,
        .size = m_size,
        .hoveredAlpha = alphas.hovered,
        .pressedAlpha = alphas.pressed,
        .enabled = isEnabled(),
        .active = window && window->isActive(),
        .hovered = m_hovered,
        .pressed = m_pressed || m_checked,
        .highlighted = m_highlighted,
        .glyphColor = m_glyphColor
    };

    controlRenderersFor(theme).paintHeaderButton(
        painter, localRect(), state, colors);
}

void HeaderButton::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void HeaderButton::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void HeaderButton::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    m_pressed = true;
    requestPaint();
}

void HeaderButton::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestPaint();
    if (localRect().contains(event.position) && onClicked)
        onClicked();
}

} // namespace nord::ui
