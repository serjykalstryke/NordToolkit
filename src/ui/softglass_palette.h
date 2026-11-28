#pragma once

#include "ui/theme.h"

namespace nord::ui {

struct SoftGlassColors {
    Color paper, matte, rail, border, ink, secondary, accent, selectedText;
    Color surface, well, navigation, navText, navMuted, navSelection;
    Color emission, pigment, atmosphere, engraved, focus, rim, shadow, success;
};

SoftGlassColors softGlassColors(
    SoftGlassPalette palette, bool dark);

Theme softGlassTheme(
    Theme base, SoftGlassPalette palette, bool dark);

} // namespace nord::ui
