#include "ui/flush_key_content.h"
// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/control_renderer.h"

#include <map>
#include "ui/window.h"
#include "ui/paper_surface.h"
#include "include/core/SkImage.h"
#include "ui/icon_loader.h"
#include "ui/window_controls.h"
#include "ui/frosted_surface.h"
#include "ui/popup_glass.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <array>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkBlendMode.h"
#include "include/core/SkSurface.h"
#include "ui/path.h"
#include "ui/smooth_rectangle.h"
#include <optional>

#include "ui/color_provider.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/softglass_material.h"
#include "ui/softglass_palette.h"
#include "ui/cell_layout.h"

namespace nord::ui {

namespace detail {

void paintBuiltinFrostedSurface(
    Painter&, RectF, double, FrostedRole,
    double, bool, const Theme&);

void paintBuiltinPaperSurface(
    Painter&, RectF, const PaperStyle&,
    const Theme&);

} // namespace detail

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
                ? (theme.reduceTransparency
                    ? roles.engraved
                    : roles.engraved.withAlpha(.88))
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

    const double radius = rect.height / 2.;

    handlePosition = std::clamp(
        handlePosition, 0., 1.);

    colorPosition = std::clamp(
        colorPosition, 0., 1.);

    // Electrical state is independent of pointer pressure.
    // Disabled: no emission.
    // Off: low standby illumination.
    // On: full internal illumination.

    const double energy = state.enabled
        ? .18 + .82 * colorPosition
        : 0.;

    const auto light =
        softGlassValueLight(1., theme);

    const auto deep =
        mix(roles.well, roles.shadow, .60);

    const auto base =
        mix(deep, roles.pigment, .20);

    // Fixed receiving housing. It never depresses.

    painter.fillRoundedRect(
        rect, radius, deep);

    const auto inner =
        rect.adjusted(1.5, 1.5, -1.5, -1.5);

    const double innerRadius =
        std::max(0., radius - 1.5);

    if (inner.width > 0. && inner.height > 0.) {
        painter.fillRoundedRect(
            inner, innerRadius,
            LinearGradient::vertical(
                inner,
                mix(base, roles.shadow, .20),
                base));

        if (energy > 0.) {
            if (theme.reduceTransparency) {
                painter.fillRoundedRect(
                    inner, innerRadius,
                    mix(base, light, energy));
            } else {
                // Light transmitted through the jelly body.

                painter.fillRoundedRect(
                    inner, innerRadius,
                    light.withAlpha(.72 * energy));

                const auto core = inner.adjusted(
                    1., 2., -1., -2.);

                if (core.width > 0. &&
                    core.height > 0.) {

                    painter.fillRoundedRect(
                        core,
                        core.height / 2.,
                        light.withAlpha(.68 * energy));
                }

                painter.strokeRoundedRect(
                    inner, innerRadius,
                    light.withAlpha(.32 * energy));
            }
        }
    }

    // Permanent polished perimeter.

    painter.strokeRoundedRect(
        rect, radius,
        roles.shadow.withAlpha(.65));

    if (!theme.reduceTransparency) {
        painter.strokeRoundedRect(
            inner, innerRadius,
            roles.rim.withAlpha(
                state.enabled ? .35 : .12));
    }

    // Independent horizontal actuator.
    // No vertical displacement or button depression.

    const double travel = std::max(
        0., rect.width - kHandle - 2 * kHandleMargin);

    const RectF handle{
        rect.x + kHandleMargin +
            travel * handlePosition,
        rect.y + (rect.height - kHandle) / 2.,
        kHandle, kHandle
    };

    const auto upper = state.enabled
        ? mix(roles.rim, light, .12 * energy)
        : mix(roles.well, roles.surface, .35);

    const auto lower =
        mix(upper, roles.shadow, .45);

    if (!theme.reduceTransparency) {
        painter.drawShadow(
            handle, kHandle / 2., .8,
            roles.shadow.withAlpha(.55),
            {0., .5});
    }

    painter.fillRoundedRect(
        handle, kHandle / 2.,
        LinearGradient::vertical(
            handle, upper, lower));

    painter.strokeRoundedRect(
        handle, kHandle / 2.,
        roles.border);

    if (!theme.reduceTransparency &&
        state.enabled) {

        const auto reflection =
            handle.adjusted(2., 2., -2., -2.);

        painter.strokeRoundedRect(
            reflection,
            reflection.height / 2.,
            roles.rim.withAlpha(.40));
    }

    if (state.focused)
        paintSoftGlassFocus(
            painter, rect, radius, theme);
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
        enabled && !theme.reduceTransparency ? .88 : 1.
    };
}

constexpr double sliderTrack = 4;
constexpr double sliderHandle = 22;
constexpr double sliderShadowRadius = 10;
constexpr double sliderShadowOffset = 4;

void paintCutefishSlider(
    Painter& painter, const RectF& bounds,
    const RectF& handle,
    const SliderRenderState& state,
    const ColorProvider& colors)
{
    const double centreY = bounds.height / 2;

    // The track runs between the handle's centres at both ends, its round
    // caps reaching a little past them.
    const double start = sliderHandle / 2 - sliderTrack / 2;
    const double length = std::max(0.0, bounds.width - sliderHandle) + sliderTrack;

    painter.save();
    if (!state.enabled)
        painter.multiplyOpacity(0.4);
    // Rounded rectangles, snapped as the rounded-rectangle shader draws them.
    painter.drawRoundedRect({start, centreY - sliderTrack / 2, length, sliderTrack}, {sliderTrack / 2}, colors.get(ColorId::SliderTrack));
    if (state.value > 0) {
        const double filled = std::max(0.0, bounds.width - sliderHandle) * state.value + sliderTrack;
        painter.drawRoundedRect({start, centreY - sliderTrack / 2, filled, sliderTrack}, {sliderTrack / 2},
                                colors.get(ColorId::SliderTrackFilled));
    }
    if (state.intervals > 0) {
        const int intervals = state.intervals;
        const double travel = std::max(0.0, bounds.width - sliderHandle);
        // Marks only while they stay apart.
        if (intervals > 0 && intervals <= int(travel / 6)) {
            const Color mark = colors.get(ColorId::SliderTickMark);
            for (int i = 0; i <= intervals; ++i) {
                const double x = sliderHandle / 2 + travel * std::min(1.0, double(i) / intervals);
                painter.drawRoundedRect({x - 0.5, centreY + 12, 1, 3}, {0.5}, mark);
            }
        }
    }
    painter.restore();

    painter.save();
    if (!state.enabled)
        painter.multiplyOpacity(0.55);
    const double scale = painter.scale();
    if (state.enabled) {
        // DropShadow radius 10 in device pixels, deviation (radius + 1) / 3.3333.
        const double sigma = (sliderShadowRadius * scale + 1) / 3.3333 / scale;
        painter.drawShadow(handle, sliderHandle / 2, sigma,
                           colors.get(state.pressed ? ColorId::SliderHandleShadowPressed : ColorId::SliderHandleShadow),
                           {0, sliderShadowOffset});
    }
    // A plain antialiased rectangle, its border not pixel aligned.
    const Color fill = colors.get(state.pressed ? ColorId::SliderHandlePressed : ColorId::SliderHandle);
    const Color border = colors.get(ColorId::SliderHandleBorder);
    if (!state.enabled) {
        painter.drawSmoothRectangle(handle, sliderHandle / 2, fill, 0.5, border);
        painter.restore();
        return;
    }
    // Enabled, it is a layer under a drop shadow: the layer texture is
    // copied into the effect's source, padded across by the blur radius
    // (device pixels counted as logical ones), and that drawn where the
    // handle lies. Each copy filters the edge again.
    SkCanvas* canvas = painter.canvas();
    const auto surface = [canvas](int width, int height) {
        const SkImageInfo info = SkImageInfo::MakeN32Premul(width, height);
        sk_sp<SkSurface> made = canvas->makeSurface(info);
        if (!made)
            made = SkSurfaces::Raster(info);
        if (made)
            made->getCanvas()->clear(SK_ColorTRANSPARENT);
        return made;
    };
    const double padding = sliderShadowRadius * scale;
    const int texture = int(std::lround(std::ceil(sliderHandle) * scale));
    const int padded = int(std::lround(std::ceil(sliderHandle + 2 * padding) * scale));
    const sk_sp<SkSurface> layer = surface(texture, texture);
    const sk_sp<SkSurface> source = surface(padded, texture);
    if (layer && source) {
        drawSmoothRoundedRectangle(layer->getCanvas(), {0, 0, sliderHandle, sliderHandle}, sliderHandle / 2, scale, fill, 0.5,
                                  border, 1);
        source->getCanvas()->drawImageRect(layer->makeImageSnapshot(),
                                           SkRect::MakeXYWH(SkScalar(padding * scale), 0, SkScalar(sliderHandle * scale),
                                                            SkScalar(sliderHandle * scale)),
                                           SkSamplingOptions(SkFilterMode::kLinear), nullptr);
        const PointF origin = painter.offset() + handle.topLeft();
        SkPaint paint;
        paint.setAlphaf(float(painter.opacity()));
        canvas->drawImageRect(source->makeImageSnapshot(),
                              SkRect::MakeXYWH(SkScalar((origin.x - padding) * scale), SkScalar(origin.y * scale),
                                               SkScalar((sliderHandle + 2 * padding) * scale), SkScalar(sliderHandle * scale)),
                              SkSamplingOptions(SkFilterMode::kLinear), &paint);
    }
    painter.restore();
}

