// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/geometry.h"

namespace nord::ui {

class Painter;
class ColorProvider;
struct Theme;
enum class BuiltinThemeId;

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

// Register an independent renderer collection for a theme.
// Intended for UI-thread initialization before creating views.
// Rejects incomplete or duplicate registrations.
bool registerControlRenderers(
    BuiltinThemeId id,
    ControlRenderers renderers);

// Restore the built-in renderer collection.
bool unregisterControlRenderers(BuiltinThemeId id);

// References must not be retained across registry changes.
const ControlRenderers& controlRenderersFor(
    const Theme& theme);

} // namespace nord::ui
