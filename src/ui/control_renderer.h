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

// Shared binary-state control interaction.
struct ToggleRenderState
{
    bool enabled;
    bool hovered;
    bool pressed;
    bool focused;
    bool checked;
};

using TogglePaintFunction = void (*)(
    Painter&,
    const RectF&,
    const ToggleRenderState&,
    const ColorProvider&);

using SwitchPaintFunction = void (*)(
    Painter&,
    const RectF&,
    const ToggleRenderState&,
    double handlePosition,
    double colorPosition,
    const ColorProvider&);

struct CheckMarkStyle
{
    Color color;
    double opacity;
};

using CheckMarkStyleFunction = CheckMarkStyle (*)(
    bool enabled,
    const ColorProvider&);

// Extensible collection of theme-specific control renderers.
struct ControlRenderers
{
    ButtonPaintFunction paintButton;
    bool recessedButtonLabel = false;
    TogglePaintFunction paintCheckBox = nullptr;
    TogglePaintFunction paintRadioButton = nullptr;
    SwitchPaintFunction paintSwitch = nullptr;
    CheckMarkStyleFunction checkMarkStyle = nullptr;
};

// Register an independent renderer collection for a theme.
// Intended for UI-thread initialization before creating views.
// Missing functions inherit the built-in renderer.
// Rejects empty or duplicate registrations.
bool registerControlRenderers(
    BuiltinThemeId id,
    ControlRenderers renderers);

// Restore the built-in renderer collection.
bool unregisterControlRenderers(BuiltinThemeId id);

// References must not be retained across registry changes.
const ControlRenderers& controlRenderersFor(
    const Theme& theme);

} // namespace nord::ui