void paintSoftGlassSlider(
    Painter& painter, const RectF& bounds,
    const RectF& handle,
    const SliderRenderState& state,
    const ColorProvider& colors)
{
    const double centreY = bounds.height / 2;
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    const double value = state.value;
    const double trackHeight = 10.;
    const double travel =
        std::max(0., bounds.width - sliderHandle);

    const RectF track{
        sliderHandle / 2 - trackHeight / 2,
        centreY - trackHeight / 2,
        travel + trackHeight,
        trackHeight
    };

    paintSoftGlassValueTrack(
        painter, track, value, value,
        state.enabled, theme);

    if (state.intervals > 0) {
        const int intervals = state.intervals;

        if (intervals > 0 &&
            intervals <= int(travel / 6)) {

            for (int i = 0; i <= intervals; ++i) {
                const double x =
                    sliderHandle / 2 +
                    travel * double(i) / intervals;

                painter.drawRoundedRect(
                    {x - .5, centreY + 12, 1, 3},
                    {.5}, roles.secondary);
            }
        }
    }

    // Availability at zero, maximum light at full value.
    paintSoftGlassValueHandle(
        painter, handle, 7,
        .15 + .85 * value,
        state.enabled, theme);

    // Recessed grip marks.
    const double cx = handle.x + handle.width / 2;

    for (double offset : {-3., 0., 3.}) {
        painter.drawLine(
            {cx + offset, centreY - 5},
            {cx + offset, centreY + 5},
            roles.engraved.withAlpha(.75),
            1);
    }

    if (state.focused)
        paintSoftGlassFocus(
            painter, handle, 7, theme);
}

void paintCutefishProgressBar(
    Painter& painter, const RectF& bounds,
    const ProgressRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();
    const double radius = std::min(bounds.width, bounds.height) / 2;

    painter.fillRoundedRect(bounds, radius, theme.alternateBackground);
    if (state.indeterminate) {
        const double width = std::max(bounds.height, bounds.width / 3);
        painter.fillRoundedRect({(bounds.width - width) * state.phase, 0, width, bounds.height}, radius,
                                theme.highlight);
    } else if (state.value > 0) {
        // Never shorter than a dot, so a little progress still shows.
        const double width = std::max(bounds.height, bounds.width * state.value);
        painter.fillRoundedRect({0, 0, width, bounds.height}, radius, theme.highlight);
    }
}

void paintSoftGlassProgressBar(
    Painter& painter, const RectF& bounds,
    const ProgressRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    if (state.indeterminate) {
        // Unknown completion: a traveling light,
        // not a fabricated completion percentage.
        paintSoftGlassValueTrack(
            painter, bounds, 1. / 3., .75,
            state.enabled, theme,
            theme.reduceMotion ? 1. / 3.
                               : state.phase * 2. / 3.);
    } else {
        paintSoftGlassValueTrack(
            painter, bounds, state.value, state.value,
            state.enabled, theme);
    }
}

void paintRotary(
    Painter& painter, const RectF& bounds,
    const RotaryRenderState& state,
    const ColorProvider& colors,
    bool softGlass)
{
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        theme.palette.value_or(SoftGlassPalette::Boreal),
        theme.darkMode);

    const double side =
        std::min(bounds.width, bounds.height);

    if (side < 24.)
        return;

    const PointF center{
        bounds.x + bounds.width / 2,
        bounds.y + bounds.height / 2
    };

    const double radius = side / 2;

    const RectF housing{
        center.x - radius,
        center.y - radius,
        side, side
    };

    if (softGlass) {
        paintSoftGlassMaterial(
            painter, housing, radius,
            SoftGlassMaterial::Inset, theme);
    } else {
        painter.fillRoundedRect(
            housing, radius,
            theme.alternateBackground);
    }

    const auto ring = housing.adjusted(5, 5, -5, -5);

    // 264-degree physical travel, beginning at bottom left.
    constexpr double startAngle = -138.;
    constexpr double sweep = -264.;

    Path track;
    track.arcTo(ring, startAngle, sweep);

    painter.strokePath(
        track,
        softGlass ? roles.border
                  : theme.text.withAlpha(.20),
        3.);

    if (state.value > 0.) {
        Path filled;

        filled.arcTo(
            ring, startAngle, sweep * state.value);

        if (!softGlass) {
            painter.strokePath(
                filled,
                state.enabled ? theme.highlight
                            : theme.disabledText,
                3.);
        } else if (state.enabled) {
            const auto light =
                softGlassValueLight(state.value, theme);

            if (!theme.reduceTransparency)
                painter.strokePath(
                    filled,
                    light.withAlpha(.15 * state.value),
                    6.);

            painter.strokePath(filled, light, 3.);
        } else {
            painter.strokePath(
                filled, roles.secondary, 3.);
        }
    }

    const auto dial =
        housing.adjusted(11, 11, -11, -11);

    if (softGlass) {
        paintSoftGlassValueHandle(
            painter, dial, dial.width / 2,
            .8 * state.value, state.enabled, theme);
    } else {
        painter.fillRoundedRect(
            dial, dial.width / 2,
            theme.secondBackground);

        painter.strokeRoundedRect(
            dial, dial.width / 2,
            theme.text.withAlpha(.12));
    }

    const double angle =
        (startAngle + sweep * state.value) *
        std::numbers::pi / 180.;

    const double inner = dial.width * .28;
    const double outer = dial.width * .40;

    const PointF from{
        center.x + inner * std::cos(angle),
        center.y - inner * std::sin(angle)
    };

    const PointF to{
        center.x + outer * std::cos(angle),
        center.y - outer * std::sin(angle)
    };

    Path marker;
    marker.moveTo(from);
    marker.lineTo(to);

    painter.strokePath(
        marker,
        softGlass ? roles.engraved
                  : (state.enabled ? theme.text
                                 : theme.disabledText),
        3.);

    if (softGlass && state.enabled && state.value > 0.)
        painter.strokePath(
            marker,
            softGlassValueLight(state.value, theme), 1.5);

    if (state.focused) {
        if (softGlass) {
            paintSoftGlassFocus(
                painter, housing, radius, theme);
        } else {
            painter.strokeRoundedRect(
                housing, radius,
                theme.highlight.withAlpha(.65));
        }
    }
}

void paintCutefishRotaryKnob(
    Painter& painter, const RectF& bounds,
    const RotaryRenderState& state,
    const ColorProvider& colors)
{
    paintRotary(painter, bounds, state, colors, false);
}

void paintSoftGlassRotaryKnob(
    Painter& painter, const RectF& bounds,
    const RotaryRenderState& state,
    const ColorProvider& colors)
{
    paintRotary(painter, bounds, state, colors, true);
}

double cutefishSliderHandleHeight(double)
{
    return 22.;
}

double softGlassSliderHandleHeight(double boundsHeight)
{
    return std::min(30., boundsHeight);
}

void paintCutefishInput(
    Painter& painter, const RectF& bounds,
    const InputRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto corners = theme.continuousCorners
        ? Corners::Continuous
        : Corners::Circular;

    constexpr double focusRing = 2.;

    if (state.kind == InputKind::ComboBox) {
        const auto background = colors.get(
            state.enabled && !state.editable && state.pressed
                ? ColorId::ComboBoxBackgroundPressed
                : ColorId::ComboBoxBackground);

        painter.drawRoundedRect(
            bounds, {theme.smallRadius, 0, corners},
            background, 1,
            state.enabled && (state.focused || state.open)
                ? colors.get(ColorId::ComboBoxFocusBorder)
                : background);

        return;
    }

    const bool search = state.kind == InputKind::SearchField;

    const double radius = search
        ? bounds.height / 2
        : theme.smallRadius;

    const auto shape = search
        ? Corners::Circular
        : corners;

    const auto fill = state.fill.value_or(
        search
            ? theme.secondBackground
            : theme.alternateBackground);

    painter.drawRoundedRect(
        bounds, {radius, 0, shape}, fill, 1,
        state.focused ? theme.highlight : fill);

    if (state.focused) {
        painter.drawRoundedRect(
            bounds.adjusted(
                -focusRing, -focusRing,
                focusRing, focusRing),
            {radius, -focusRing, shape},
            Color{0, 0, 0, 0}, 2,
            colors.get(ColorId::TextFieldFocusRing));
    }
}

void paintSoftGlassInput(
    Painter& painter, const RectF& bounds,
    const InputRenderState& state,
    const ColorProvider& colors)
{
    // Explicit search field fills retain their original behavior.
    if (state.kind == InputKind::SearchField && state.fill) {
        paintCutefishInput(painter, bounds, state, colors);
        return;
    }

    double illumination = state.focused ? 1. : .32;

    if (state.kind == InputKind::ComboBox) {
        illumination =
            state.open || state.pressed || state.focused
                ? 1.
                : state.hovered ? .44 : .32;
    }

    paintSoftGlassDewdrop(
        painter, bounds, bounds.height / 2,
        state.enabled ? illumination : 0.,
        colors.theme());
}

InputTextStyle cutefishInputTextStyle(
    const ColorProvider& colors)
{
    return {
        colors.get(ColorId::TextFieldPlaceholder),
        false,
        1.,
        .5
    };
}

InputTextStyle softGlassInputTextStyle(
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();
    const bool gel = !theme.reduceTransparency;

    return {
        theme.text.withAlpha(.76),
        gel,
        gel ? .90 : 1.,
        1.
    };
}

void paintCutefishSelection(
    SkCanvas& canvas, const SkRect& bounds,
    double, Color pigment,
    const ColorProvider&)
{
    if (bounds.isEmpty())
        return;

    SkPaint paint;
    paint.setColor(pigment.argb());

    canvas.drawRect(bounds, paint);
}

