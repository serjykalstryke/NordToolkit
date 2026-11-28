#pragma once

#include "ui/theme.h"

namespace nord::ui {

class Painter;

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

void paintSoftGlassFocus(
    Painter& painter,
    RectF rect,
    double radius,
    const Theme& theme = Theme::current());

} // namespace nord::ui
