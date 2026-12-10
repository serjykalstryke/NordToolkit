#pragma once

#include "ui/theme.h"

class SkCanvas;
struct SkRect;

namespace nord::ui {

class Painter;

// Shared gel material for selected text.
// Bounds are device-pixel glyph selection bounds.
void paintSoftGlassSelection(
    SkCanvas& canvas,
    const SkRect& bounds,
    double scale,
    Color pigment,
    const Theme& theme,
    double radius = 5.);

enum class SoftGlassMaterial {
    Paper,
    Toolbar,
    Rail,
    Resin,
    Hovered,
    Inset,
    Pressed,
    Engaged,
    NavEngaged,
    Disabled
};

void paintSoftGlassMaterial(
    Painter& painter,
    RectF rect,
    double radius,
    SoftGlassMaterial material,
    const Theme& theme = Theme::current());

enum class SoftGlassProfile {
    Automatic,
    Compact
};

void paintSoftGlassMaterial(
    Painter& painter,
    RectF rect,
    double radius,
    SoftGlassMaterial material,
    const Theme& theme,
    SoftGlassProfile profile);

// Individually pigmented optical resin.
void paintSoftGlassMaterial(
    Painter& painter,
    RectF rect,
    double radius,
    SoftGlassMaterial material,
    const Theme& theme,
    SoftGlassProfile profile,
    std::optional<Color> pigment);

// Vertical displacement relative to the resting optical body.
double softGlassContentOffset(
    RectF rect, double radius,
    SoftGlassMaterial material,
    const Theme& theme);

// Continuous-value illumination.
Color softGlassValueLight(double value, const Theme& theme);

void paintSoftGlassValueTrack(
    Painter& painter,
    RectF rect,
    double fraction,
    double intensity,
    bool enabled,
    const Theme& theme,
    double start = 0.);

void paintSoftGlassValueHandle(
    Painter& painter,
    RectF rect,
    double radius,
    double illumination,
    bool enabled,
    const Theme& theme);

enum class DewdropSurface {
    Field,
    Popup,
    Backdrop
};

void paintSoftGlassDewdrop(
    Painter& painter,
    RectF rect,
    double radius,
    double illumination,
    const Theme& theme,
    DewdropSurface surface = DewdropSurface::Field);

void paintSoftGlassFocus(
    Painter& painter,
    RectF rect,
    double radius,
    const Theme& theme = Theme::current());

} // namespace nord::ui