// Shared translucent selection material for text controls.
void paintJellyTextSelection(
    SkCanvas& canvas,
    const SkRect& bounds,
    double scale,
    Color pigment,
    const Theme& theme,
    double radius,
    double verticalPadding)
{
    if (bounds.isEmpty() || pigment.a == 0)
        return;

    if (!theme.palette || theme.reduceTransparency) {
        paintSoftGlassSelection(
            canvas, bounds, scale, pigment, theme, radius);
        return;
    }

    // Default selections use the same illuminated
    // material as selected DataGrid cells.
    const bool defaultPigment =
        pigment.r == theme.highlight.r &&
        pigment.g == theme.highlight.g &&
        pigment.b == theme.highlight.b;

    if (defaultPigment && scale > 0.) {
        Painter painter(&canvas, scale);

        constexpr double horizontalPadding = 3.;

        const RectF rect{
            bounds.left() / scale - horizontalPadding,
            bounds.top() / scale - verticalPadding,
            bounds.width() / scale + horizontalPadding * 2.,
            bounds.height() / scale + verticalPadding * 2.
        };

        if (rect.width >= 4. && rect.height >= 4.) {
            painter.save();
            painter.clip(rect);

            paintSoftGlassMaterial(
                painter,
                rect,
                std::min(radius, rect.height / 2.),
                SoftGlassMaterial::Engaged,
                theme);

            painter.restore();
            return;
        }

        pigment = softGlassValueLight(1., theme)
            .withAlpha(double(pigment.a) / 255.);
    }

    const double rounding = std::clamp(
        radius * scale,
        0.,
        double(std::min(bounds.width(), bounds.height())) / 2.);

    const auto light = softGlassValueLight(1., theme);

    // Composite the optical material as a translucent body.
    canvas.save();
    canvas.clipRect(bounds);
    canvas.saveLayerAlphaf(&bounds, .82f);

    // Preserve the existing selection material and pigment.
    paintSoftGlassSelection(
        canvas, bounds, scale, pigment, theme, radius);

    // Soft internal illumination, following the body's contour.
    // No artificial highlight stripes.
    SkPaint glow;
    glow.setAntiAlias(true);

    for (int i = 0; i < 8; ++i) {
        const double fraction = double(i) / 7.;
        const double inset =
            scale * .5 + fraction * rounding * .65;

        const auto core = SkRect::MakeLTRB(
            bounds.left() + inset,
            bounds.top() + inset,
            bounds.right() - inset,
            bounds.bottom() - inset);

        if (core.isEmpty())
            continue;

        const auto coreRadius =
            SkScalar(std::max(0., rounding - inset));

        glow.setColor(
            light.withAlpha(
                .035 * double(pigment.a) / 255.).argb());

        canvas.drawRoundRect(
            core, coreRadius, coreRadius, glow);
    }

    canvas.restore();
    canvas.restore();
}

void paintSoftGlassInputSelection(
    SkCanvas& canvas, const SkRect& bounds,
    double scale, Color pigment,
    const ColorProvider& colors)
{
    paintJellyTextSelection(
        canvas, bounds, scale, pigment,
        colors.theme(), 5., 2.);
}

void paintCutefishSegmented(
    Painter& painter, const RectF& bounds,
    const SegmentedRenderState& state,
    std::span<const SegmentRenderItem> items,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    if (state.options) {
        for (const auto& item : items) {
            const auto rect =
                item.bounds.adjusted(2, 2, -2, -2);

            const double radius = rect.height / 2.;

            auto fill = theme.text.withAlpha(.07);

            if (!state.enabled)
                fill = theme.text.withAlpha(.03);
            else if (item.selected || item.pressed)
                fill = theme.highlight.withAlpha(.35);
            else if (item.hovered)
                fill = theme.highlight.withAlpha(.16);

            painter.fillRoundedRect(rect, radius, fill);

            if (state.enabled && item.focused)
                painter.strokeRoundedRect(
                    rect, radius, theme.highlight);
        }

        return;
    }


    const auto corners = theme.continuousCorners
        ? Corners::Continuous
        : Corners::Circular;

    constexpr double inset = 2.;

    const Color plate =
        colors.get(ColorId::SegmentedControlPlate);

    const double tabRadius = theme.smallRadius + 2;

    if (!state.tabs) {
        painter.drawRoundedRect(
            bounds, {bounds.height / 2},
            state.trackColor.value_or(
                colors.get(ColorId::SegmentedControlTrack)));
    } else {
        painter.drawRoundedRect(
            bounds, {tabRadius, 0, corners},
            colors.get(ColorId::SegmentedTabBackground));
    }

    const auto selected = std::find_if(
        items.begin(), items.end(),
        [](const SegmentRenderItem& item) {
            return item.selected;
        });

    if (selected == items.end())
        return;

    const RectF item = selected->bounds;

    if (!state.tabs) {
        const RectF highlight =
            item.adjusted(inset, inset, -inset, -inset);

        painter.drawShadow(
            highlight, highlight.height / 2, 1.2,
            colors.get(ColorId::SegmentedControlPlateShadow),
            {0, 1});

        painter.drawSmoothRectangle(
            highlight, highlight.height / 2, plate);
    } else {
        const Color shadow =
            colors.get(ColorId::SegmentedTabPlateShadow);

        if (shadow.a > 0)
            painter.drawShadow(
                item.adjusted(inset, inset, -inset, -inset),
                theme.smallRadius, .9, shadow);

        painter.drawRoundedRect(
            item.adjusted(inset, inset, -inset, -inset),
            {tabRadius, inset, corners}, plate);
    }
}

void paintSoftGlassSegmented(
    Painter& painter, const RectF& bounds,
    const SegmentedRenderState& state,
    std::span<const SegmentRenderItem> items,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();
    const double radius = state.options
        ? bounds.height / 2.
        : theme.mediumRadius;

    paintSoftGlassMaterial(
        painter, bounds, radius,
        SoftGlassMaterial::Toolbar, theme);

    if (state.trackColor)
        painter.fillRoundedRect(
            bounds, radius, *state.trackColor);

    for (const auto& item : items) {
        const auto rect =
            item.bounds.adjusted(2, 2, -2, -2);

        const double buttonRadius = state.options
            ? rect.height / 2.
            : radius;

        auto material = SoftGlassMaterial::Resin;

        if (!state.enabled)
            material = SoftGlassMaterial::Disabled;
        else if (item.pressed)
            material = SoftGlassMaterial::Pressed;
        else if (item.selected)
            material = SoftGlassMaterial::Engaged;
        else if (item.hovered)
            material = SoftGlassMaterial::Hovered;

        paintSoftGlassMaterial(
            painter, rect, buttonRadius, material, theme,
            state.options
                ? SoftGlassProfile::Automatic
                : SoftGlassProfile::Compact);

        if (!state.enabled && item.selected)
            painter.strokeRoundedRect(
                rect, buttonRadius,
                theme.disabledText.withAlpha(.65));

        if (state.enabled && item.focused)
            paintSoftGlassFocus(
                painter, rect, buttonRadius, theme);
    }
}

SegmentLabelStyle cutefishSegmentLabel(
    const SegmentLabelState& state,
    const ColorProvider&)
{
    if (!state.enabled)
        return {ColorId::DisabledText, false};

    if (state.pressed && state.pressShown)
        return {ColorId::SegmentedControlTextPressed, false};

    return {std::nullopt, false};
}

SegmentLabelStyle softGlassSegmentLabel(
    const SegmentLabelState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    if (!state.enabled)
        return {theme.disabledText, true};

    if (state.pressed || state.selected)
        return {roles.engraved, true};

    return {std::nullopt, true};
}

void paintCutefishPopup(
    Painter& painter, const RectF& bounds,
    const PopupRenderState& state,
    const Path* outline,
    const ColorProvider& colors)
{
    if (state.backdropAvailable)
        return;

    const auto& theme = colors.theme();

    if (outline)
        painter.fillPath(
            *outline, theme.secondBackground);
    else
        painter.fillRoundedRect(
            bounds, theme.windowRadius,
            theme.secondBackground);
}

void paintSoftGlassPopup(
    Painter& painter, const RectF& bounds,
    const PopupRenderState& state,
    const Path* outline,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    if (outline) {
        if (!state.backdropAvailable) {
            const auto roles = softGlassColors(
                *theme.palette, theme.darkMode);

            painter.fillPath(*outline, roles.surface);
        }

        return;
    }

    if (state.kind == PopupKind::DropDown) {
        paintSoftGlassDewdrop(
            painter, bounds,
            theme.windowRadius, .20, theme,
            state.backdropAvailable
                ? DewdropSurface::Backdrop
                : DewdropSurface::Popup);
    } else {
        paintFrostedSurface(
            painter, bounds,
            theme.windowRadius,
            FrostedRole::Floating,
            .78, state.backdropAvailable, theme);
    }
}

GlassMaterial cutefishPopupMaterial(
    const ColorProvider& colors)
{
    return popupGlass(colors.darkMode());
}

GlassMaterial softGlassPopupMaterial(
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    auto glass = popupGlass(theme.darkMode);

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

    return glass;
}

void paintCutefishMenuItem(
    Painter& painter, const RectF& bounds,
    const MenuItemRenderState& state,
    const ColorProvider& colors)
{
    if (!state.current || !state.enabled)
        return;

    const auto& theme = colors.theme();

    const auto corners = theme.continuousCorners
        ? Corners::Continuous
        : Corners::Circular;

    painter.drawRoundedRect(
        bounds,
        {theme.windowRadius - 5., 0, corners},
        colors.get(ColorId::MenuHighlight));
}

void paintSoftGlassMenuItem(
    Painter& painter, const RectF& bounds,
    const MenuItemRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto rect =
        bounds.adjusted(1., 1., -1., -1.);

    if (state.dropDown) {
        if (state.enabled && state.checked) {
            paintSoftGlassMaterial(
                painter, rect, rect.height / 2,
                SoftGlassMaterial::Engaged, theme);
        } else {
            const double illumination =
                !state.enabled ? 0. :
                state.current ? .65 : .20;

            paintSoftGlassDewdrop(
                painter, rect, rect.height / 2,
                illumination, theme);
        }

        return;
    }

    const bool active = state.enabled &&
        (state.current || state.submenuOpen);

    const auto material =
        !state.enabled
            ? SoftGlassMaterial::Disabled
        : state.checked
            ? SoftGlassMaterial::Engaged
        : active
            ? SoftGlassMaterial::Hovered
            : SoftGlassMaterial::Resin;

    paintSoftGlassMaterial(
        painter, rect, 8., material, theme,
        SoftGlassProfile::Compact);

    if (active && state.checked)
        paintSoftGlassFocus(
            painter, rect, 8., theme);
}

