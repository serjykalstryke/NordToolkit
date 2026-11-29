// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/geometry.h"

namespace nord::ui {

class Painter;
class ColorProvider;
struct Theme;

// Interaction state independent of visual styling.
struct ButtonRenderState
{
    bool enabled;
    bool hovered;
    bool pressed;
    bool focused;
};

using ButtonPaintFunction = void (*)(
    Painter&,
    const RectF&,
    const ButtonRenderState&,
    const ColorProvider&);

// Extensible collection of theme-specific control renderers.
struct ControlRenderers
{
    ButtonPaintFunction paintButton;
    bool recessedButtonLabel;
};

const ControlRenderers& controlRenderersFor(
    const Theme& theme);

} // namespace nord::ui
