// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/control_renderer.h"

#include <array>
#include <optional>

#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"
#include "ui/cell_layout.h"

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

static constexpr double kRadius = 6;
static constexpr double kRingInset = 3;
static constexpr double kHandle = 16;
static constexpr double kHandleMargin = 2;

SoftGlassMaterial toggleMaterial(const ToggleRenderState& state)
{
    if (!state.enabled)
        return SoftGlassMaterial::Disabled;

    if (state.pressed)
        return SoftGlassMaterial::Pressed;

    if (state.checked)
        return SoftGlassMaterial::Engaged;

    if (state.hovered)
        return SoftGlassMaterial::Hovered;

    return SoftGlassMaterial::Resin;
}

// The indicator plate: the accent colour when on, the second background
// with a faint border when off; a focus ring and, for check boxes, an inner
// light edge, both concentric through RoundedRectangle's inset.
static void paintPlate(Painter& painter, const RectF& rect, double radius, bool on, bool focused, bool innerEdge, const ColorProvider& colors)
{
    if (focused) {
        painter.drawRoundedRect(rect.adjusted(-kRingInset, -kRingInset, kRingInset, kRingInset), {radius, -kRingInset},
                                Color{0, 0, 0, 0}, 2, colors.get(ColorId::ToggleFocusRing));
    }
    painter.drawRoundedRect(rect, {radius}, colors.get(on ? ColorId::ToggleBackgroundChecked : ColorId::ToggleBackground),
                            1, colors.get(on ? ColorId::ToggleBorderChecked : ColorId::ToggleBorder));
    if (innerEdge) {
        painter.drawRoundedRect(rect.adjusted(1, 1, -1, -1), {radius, 1}, Color{0, 0, 0, 0}, 1,
                                colors.get(on ? ColorId::CheckBoxInnerEdgeChecked : ColorId::CheckBoxInnerEdge));
    }
}

static Color mix(Color from, Color to, double t)
{
    const auto channel = [t](uint8_t a, uint8_t b) { return uint8_t(a + (b - a) * t + 0.5); };
    return {channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b), channel(from.a, to.a)};
}

void paintCutefishCheckBox(
    Painter& painter,
    const RectF& rect,
    const ToggleRenderState& state,
    const ColorProvider& colors)
{
    painter.save();
    if (!state.enabled)
        painter.multiplyOpacity(0.45);
    paintPlate(painter, rect, kRadius, state.checked, state.focused, true, colors);
    painter.restore();
}

void paintSoftGlassCheckBox(
    Painter& painter,
    const RectF& rect,
    const ToggleRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    paintSoftGlassMaterial(
        painter, rect, kRadius,
        toggleMaterial(state), theme);

    if (state.focused)
        paintSoftGlassFocus(
            painter, rect.adjusted(-2, -2, 2, 2),
            kRadius + 2, theme);
}

void paintCutefishRadioButton(
    Painter& painter,
    const RectF& rect,
    const ToggleRenderState& state,
    const ColorProvider& colors)
{
    painter.save();
    if (!state.enabled)
        painter.multiplyOpacity(0.45);
    paintPlate(painter, rect, rect.width / 2, state.checked, state.focused, false, colors);
    if (state.checked) {
        // A plain rectangle, centred in the plate.
        const double dot = 8;
        painter.drawSmoothRectangle({rect.x + rounding::centeredStart(rect.width, dot),
                                    rect.y + rounding::centeredStart(rect.height, dot), dot, dot},
                                   dot / 2, colors.get(ColorId::ToggleMark));
    }
    painter.restore();
}

void paintSoftGlassRadioButton(
    Painter& painter,
    const RectF& rect,
    const ToggleRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    paintSoftGlassMaterial(
        painter, rect, rect.width / 2,
        toggleMaterial(state), theme);

    if (state.focused)
        paintSoftGlassFocus(
            painter, rect.adjusted(-2, -2, 2, 2),
            rect.width / 2 + 2, theme);

    if (state.checked) {
        const double dot = 8;

        const RectF mark{
            rect.x + (rect.width - dot) / 2,
            rect.y + (rect.height - dot) / 2,
            dot, dot
        };

        painter.fillEllipse(mark,
            state.enabled
                ? roles.engraved
                : theme.disabledText);
    }
}