void paintStandardMenuSeparator(
    Painter& painter, const RectF& bounds,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();
    const double height = 1 / painter.scale();

    painter.drawRoundedRect(
        {
            bounds.x + theme.largeSpacing,
            bounds.y + (bounds.height - height) / 2,
            bounds.width - 2 * theme.largeSpacing,
            height
        },
        {0}, colors.get(ColorId::MenuSeparator));
}

MenuItemTextStyle cutefishMenuItemText(
    const MenuItemRenderState& state,
    const ColorProvider&)
{
    const bool active = state.enabled &&
        (state.current || state.submenuOpen);

    const std::optional<ColorRecipe> text =
        !state.enabled
            ? std::optional<ColorRecipe>(
                ColorId::MenuDisabledText)
        : active
            ? std::optional<ColorRecipe>(
                ColorId::HighlightedText)
            : std::nullopt;

    return {
        text,
        !state.enabled
            ? ColorId::MenuDisabledText
        : active
            ? ColorId::HighlightedText
            : ColorId::MenuShortcutText,
        active
            ? ColorId::HighlightedText
        : state.enabled
            ? ColorId::MenuArrow
            : ColorId::MenuArrowDisabled,
        false
    };
}

MenuItemTextStyle softGlassMenuItemText(
    const MenuItemRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    const Color ink =
        !state.enabled
            ? theme.disabledText
        : state.checked
            ? roles.engraved
        : state.dropDown
            ? theme.text
        : theme.darkMode
            ? roles.navText
            : roles.engraved;

    return {
        ink, ink, ink, !state.dropDown
    };
}

void paintCutefishNavigation(
    Painter& painter, const RectF& bounds,
    const NavigationRenderState& state,
    const Theme& theme)
{
    constexpr double radius = 9.;

    if (state.enabled && state.selected) {
        painter.fillRoundedRect(
            bounds, radius, theme.highlight);
    } else if (state.enabled && state.hovered) {
        painter.fillRoundedRect(
            bounds, radius,
            theme.text.withAlpha(.08));
    }

    if (state.enabled && state.focused)
        painter.strokeRoundedRect(
            bounds, radius, theme.highlight, 2);
}

void paintSoftGlassNavigation(
    Painter& painter, const RectF& bounds,
    const NavigationRenderState& state,
    const Theme& theme)
{
    constexpr double radius = 9.;

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    const auto material =
        !state.enabled ? SoftGlassMaterial::Disabled :
        state.pressed ? SoftGlassMaterial::Pressed :
        state.selected ? SoftGlassMaterial::NavEngaged :
        state.hovered ? SoftGlassMaterial::Hovered :
        SoftGlassMaterial::Resin;

    paintSoftGlassMaterial(
        painter, bounds, radius,
        material, theme,
        SoftGlassProfile::Compact);

    if (state.enabled && state.branchActive) {
        painter.fillRoundedRect(
            {
                5.,
                bounds.height / 2 - 5. +
                    softGlassContentOffset(
                        bounds, radius, material, theme),
                3., 10.
            },
            1.5,
            softGlassValueLight(1., theme));
    }

    if (!state.enabled && state.selected)
        painter.strokeRoundedRect(
            bounds, radius, roles.navMuted);

    if (state.enabled && state.focused)
        paintSoftGlassFocus(
            painter, bounds, radius, theme);
}

NavigationTextStyle cutefishNavigationText(
    const NavigationRenderState& state,
    const Theme& theme)
{
    const Color ink = !state.enabled
        ? theme.disabledText
        : state.selected
            ? theme.highlightedText
            : theme.text;

    return {
        ink,
        state.selected || state.branchActive ? 600 : 400,
        false
    };
}

NavigationTextStyle softGlassNavigationText(
    const NavigationRenderState& state,
    const Theme& theme)
{
    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    Color ink;

    if (!state.enabled)
        ink = theme.darkMode
            ? roles.navMuted.withAlpha(.75)
            : theme.disabledText;
    else if (state.selected || state.pressed)
        ink = theme.reduceTransparency
            ? (state.selected && !state.pressed
                ? roles.navText
                : theme.text)
            : roles.engraved;
    else
        ink = theme.darkMode
            ? roles.navText
            : roles.engraved;

    return {
        ink,
        state.selected || state.branchActive ? 600 : 400,
        true
    };
}

void paintCutefishScrollBar(
    Painter& painter, const RectF&,
    const ScrollBarRenderState& state,
    const ColorProvider& colors)
{
    if (state.opacity <= 0.)
        return;

    constexpr double inset = 1.;

    const auto thumb = colors.get(
        state.dragging
            ? ColorId::ScrollBarThumbDragging
            : ColorId::ScrollBarThumb);

    const auto ink = thumb.withAlpha(
        thumb.a / 255.0 * state.opacity);

    const double width = state.thickness - 2 * inset;

    const RectF handle = state.vertical
        ? RectF{
            inset, state.handleStart,
            width, state.handleLength
          }
        : RectF{
            state.handleStart, inset,
            state.handleLength, width
          };

    painter.drawSmoothRectangle(
        handle, colors.theme().smallRadius, ink);
}

void paintSoftGlassScrollBar(
    Painter& painter,
    const RectF& bounds,
    const ScrollBarRenderState& state,
    const ColorProvider& colors)
{
    if (state.opacity <= 0. ||
        state.handleLength <= 0.)
        return;

    const auto& theme = colors.theme();

    // A floating handle, with no painted track.
    constexpr double inset = 1.;

    const RectF handle = state.vertical
        ? RectF{
            bounds.x + inset,
            bounds.y + state.handleStart,
            bounds.width - inset * 2.,
            state.handleLength
        }
        : RectF{
            bounds.x + state.handleStart,
            bounds.y + inset,
            state.handleLength,
            bounds.height - inset * 2.
        };

    if (handle.width <= 2. || handle.height <= 2.)
        return;

    const double radius =
        std::min(handle.width, handle.height) / 2.;

    const double opacity =
        std::clamp(state.opacity, 0., 1.);

    if (!theme.palette || theme.reduceTransparency) {
        painter.fillRoundedRect(
            handle, radius,
            theme.highlight.withAlpha(opacity));

        return;
    }

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    const auto light = softGlassValueLight(1., theme);

    const double energy =
        !state.enabled ? .10 :
        state.dragging ? 1. :
        state.hovered ? .90 :
        state.moving ? .78 : .40;

    // Composite the complete jelly material as a translucent
    // object, independently of the scrollbar's visibility fade.
    const double materialOpacity =
        state.dragging ? .86 :
        state.hovered ? .80 :
        state.moving ? .74 : .68;

    painter.canvas()->saveLayerAlphaf(
        nullptr, float(materialOpacity));

    // Pigmented translucent body.
    painter.fillRoundedRect(
        handle,
        radius,
        theme.highlight.withAlpha(
            (.70 + energy * .20) * opacity));

    // Color depth along the perimeter.
    painter.strokeRoundedRect(
        handle.adjusted(.5, .5, -.5, -.5),
        std::max(0., radius - .5),
        roles.shadow.withAlpha(.32 * opacity));

    // Build a soft luminous interior using graduated
    // translucent layers rather than a flat highlight.
    for (int i = 0; i < 10; ++i) {
        const double fraction = i / 9.;
        const double margin =
            .7 + fraction * radius * .48;

        const auto core = handle.adjusted(
            margin, margin, -margin, -margin);

        if (core.width <= 0. || core.height <= 0.)
            continue;

        painter.fillRoundedRect(
            core,
            std::max(0., radius - margin),
            light.withAlpha(
                (.025 + energy * .075) * opacity));
    }

    // A narrow optical reflection along one edge.
    const double cross = state.vertical
        ? handle.width : handle.height;

    const double sheenWidth =
        std::max(1., cross * .20);

    const double endInset =
        std::min(radius, state.handleLength * .20);

    const RectF sheen = state.vertical
        ? RectF{
            handle.x + cross * .20,
            handle.y + endInset,
            sheenWidth,
            handle.height - endInset * 2.
        }
        : RectF{
            handle.x + endInset,
            handle.y + cross * .20,
            handle.width - endInset * 2.,
            sheenWidth
        };

    if (sheen.width > 0. && sheen.height > 0.) {
        painter.fillRoundedRect(
            sheen,
            sheenWidth / 2.,
            roles.rim.withAlpha(
                (.22 + energy * .48) * opacity));
    }

    painter.canvas()->restore();
}

void paintStandardScrollIndicator(
    Painter& painter, const RectF& bounds,
    const ColorProvider& colors)
{
    painter.drawSmoothRectangle(
        bounds, bounds.width / 2,
        colors.get(ColorId::MenuScrollIndicator));
}

void paintCutefishDialogButton(
    Painter& painter, const RectF& bounds,
    const DialogButtonRenderState& state,
    const ColorProvider& colors)
{
    constexpr double focusRing = 3.;
    const double radius = bounds.height / 2;

    const auto action = colors.get(
        state.destructive
            ? ColorId::DestructiveAction
            : ColorId::Highlight);

    const Color surface = state.primary
        ? action
        : colors.get(ColorId::DialogButtonBackground);

    Color fill = surface;

    if (state.enabled && state.pressed)
        fill = surface.darker(1.08);
    else if (state.enabled && state.hovered)
        fill = state.primary
            ? surface.lighter(1.05)
            : colors.get(
                ColorId::DialogButtonBackgroundHovered);

    const double pixel = 1 / painter.scale();

    painter.drawRoundedRect(
        bounds, {radius}, fill, pixel,
        state.primary
            ? action.darker(1.25)
            : colors.get(ColorId::DialogButtonBorder));

    const auto innerEdge = colors.get(
        state.primary
            ? ColorId::DialogButtonProminentInnerEdge
            : ColorId::DialogButtonInnerEdge);

    if (innerEdge.a > 0) {
        painter.drawRoundedRect(
            bounds.adjusted(
                pixel, pixel, -pixel, -pixel),
            {radius, pixel},
            Color{0, 0, 0, 0}, pixel, innerEdge);
    }

    if (state.focused) {
        painter.drawRoundedRect(
            bounds.adjusted(
                -focusRing, -focusRing,
                focusRing, focusRing),
            {radius, -focusRing},
            Color{0, 0, 0, 0}, 2,
            state.primary
                ? action.withAlpha(.3)
                : colors.get(
                    ColorId::DialogButtonFocusRing));
    }
}

