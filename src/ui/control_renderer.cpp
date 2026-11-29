// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/control_renderer.h"

#include <array>
#include <optional>

#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/softglass_material.h"

namespace nord::ui {
namespace {

void paintCutefishButton(
    Painter& painter,
    const RectF& bounds,
    const ButtonRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    ColorId background = ColorId::ButtonBackground;

    if (state.enabled && state.pressed)
        background = ColorId::ButtonBackgroundPressed;
    else if (state.enabled && state.hovered)
        background = ColorId::ButtonBackgroundHovered;

    const auto corners = theme.continuousCorners
        ? Corners::Continuous
        : Corners::Circular;

    painter.drawRoundedRect(
        bounds,
        {theme.mediumRadius, 0, corners},
        colors.get(background),
        1 / painter.scale(),
        state.focused
            ? colors.get(ColorId::ButtonFocusRing)
            : Color{0, 0, 0, 0});
}

void paintSoftGlassButton(
    Painter& painter,
    const RectF& bounds,
    const ButtonRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    auto material = SoftGlassMaterial::Resin;

    if (!state.enabled)
        material = SoftGlassMaterial::Disabled;
    else if (state.pressed)
        material = SoftGlassMaterial::Pressed;
    else if (state.hovered)
        material = SoftGlassMaterial::Hovered;

    paintSoftGlassMaterial(
        painter, bounds,
        theme.mediumRadius, material, theme);

    if (state.focused)
        paintSoftGlassFocus(
            painter, bounds,
            theme.mediumRadius, theme);
}

const ControlRenderers cutefishRenderers{
    paintCutefishButton,
    false
};

const ControlRenderers softGlassRenderers{
    paintSoftGlassButton,
    true
};

std::array<std::optional<ControlRenderers>, 4>
    registeredRenderers;

} // namespace

bool registerControlRenderers(
    BuiltinThemeId id,
    ControlRenderers renderers)
{
    const auto index = static_cast<std::size_t>(id);

    if (index >= registeredRenderers.size() ||
        !renderers.paintButton ||
        registeredRenderers[index])
        return false;

    registeredRenderers[index] = renderers;
    return true;
}

bool unregisterControlRenderers(BuiltinThemeId id)
{
    const auto index = static_cast<std::size_t>(id);

    if (index >= registeredRenderers.size() ||
        !registeredRenderers[index])
        return false;

    registeredRenderers[index].reset();
    return true;
}

const ControlRenderers& controlRenderersFor(
    const Theme& theme)
{
    const auto id = builtinThemeId(theme);
    const auto index = static_cast<std::size_t>(id);

    if (index < registeredRenderers.size() &&
        registeredRenderers[index])
        return *registeredRenderers[index];

    switch (id) {
    case BuiltinThemeId::Cutefish:
        return cutefishRenderers;

    case BuiltinThemeId::Boreal:
    case BuiltinThemeId::Arctic:
    case BuiltinThemeId::Tundra:
        return softGlassRenderers;
    }

    return cutefishRenderers;
}

} // namespace nord::ui