void paintCutefishSwitch(
    Painter& painter,
    const RectF& rect,
    const ToggleRenderState& state,
    double handlePosition,
    double colorPosition,
    const ColorProvider& colors)
{
    painter.save();
    if (!state.enabled)
        painter.multiplyOpacity(0.5);
    // Plain antialiased rectangles, not snapped.
    painter.drawSmoothRectangle(rect, rect.height / 2,
                                mix(colors.get(ColorId::SwitchTrack), colors.get(ColorId::SwitchTrackOn), colorPosition));
    const double travel = rect.width - kHandle - 2 * kHandleMargin;
    const RectF handle = {rect.x + kHandleMargin + travel * handlePosition,
                          rect.y + (rect.height - kHandle) / 2, kHandle, kHandle};
    painter.drawSmoothRectangle(handle, kHandle / 2, colors.get(ColorId::SwitchHandle));
    painter.restore();
}

void paintSoftGlassSwitch(
    Painter& painter,
    const RectF& rect,
    const ToggleRenderState& state,
    double handlePosition,
    double colorPosition,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    paintSoftGlassMaterial(
        painter, rect, rect.height / 2,
        toggleMaterial(state), theme);

    const double travel =
        rect.width - kHandle - 2 * kHandleMargin;

    const RectF handle{
        rect.x + kHandleMargin + travel * handlePosition,
        rect.y + (rect.height - kHandle) / 2,
        kHandle, kHandle
    };

    // A contrasting molded actuator remains visible
    // against both illuminated and unlit tracks.
    const auto upper = state.enabled
        ? roles.rim
        : mix(roles.rim, roles.surface, .35);

    const auto lower =
        mix(upper, roles.shadow, .45);

    if (!theme.reduceTransparency)
        painter.drawShadow(
            handle, kHandle / 2, .8,
            roles.shadow.withAlpha(.55), {0, .5});

    painter.fillRoundedRect(
        handle, kHandle / 2,
        LinearGradient::vertical(
            handle, upper, lower));

    painter.strokeRoundedRect(
        handle, kHandle / 2, roles.border);

    if (state.focused)
        paintSoftGlassFocus(
            painter, rect, rect.height / 2, theme);
}

CheckMarkStyle cutefishCheckMark(
    bool enabled, const ColorProvider& colors)
{
    return {
        colors.get(ColorId::ToggleMark),
        enabled ? 1. : .45
    };
}

CheckMarkStyle softGlassCheckMark(
    bool enabled, const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    return {
        enabled ? roles.engraved : theme.disabledText,
        1.
    };
}

const ControlRenderers cutefishRenderers{
    paintCutefishButton,
    false,
    paintCutefishCheckBox,
    paintCutefishRadioButton,
    paintCutefishSwitch,
    cutefishCheckMark
};

const ControlRenderers softGlassRenderers{
    paintSoftGlassButton,
    true,
    paintSoftGlassCheckBox,
    paintSoftGlassRadioButton,
    paintSoftGlassSwitch,
    softGlassCheckMark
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
        registeredRenderers[index])
        return false;

    if (!renderers.paintButton &&
        !renderers.paintCheckBox &&
        !renderers.paintRadioButton &&
        !renderers.paintSwitch &&
        !renderers.checkMarkStyle)
        return false;

    const auto& fallback =
        id == BuiltinThemeId::Cutefish
            ? cutefishRenderers
            : softGlassRenderers;

    if (!renderers.paintButton) {
        renderers.paintButton = fallback.paintButton;
        renderers.recessedButtonLabel =
            fallback.recessedButtonLabel;
    }

    if (!renderers.paintCheckBox)
        renderers.paintCheckBox = fallback.paintCheckBox;

    if (!renderers.paintRadioButton)
        renderers.paintRadioButton = fallback.paintRadioButton;

    if (!renderers.paintSwitch)
        renderers.paintSwitch = fallback.paintSwitch;

    if (!renderers.checkMarkStyle)
        renderers.checkMarkStyle = fallback.checkMarkStyle;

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