void paintSoftGlassDialogButton(
    Painter& painter, const RectF& bounds,
    const DialogButtonRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto material =
        !state.enabled ? SoftGlassMaterial::Disabled :
        state.pressed ? SoftGlassMaterial::Pressed :
        state.primary ? SoftGlassMaterial::Engaged :
        state.hovered ? SoftGlassMaterial::Hovered :
        SoftGlassMaterial::Resin;

    constexpr double corner = 9.;

    paintSoftGlassMaterial(
        painter, bounds, corner,
        material, theme,
        SoftGlassProfile::Compact);

    if (state.primary && state.destructive &&
        state.enabled) {

        const auto face = bounds.adjusted(
            2., state.pressed ? 4. : 2.,
            -2., -2.);

        const auto upper = Color::rgb(
            state.hovered ? 0xC15C56 : 0xAC514B);

        const auto lower = Color::rgb(0x713530);

        if (theme.reduceTransparency) {
            painter.fillRoundedRect(
                face, 7., lower);
        } else {
            painter.fillRoundedRect(
                face, 7.,
                LinearGradient::vertical(
                    face, upper, lower));

            painter.strokeRoundedRect(
                face, 7.,
                Color::rgb(0xECA19A).withAlpha(.65));
        }
    }

    if (state.focused)
        paintSoftGlassFocus(
            painter, bounds, corner, theme);
}

DialogButtonTextStyle cutefishDialogButtonText(
    const DialogButtonRenderState& state,
    const ColorProvider&)
{
    return {
        state.primary
            ? std::optional<ColorRecipe>(
                ColorId::DialogButtonProminentText)
            : std::nullopt,
        false
    };
}

DialogButtonTextStyle softGlassDialogButtonText(
    const DialogButtonRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    const auto ink =
        !state.enabled ? theme.disabledText :
        state.primary && state.destructive
            ? Color::rgb(0xFFF4EF) :
        state.pressed && theme.reduceTransparency
            ? theme.text :
        state.primary || state.pressed
            ? roles.engraved :
        theme.darkMode
            ? roles.navText :
            roles.engraved;

    return {ink, true};
}

// Classic dialogs already have a window background.
void paintCutefishDialogSurface(
    Painter&, const RectF&, bool,
    const ColorProvider&)
{
}

void paintSoftGlassDialogSurface(
    Painter& painter, const RectF& bounds,
    bool backdropAvailable,
    const ColorProvider& colors)
{
    paintFrostedSurface(
        painter, bounds, 14.,
        FrostedRole::Floating, .78,
        backdropAvailable, colors.theme());
}

GlassMaterial cutefishDialogMaterial(
    const ColorProvider& colors)
{
    return popupGlass(colors.darkMode());
}

GlassMaterial softGlassDialogMaterial(
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    GlassMaterial glass;

    glass.blurSigma = 20.;
    glass.bevel = 8.;
    glass.depth = 10.;
    glass.displacement = 3.;
    glass.chroma = .01;
    glass.saturation = .85;

    glass.tintRed = roles.surface.r / 255.;
    glass.tintGreen = roles.surface.g / 255.;
    glass.tintBlue = roles.surface.b / 255.;
    glass.tintAlpha = .15;

    return glass;
}

constexpr double windowControlPlate = 14.;
constexpr double windowControlArtwork = 14.;
constexpr double windowControlRim = .5;

void paintCutefishWindowControl(
    Painter& painter, const RectF& bounds,
    const window_controls::State& state,
    const ColorProvider& colors)
{
    const Color tint = colors.get(ColorId::HeaderButtonTint);
    const auto centred = [&](double side) {
        return painter.snappedRect({bounds.x + std::round((bounds.width - side) / 2),
                                    bounds.y + std::round((bounds.height - side) / 2), side, side});
    };
    const Rect plate = centred(windowControlPlate);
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
                                    windowControlRim * painter.scale());
    if (state.enabled && !state.artwork.empty() && (state.hovered || state.pressed)) {
        const Rect icon = centred(windowControlArtwork);
        sk_sp<SkImage> image = IconLoader::instance().glyph("window-control-" + state.artwork, icon.width, ink);
        painter.drawImage(image.get(), icon.x, icon.y);
    }
    painter.restore();
}

void paintSoftGlassWindowControl(
    Painter& painter, const RectF& bounds,
    const window_controls::State& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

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
        bounds.y + bounds.height / 2 +
        softGlassContentOffset(
            plate, 6., material, appearance);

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
    painter.strokePath(
        glyph,
        state.enabled && !theme.reduceTransparency
            ? ink.withAlpha(ink.a / 255. * .90)
            : ink,
        1.35);
}

void paintStandardHeaderButton(
    Painter& painter, const RectF& bounds,
    const HeaderButtonRenderState& state,
    const ColorProvider& colors)
{
    const Color tint =
        colors.get(ColorId::HeaderButtonTint);

    const Rect box = painter.deviceRect(bounds);

    const double iconSize =
        state.glyph.empty() ? 24. : state.glyphSize;

    const Rect icon = painter.snappedRect({
        bounds.x + std::round((bounds.width - iconSize) / 2),
        bounds.y + std::round((bounds.height - iconSize) / 2),
        iconSize, iconSize
    });

    if (state.enabled &&
        (state.pressed || state.hovered || state.highlighted)) {

        const double alpha = state.pressed
            ? state.pressedAlpha
            : state.hoveredAlpha;

        const int margin = int(std::lround(
            state.size * .1 * painter.scale()));

        int plate =
            std::min(box.width, box.height) - 2 * margin;

        if ((plate - icon.width) % 2 != 0)
            plate -= 1;

        painter.fillDeviceRoundedRect(
            {
                icon.x + (icon.width - plate) / 2,
                icon.y + (icon.height - plate) / 2,
                plate, plate
            },
            plate / 2.0, tint.withAlpha(alpha));
    }

    if (state.artwork.empty() && state.glyph.empty())
        return;

    const double opacity = !state.enabled
        ? .35 : state.active ? 1. : .6;

    const Color ink = state.glyphColor.value_or(tint);

    sk_sp<SkImage> image = state.glyph.empty()
        ? IconLoader::instance().glyph(
            "window-" + state.artwork, icon.width, ink)
        : IconLoader::instance().glyph(
            state.glyph, icon.width, ink);

    painter.save();
    painter.multiplyOpacity(opacity);
    painter.drawImage(image.get(), icon.x, icon.y);
    painter.restore();
}

std::optional<RecessedLabelStyle>
cutefishRecessedLabelStyle(const Theme&)
{
    return std::nullopt;
}

std::optional<RecessedLabelStyle>
softGlassRecessedLabelStyle(const Theme& theme)
{
    if (!theme.palette || theme.reduceTransparency)
        return std::nullopt;

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    return RecessedLabelStyle{
        roles.rim.withAlpha(.56),
        roles.shadow.withAlpha(.48)
    };
}

void paintCutefishSplitDivider(
    Painter& painter, const RectF& bounds,
    const SplitDividerRenderState& state,
    const Theme& theme)
{
    if (bounds.height < 12. ||
        (!state.hovered && !state.dragging &&
         !state.focused))
        return;

    const double length =
        std::min(48., bounds.height - 8.);

    const RectF handle{
        bounds.width / 2 - 1.5,
        (bounds.height - length) / 2,
        3., length
    };

    painter.fillRoundedRect(
        handle, 1.5,
        theme.text.withAlpha(
            state.dragging ? .9 :
            state.hovered ? .6 : .25));
}

void paintSoftGlassSplitDivider(
    Painter& painter, const RectF& bounds,
    const SplitDividerRenderState& state,
    const Theme& theme)
{
    if (bounds.height < 12. ||
        (!state.hovered && !state.dragging &&
         !state.focused))
        return;

    const double length =
        std::min(48., bounds.height - 8.);

    const RectF handle{
        bounds.width / 2 - 1.5,
        (bounds.height - length) / 2,
        3., length
    };

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    painter.fillRoundedRect(
        handle, 1.5, roles.well);

    if (state.enabled) {
        const double illumination =
            state.dragging ? 1. :
            state.hovered ? .44 : .32;

        painter.fillRoundedRect(
            handle, 1.5,
            softGlassValueLight(1., theme)
                .withAlpha(illumination));
    }

    if (state.focused) {
        painter.strokeRoundedRect(
            handle.adjusted(-1, -2, 1, 2),
            2., roles.focus);
    }
}

void paintCutefishTextArea(
    Painter& painter, const RectF& bounds,
    const TextAreaRenderState& state,
    const ColorProvider& colors)
{
    const double height = state.focused ? 2. : 1.;

    painter.fillRoundedRect(
        {
            bounds.x,
            bounds.bottom() - height -
                state.bottomPadding / 2.,
            bounds.width,
            height
        },
        0., colors.theme().background);
}

void paintSoftGlassTextArea(
    Painter& painter, const RectF& bounds,
    const TextAreaRenderState& state,
    const ColorProvider& colors)
{
    paintSoftGlassDewdrop(
        painter, bounds, 12.,
        !state.enabled ? 0. :
            state.focused ? 1. : .32,
        colors.theme());
}

TextAreaSelectionStyle cutefishTextAreaSelectionStyle(
    const ColorProvider&)
{
    return {false, std::nullopt};
}

TextAreaSelectionStyle softGlassTextAreaSelectionStyle(
    const ColorProvider& colors)
{
    if (colors.theme().reduceTransparency)
        return {false, std::nullopt};

    return {true, .90};
}

void paintCutefishTextAreaSelection(
    SkCanvas& canvas, const SkRect& bounds,
    double scale, Color pigment, double,
    const ColorProvider& colors)
{
    paintCutefishSelection(
        canvas, bounds, scale, pigment, colors);
}

void paintSoftGlassTextAreaSelection(
    SkCanvas& canvas, const SkRect& bounds,
    double scale, Color pigment, double radius,
    const ColorProvider& colors)
{
    paintJellyTextSelection(
        canvas, bounds, scale, pigment,
        colors.theme(), radius, .5);
}

void paintCutefishFloatingPanelShadow(
    Painter&, const RectF&, const Theme&)
{
    // Classic floating panels have no optical shadow.
}

void paintSoftGlassFloatingPanelShadow(
    Painter& painter, const RectF& bounds,
    const Theme& theme)
{
    if (theme.reduceTransparency)
        return;

    painter.drawOuterShadow(
        bounds,
        12.,
        Corners::Circular,
        6.,
        Color::rgb(0x000000).withAlpha(.38),
        {0., 4.});
}

void paintCutefishWindowPerimeter(
    Painter&, RectF, double, bool,
    const WindowStates&, const Theme&)
{
    // Classic windows have no additional optical edge.
}

void paintSoftGlassWindowPerimeter(
    Painter& painter,
    RectF bounds,
    double radius,
    bool active,
    const WindowStates& states,
    const Theme& theme)
{
    if (!theme.palette ||
        states.maximized ||
        states.fullScreen ||
        states.tiled)
        return;

    if (bounds.width < 8. ||
        bounds.height < 8.)
        return;

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    radius = std::clamp(
        radius, 0.,
        std::min(bounds.width, bounds.height) / 2.);

    // The perimeter is an optical edge inside
    // the window, not an additional frame.
    const auto outer =
        bounds.adjusted(1., 1., -1., -1.);

    const auto inner =
        bounds.adjusted(3., 3., -3., -3.);

    const double outerRadius =
        std::max(0., radius - 1.);

    const double innerRadius =
        std::max(0., radius - 3.);

    Path edge;

    edge.setFillRule(Path::FillRule::EvenOdd);

    edge.addRoundedRect(
        outer, outerRadius, outerRadius);

    edge.addRoundedRect(
        inner, innerRadius, innerRadius);

    if (theme.reduceTransparency) {
        painter.fillPath(
            edge,
            active ? roles.border : roles.well);

        return;
    }

    // Ambient light reflects off the upper glass
    // shoulder and falls into shadow at the base.
    const double strength = active ? 1. : .40;

    painter.fillPath(
        edge,
        LinearGradient{
            outer.topLeft(),
            {outer.right(), outer.bottom()},
            {
                {0., roles.rim.withAlpha(.68 * strength)},
                {.20, roles.rim.withAlpha(.42 * strength)},
                {.52, roles.rim.withAlpha(.15 * strength)},
                {.82, roles.shadow.withAlpha(.24 * strength)},
                {1., roles.shadow.withAlpha(.50 * strength)}
            }
        });

    // Fine inner reflection suggests thickness.
    painter.strokeRoundedRect(
        inner,
        innerRadius,
        roles.rim.withAlpha(.11 * strength));
}

void paintCutefishContentTile(
    Painter& painter,
    const RectF& bounds,
    const ContentTileRenderState& state,
    const ColorProvider& colors)
{
    if (!state.enabled || bounds.width <= 0 || bounds.height <= 0)
        return;

    const auto& theme = colors.theme();
    const double radius = theme.bigRadius;

    if (state.pressed) {
        painter.fillRoundedRect(
            bounds, radius, theme.highlight.withAlpha(.24));
    } else if (state.selected) {
        painter.fillRoundedRect(
            bounds, radius, theme.highlight.withAlpha(.16));
    } else if (state.hovered) {
        painter.fillRoundedRect(
            bounds, radius, theme.text.withAlpha(.07));
    }

    if (state.focused || state.selected) {
        painter.strokeRoundedRect(
            bounds, radius, theme.highlight);
    }
}

void paintSoftGlassContentTile(
    Painter& painter,
    const RectF& bounds,
    const ContentTileRenderState& state,
    const ColorProvider& colors)
{
    if (bounds.width <= 0 || bounds.height <= 0)
        return;

    const auto& theme = colors.theme();
    const double radius =
        std::min(bounds.width, bounds.height) * .22;

    auto material = SoftGlassMaterial::Resin;

    if (!state.enabled)
        material = SoftGlassMaterial::Disabled;
    else if (state.pressed)
        material = SoftGlassMaterial::Pressed;
    else if (state.selected)
        material = SoftGlassMaterial::Engaged;
    else if (state.hovered)
        material = SoftGlassMaterial::Hovered;

    paintSoftGlassMaterial(
        painter,
        bounds,
        radius,
        material,
        theme,
        SoftGlassProfile::Automatic,
        state.enabled
            ? state.pigment
            : std::optional<Color>{});

    if (state.focused) {
        paintSoftGlassFocus(
            painter, bounds, radius, theme);
    }
}

const ControlRenderers cutefishRenderers{
    paintCutefishButton,
    false,
    paintCutefishCheckBox,
    paintCutefishRadioButton,
    paintCutefishSwitch,
    cutefishCheckMark,
    paintCutefishSlider,
    paintCutefishProgressBar,
    paintCutefishRotaryKnob,
    cutefishSliderHandleHeight,
    6.,
    paintCutefishInput,
    cutefishInputTextStyle,
    paintCutefishSelection,
    paintCutefishSegmented,
    cutefishSegmentLabel,
    paintCutefishPopup,
    cutefishPopupMaterial,
    paintCutefishMenuItem,
    paintStandardMenuSeparator,
    cutefishMenuItemText,
    paintCutefishNavigation,
    cutefishNavigationText,
    paintCutefishScrollBar,
    paintStandardScrollIndicator,
    8.,
    false,
    paintCutefishDialogButton,
    cutefishDialogButtonText,
    paintCutefishDialogSurface,
    cutefishDialogMaterial,
    false,
    false,
    paintCutefishWindowControl,
    paintStandardHeaderButton,
    detail::paintBuiltinFrostedSurface,
    detail::paintBuiltinPaperSurface,
    cutefishRecessedLabelStyle,
    paintCutefishSplitDivider,
    ScrollViewStyle{0., 0., false},
    paintCutefishTextArea,
    cutefishTextAreaSelectionStyle,
    paintCutefishTextAreaSelection,
    paintCutefishFloatingPanelShadow,
    FloatingPanelBackdropStyle{false, 24., 8.},
    paintCutefishWindowPerimeter,
    nullptr,
    nullptr,
    paintCutefishContentTile
};

const ControlRenderers softGlassRenderers{
    paintSoftGlassButton,
    true,
    paintSoftGlassCheckBox,
    paintSoftGlassRadioButton,
    paintSoftGlassSwitch,
    softGlassCheckMark,
    paintSoftGlassSlider,
    paintSoftGlassProgressBar,
    paintSoftGlassRotaryKnob,
    softGlassSliderHandleHeight,
    16.,
    paintSoftGlassInput,
    softGlassInputTextStyle,
    paintSoftGlassInputSelection,
    paintSoftGlassSegmented,
    softGlassSegmentLabel,
    paintSoftGlassPopup,
    softGlassPopupMaterial,
    paintSoftGlassMenuItem,
    paintStandardMenuSeparator,
    softGlassMenuItemText,
    paintSoftGlassNavigation,
    softGlassNavigationText,
    paintSoftGlassScrollBar,
    paintStandardScrollIndicator,
    14.,
    true,
    paintSoftGlassDialogButton,
    softGlassDialogButtonText,
    paintSoftGlassDialogSurface,
    softGlassDialogMaterial,
    true,
    true,
    paintSoftGlassWindowControl,
    paintStandardHeaderButton,
    detail::paintBuiltinFrostedSurface,
    detail::paintBuiltinPaperSurface,
    softGlassRecessedLabelStyle,
    paintSoftGlassSplitDivider,
    ScrollViewStyle{8., 6., true},
    paintSoftGlassTextArea,
    softGlassTextAreaSelectionStyle,
    paintSoftGlassTextAreaSelection,
    paintSoftGlassFloatingPanelShadow,
    FloatingPanelBackdropStyle{true, 24., 8.},
    paintSoftGlassWindowPerimeter,
    nullptr,
    nullptr,
    paintSoftGlassContentTile
};

std::array<std::optional<ControlRenderers>, 4>
    registeredRenderers;

using NamedRendererRegistry = std::map<
    std::string,
    ControlRenderers,
    std::less<>
>;

NamedRendererRegistry& namedRendererRegistry()
{
    static NamedRendererRegistry registry;
    return registry;
}

const ControlRenderers& builtinRendererFamily(
    BuiltinThemeId id)
{
    return id == BuiltinThemeId::Cutefish
        ? cutefishRenderers
        : softGlassRenderers;
}

bool completeControlRenderers(
    ControlRenderers& renderers,
    const ControlRenderers& fallback)
{
    if (!renderers.paintButton &&
        !renderers.paintCheckBox &&
        !renderers.paintRadioButton &&
        !renderers.paintSwitch &&
        !renderers.checkMarkStyle &&
        !renderers.paintSlider &&
        !renderers.paintProgressBar &&
        !renderers.paintRotaryKnob &&
        !renderers.sliderHandleHeight &&
        renderers.progressBarHeight == 0. &&
        !renderers.paintInput &&
        !renderers.inputTextStyle &&
        !renderers.paintSelection &&
        !renderers.paintSegmented &&
        !renderers.segmentLabelStyle &&
        !renderers.paintPopup &&
        !renderers.popupGlassMaterial &&
        !renderers.paintMenuItem &&
        !renderers.paintMenuSeparator &&
        !renderers.menuItemTextStyle &&
        !renderers.paintNavigation &&
        !renderers.navigationTextStyle &&
        !renderers.paintImageSelector &&
        !renderers.paintImageSelectorGloss &&
        !renderers.paintScrollBar &&
        !renderers.paintScrollIndicator &&
        renderers.scrollBarThickness == 0. &&
        !renderers.persistentScrollBar.has_value() &&
        !renderers.paintDialogButton &&
        !renderers.dialogButtonTextStyle &&
        !renderers.paintDialogSurface &&
        !renderers.dialogGlassMaterial &&
        !renderers.dialogGlassEnabled.has_value() &&
        !renderers.dynamicDialogButtons.has_value() &&
        !renderers.paintWindowControl &&
        !renderers.paintHeaderButton &&
        !renderers.paintFrostedSurface &&
        !renderers.paintPaperSurface &&
        !renderers.recessedLabelStyle &&
        !renderers.paintSplitDivider &&
        !renderers.scrollViewStyle.has_value() &&
        !renderers.paintTextArea &&
        !renderers.textAreaSelectionStyle &&
        !renderers.paintTextAreaSelection &&
        !renderers.paintFloatingPanelShadow &&
        !renderers.floatingPanelBackdropStyle.has_value() &&
        !renderers.paintWindowPerimeter &&
        !renderers.paintContentTile)
        return false;

    if (renderers.floatingPanelBackdropStyle) {
        const auto& style =
            *renderers.floatingPanelBackdropStyle;

        if (!std::isfinite(style.padding) ||
            !std::isfinite(style.blurSigma) ||
            style.padding < 0. ||
            style.blurSigma < 0.)
            return false;
    }

    if (renderers.scrollViewStyle) {
        const auto& style = *renderers.scrollViewStyle;

        if (!std::isfinite(style.edgeInset) ||
            !std::isfinite(style.cornerGap) ||
            style.edgeInset < 0. ||
            style.cornerGap < 0.)
            return false;
    }

    if (!std::isfinite(renderers.scrollBarThickness) ||
        renderers.scrollBarThickness < 0. ||
        (renderers.scrollBarThickness > 0. &&
         renderers.scrollBarThickness < 4.))
        return false;

    if (!std::isfinite(renderers.progressBarHeight) ||
        renderers.progressBarHeight < 0.)
        return false;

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

    if (!renderers.paintSlider)
        renderers.paintSlider = fallback.paintSlider;

    if (!renderers.paintProgressBar)
        renderers.paintProgressBar = fallback.paintProgressBar;

    if (!renderers.paintRotaryKnob)
        renderers.paintRotaryKnob = fallback.paintRotaryKnob;

    if (!renderers.sliderHandleHeight)
        renderers.sliderHandleHeight = fallback.sliderHandleHeight;

    if (renderers.progressBarHeight == 0.)
        renderers.progressBarHeight = fallback.progressBarHeight;

    if (!renderers.paintInput)
        renderers.paintInput = fallback.paintInput;

    if (!renderers.inputTextStyle)
        renderers.inputTextStyle = fallback.inputTextStyle;

    if (!renderers.paintSelection)
        renderers.paintSelection = fallback.paintSelection;

    if (!renderers.paintSegmented)
        renderers.paintSegmented = fallback.paintSegmented;

    if (!renderers.segmentLabelStyle)
        renderers.segmentLabelStyle = fallback.segmentLabelStyle;

    if (!renderers.paintPopup)
        renderers.paintPopup = fallback.paintPopup;

    if (!renderers.popupGlassMaterial)
        renderers.popupGlassMaterial =
            fallback.popupGlassMaterial;

    if (!renderers.paintMenuItem)
        renderers.paintMenuItem =
            fallback.paintMenuItem;

    if (!renderers.paintMenuSeparator)
        renderers.paintMenuSeparator =
            fallback.paintMenuSeparator;

    if (!renderers.menuItemTextStyle)
        renderers.menuItemTextStyle =
            fallback.menuItemTextStyle;

    if (!renderers.paintNavigation)
        renderers.paintNavigation =
            fallback.paintNavigation;

    if (!renderers.navigationTextStyle)
        renderers.navigationTextStyle =
            fallback.navigationTextStyle;

    if (!renderers.paintScrollBar)
        renderers.paintScrollBar =
            fallback.paintScrollBar;

    if (!renderers.paintScrollIndicator)
        renderers.paintScrollIndicator =
            fallback.paintScrollIndicator;

    if (renderers.scrollBarThickness == 0.)
        renderers.scrollBarThickness =
            fallback.scrollBarThickness;

    if (!renderers.persistentScrollBar.has_value())
        renderers.persistentScrollBar =
            fallback.persistentScrollBar;

    if (!renderers.paintDialogButton)
        renderers.paintDialogButton =
            fallback.paintDialogButton;

    if (!renderers.dialogButtonTextStyle)
        renderers.dialogButtonTextStyle =
            fallback.dialogButtonTextStyle;

    if (!renderers.paintDialogSurface)
        renderers.paintDialogSurface =
            fallback.paintDialogSurface;

    if (!renderers.dialogGlassMaterial)
        renderers.dialogGlassMaterial =
            fallback.dialogGlassMaterial;

    if (!renderers.dialogGlassEnabled.has_value())
        renderers.dialogGlassEnabled =
            fallback.dialogGlassEnabled;

    if (!renderers.dynamicDialogButtons.has_value())
        renderers.dynamicDialogButtons =
            fallback.dynamicDialogButtons;

    if (!renderers.paintWindowControl)
        renderers.paintWindowControl =
            fallback.paintWindowControl;

    if (!renderers.paintHeaderButton)
        renderers.paintHeaderButton =
            fallback.paintHeaderButton;

    if (!renderers.paintFrostedSurface)
        renderers.paintFrostedSurface =
            fallback.paintFrostedSurface;

    if (!renderers.paintPaperSurface)
        renderers.paintPaperSurface =
            fallback.paintPaperSurface;

    if (!renderers.recessedLabelStyle)
        renderers.recessedLabelStyle =
            fallback.recessedLabelStyle;

    if (!renderers.paintSplitDivider)
        renderers.paintSplitDivider =
            fallback.paintSplitDivider;

    if (!renderers.scrollViewStyle.has_value())
        renderers.scrollViewStyle =
            fallback.scrollViewStyle;

    if (!renderers.paintTextArea)
        renderers.paintTextArea =
            fallback.paintTextArea;

    if (!renderers.textAreaSelectionStyle)
        renderers.textAreaSelectionStyle =
            fallback.textAreaSelectionStyle;

    if (!renderers.paintTextAreaSelection)
        renderers.paintTextAreaSelection =
            fallback.paintTextAreaSelection;

    if (!renderers.paintFloatingPanelShadow)
        renderers.paintFloatingPanelShadow =
            fallback.paintFloatingPanelShadow;

    if (!renderers.floatingPanelBackdropStyle.has_value())
        renderers.floatingPanelBackdropStyle =
            fallback.floatingPanelBackdropStyle;

    if (!renderers.paintWindowPerimeter)
        renderers.paintWindowPerimeter =
            fallback.paintWindowPerimeter;

    if (!renderers.paintContentTile)
        renderers.paintContentTile =
            fallback.paintContentTile;

    return true;
}

} // namespace

bool registerControlRenderers(
    BuiltinThemeId id,
    ControlRenderers renderers)
{
    const auto index = static_cast<std::size_t>(id);

    if (index >= registeredRenderers.size() ||
        registeredRenderers[index])
        return false;

    if (!completeControlRenderers(
            renderers, builtinRendererFamily(id)))
        return false;

    registeredRenderers[index] = renderers;

    return true;
}

bool registerControlRenderers(
    std::string_view id,
    ControlRenderers renderers)
{
    if (const auto builtin = findBuiltinTheme(id))
        return registerControlRenderers(
            *builtin, renderers);

    const auto* definition = findNamedTheme(id);

    if (!definition)
        return false;

    auto& registry = namedRendererRegistry();

    if (registry.find(id) != registry.end())
        return false;

    const auto& fallback =
        builtinRendererFamily(
            definition->rendererBase);

    if (!completeControlRenderers(
            renderers, fallback))
        return false;

    return registry.emplace(
        definition->id, renderers).second;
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

bool unregisterControlRenderers(std::string_view id)
{
    if (const auto builtin = findBuiltinTheme(id))
        return unregisterControlRenderers(*builtin);

    auto& registry = namedRendererRegistry();

    const auto found = registry.find(id);

    if (found == registry.end())
        return false;

    registry.erase(found);

    return true;
}

const ControlRenderers& controlRenderersFor(
    const Theme& theme)
{
    if (!theme.themeId.empty()) {
        const auto* definition =
            findNamedTheme(theme.themeId);

        if (definition) {
            const auto& variant = theme.darkMode
                ? definition->dark
                : definition->light;

            // Protect inherited renderer contracts when
            // callers manually modify legacy palette data.
            if (theme.palette == variant.palette) {
                const auto& registry =
                    namedRendererRegistry();

                const auto found =
                    registry.find(definition->id);

                if (found != registry.end())
                    return found->second;

                return builtinRendererFamily(
                    definition->rendererBase);
            }
        }
    }

    const auto id = builtinThemeId(theme);
    const auto index = static_cast<std::size_t>(id);

    if (index < registeredRenderers.size() &&
        registeredRenderers[index])
        return *registeredRenderers[index];

    return builtinRendererFamily(id);
}


RectF imageSelectorFaceRect(
    const RectF& bounds,
    const ToggleRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();

    // Flat themes do not physically displace the artwork.
    if (!theme.palette || theme.reduceTransparency)
        return bounds;

    const double radius = std::clamp(
        theme.mediumRadius, 0.,
        std::min(bounds.width, bounds.height) / 2.);

    const double seam =
        std::clamp(radius * .20, 1.5, 3.5);

    const bool pressed =
        state.enabled && (state.pressed || state.checked);
    const bool down =
        state.enabled && (state.pressed || state.checked);

    // Match the existing SoftGlass optical body.
    return bounds.adjusted(
        pressed ? seam * 1.25 : seam,
        pressed ? seam * 2.2 :
            down ? seam * 1.5 : seam * .45,
        pressed ? -seam * 1.25 : -seam,
        pressed ? -seam * .25 :
            down ? -seam * .55 : -seam * 1.3);
}

void paintImageSelectorGloss(
    Painter& painter,
    const RectF& bounds,
    const ToggleRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();
    const auto& renderers = controlRenderersFor(theme);

    if (renderers.paintImageSelectorGloss) {
        renderers.paintImageSelectorGloss(
            painter, bounds, state, colors);
        return;
    }

    if (!theme.palette || theme.reduceTransparency)
        return;

    if (bounds.width < 2 || bounds.height < 2)
        return;

    const double radius = std::clamp(
        theme.mediumRadius - 3.0,
        0.0,
        std::min(bounds.width, bounds.height) / 2);

    const Color light = Color::rgb(0xFFFFFF);

    // Illuminate the artwork without placing a
    // translucent white veil over its pigments.
    const double illumination =
        !state.enabled ? 0.0 :
        state.pressed || state.checked ? .90 :
        state.hovered ? .38 : .15;

    if (illumination > 0.0) {
        painter.save();
        painter.clipRoundedRect(bounds, radius);

        SkPaint transmission;
        transmission.setColor(SK_ColorWHITE);
        transmission.setAlphaf(
            float(illumination * painter.opacity()));
        transmission.setBlendMode(SkBlendMode::kSoftLight);

        painter.canvas()->drawPaint(transmission);

        painter.restore();
    }

    // Available controls retain their polished finish.
    // Disabled controls appear comparatively matte.
    const double strength = !state.enabled ? .20 :
        state.pressed || state.checked ? 1.0 :
        state.hovered ? .95 : .85;

    // Transparent laminated surface, preserving the
    // artwork's underlying pigments and detail.
    const LinearGradient reflection{
        bounds.topLeft(),
        {bounds.x, bounds.bottom()},
        {
            {0.00, light.withAlpha(.16 * strength)},
            {0.08, light.withAlpha(.10 * strength)},
            {0.24, light.withAlpha(.035 * strength)},
            {0.48, light.withAlpha(.005 * strength)},
            {1.00, light.withAlpha(0)}
        }
    };

    painter.fillRoundedRect(
        bounds, radius, reflection);

    // A faint reflection along the polished edge.
    painter.strokeRoundedRect(
        bounds, radius,
        light.withAlpha(.18 * strength));
}

void paintImageSelector(
    Painter& painter,
    const RectF& bounds,
    const ToggleRenderState& state,
    const ColorProvider& colors)
{
    const auto& theme = colors.theme();
    const auto& renderers = controlRenderersFor(theme);

    if (renderers.paintImageSelector) {
        renderers.paintImageSelector(
            painter, bounds, state, colors);
        return;
    }

    if (bounds.width < 2 || bounds.height < 2)
        return;

    if (theme.palette) {
        // Exactly the same state hierarchy used by
        // native switches and radio buttons.
        paintSoftGlassMaterial(
            painter,
            bounds,
            theme.mediumRadius,
            state.enabled && (state.pressed || state.checked)
                ? SoftGlassMaterial::Pressed
                : toggleMaterial(state),
            theme);

        if (state.focused && state.enabled)
            paintSoftGlassFocus(
                painter, bounds,
                theme.mediumRadius, theme);

        return;
    }

    // Flat renderer family.
    const ButtonRenderState button{
        .enabled = state.enabled,
        .hovered = state.hovered,
        .pressed = state.pressed,
        .focused = state.focused
    };

    renderers.paintButton(
        painter, bounds, button, colors);

    if (state.checked)
        painter.strokeRoundedRect(
            bounds,
            theme.mediumRadius,
            state.enabled
                ? theme.highlight
                : theme.disabledText);
}

} // namespace nord::ui


namespace nord::ui {

RectF softGlassFlushKeyFace(
    const RectF& bounds,
    bool latched)
{
    const auto resting =
        bounds.adjusted(1.25, 1.25, -1.25, -1.25);

    return latched
        ? resting.adjusted(
            0., 0., 0., -flushKeyTravel(resting))
        : resting;
}

void paintSoftGlassFlushKey(
    Painter& painter,
    const RectF& bounds,
    double radius,
    bool enabled,
    bool hovered,
    bool latched,
    bool selected,
    const Theme& theme,
    bool navigationHousing)
{
    if (bounds.width < 12. || bounds.height < 16.)
        return;

    radius = std::clamp(
        radius, 0.,
        std::min(bounds.width, bounds.height) / 2.);

    // Always begin with the unprojected surface.
    const auto face =
        softGlassFlushKeyFace(bounds, false);

    const double faceRadius =
        std::max(1., radius - 1.5);

    if (!theme.palette || theme.reduceTransparency) {
        painter.fillRoundedRect(
            bounds, radius,
            theme.text.withAlpha(.25));

        painter.save();

        if (latched)
            applyFlushKeyPivot(painter, face);

        painter.fillRoundedRect(
            face, faceRadius,
            selected && enabled
                ? theme.highlight
                : theme.secondBackground);

        painter.restore();
        return;
    }

    const auto roles = softGlassColors(
        *theme.palette, theme.darkMode);

    const auto light =
        softGlassValueLight(1., theme);

    const auto housing =
        navigationHousing
            ? roles.navigation
            : theme.background;

    if (navigationHousing) {
        // A quiet seam in the surrounding material,
        // rather than an independently raised button.
        painter.fillRoundedRect(
            bounds,
            radius,
            roles.shadow.withAlpha(
                latched ? .16 : .09));

        painter.strokeRoundedRect(
            bounds,
            radius,
            roles.rim.withAlpha(
                enabled ? .20 : .08));

        // The exposed socket is surrounding material.
        // Avoid a dark strip that reads as a drop shadow.
        const auto socket =
            bounds.adjusted(.75, .75, -.75, -.75);

        painter.fillRoundedRect(
            socket,
            std::max(1., radius - .75),
            roles.navigation.withAlpha(
                latched ? .70 : .35));

        painter.save();

        if (latched)
            applyFlushKeyPivot(painter, face);

        // Integrate the key with the frosted housing.
        painter.fillRoundedRect(
            face,
            faceRadius,
            roles.navigation.withAlpha(
                latched ? .86 : .60));

        if (enabled) {
            // Slight material separation makes
            // unselected destinations discoverable.
            painter.fillRoundedRect(
                face,
                faceRadius,
                roles.rim.withAlpha(
                    latched ? .015 : .045));

            // Illumination identifies active context.
            // Expansion alone does not emit light.
            const double energy =
                selected ? .82 :
                latched ? .32 :
                hovered ? .12 : 0.;

            if (energy > 0.) {
                painter.fillRoundedRect(
                    face,
                    faceRadius,
                    light.withAlpha(energy));
            }
        }

        // Restrained directional shading on the
        // actual recessed plane.
        painter.fillRoundedRect(
            face,
            faceRadius,
            LinearGradient::vertical(
                face,
                roles.shadow.withAlpha(
                    latched ? .10 : .015),
                roles.shadow.withAlpha(
                    latched ? .03 : .015)));

        painter.restore();
        return;
    }

    // Stationary housing and mechanical socket.
    painter.fillRoundedRect(
        bounds, radius, housing);

    painter.strokeRoundedRect(
        bounds, radius, roles.rim.withAlpha(.45));

    const auto cavity =
        bounds.adjusted(.5, .5, -.5, -.5);

    // The exposed lower wall is in shadow.
    // It must never resemble a raised underside.
    painter.fillRoundedRect(
        cavity,
        std::max(1., radius - .5),
        LinearGradient::vertical(
            cavity,
            roles.shadow.withAlpha(latched ? .20 : .25),
            roles.shadow.withAlpha(latched ? .03 : .42)));

    painter.save();

    // The socket wall catches diffuse reflected light.
    if (latched) {
        painter.fillRoundedRect(
            cavity,
            std::max(1., radius - .5),
            LinearGradient::vertical(
                cavity,
                roles.rim.withAlpha(0.),
                roles.rim.withAlpha(
                    navigationHousing ? .06 : .10)));
    }

    // Transform the entire face as one rigid plane.
    if (latched)
        applyFlushKeyPivot(painter, face);

    painter.fillRoundedRect(
        face, faceRadius, housing);

    painter.fillRoundedRect(
        face, faceRadius,
        roles.pigment.withAlpha(
            enabled
                ? (navigationHousing ? .12 : .18)
                : .04));

    const double energy =
        !enabled ? 0. :
        selected
            ? (navigationHousing ? .24
                : theme.darkMode ? .20 : .40) :
        latched ? .10 :
        hovered ? .10 : 0.;

    if (energy > 0.) {
        painter.fillRoundedRect(
            face, faceRadius,
            light.withAlpha(energy));
    }

    // Light reaches the hinged edge.
    // The depressed end receives less light.
    painter.fillRoundedRect(
        face,
        faceRadius,
        LinearGradient::vertical(
            face,
            latched
                ? roles.shadow.withAlpha(.08)
                : roles.rim.withAlpha(.18),
            roles.shadow.withAlpha(
                latched ? .16 : .04)));

    painter.strokeRoundedRect(
        face,
        faceRadius,
        roles.rim.withAlpha(
            latched ? .06 : .25));

    painter.restore();
}

} // namespace nord::ui


namespace nord::ui {

bool usesBuiltinSoftGlassNavigation(
    const Theme& theme)
{
    const auto& active =
        controlRenderersFor(theme);

    return
        active.paintNavigation ==
            softGlassRenderers.paintNavigation &&
        active.navigationTextStyle ==
            softGlassRenderers.navigationTextStyle;
}

} // namespace nord::ui
