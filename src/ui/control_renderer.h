// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/geometry.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "ui/color_mixer.h"

class SkCanvas;
struct SkRect;

namespace nord::ui {

class Painter;

namespace window_controls {
struct State;
}
class Path;
struct GlassMaterial;
struct WindowStates;
enum class FrostedRole;
struct PaperStyle;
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

struct SliderRenderState
{
    double value;
    bool enabled;
    bool pressed;
    bool focused;
    int intervals;
};

struct ProgressRenderState
{
    double value;
    double phase;
    bool enabled;
    bool indeterminate;
};

struct RotaryRenderState
{
    double value;
    bool enabled;
    bool focused;
};

using SliderPaintFunction = void (*)(
    Painter&, const RectF&, const RectF&,
    const SliderRenderState&, const ColorProvider&);

using ProgressPaintFunction = void (*)(
    Painter&, const RectF&,
    const ProgressRenderState&, const ColorProvider&);

using RotaryPaintFunction = void (*)(
    Painter&, const RectF&,
    const RotaryRenderState&, const ColorProvider&);

using SliderHandleHeightFunction = double (*)(double);

enum class InputKind {
    TextField,
    SearchField,
    ComboBox
};

struct InputRenderState
{
    InputKind kind;
    bool enabled;
    bool focused;
    bool hovered = false;
    bool pressed = false;
    bool open = false;
    bool editable = false;
    std::optional<Color> fill;
};

struct InputTextStyle
{
    Color placeholder;
    bool expandedSelection;
    double selectionOpacity;
    double disabledOpacity;
};

using InputPaintFunction = void (*)(
    Painter&, const RectF&,
    const InputRenderState&, const ColorProvider&);

using InputTextStyleFunction = InputTextStyle (*)(
    const ColorProvider&);

using SelectionPaintFunction = void (*)(
    SkCanvas&, const SkRect&, double,
    Color, const ColorProvider&);

struct SegmentRenderItem
{
    RectF bounds;
    bool selected;
    bool hovered;
    bool pressed;
    bool focused;
};

struct SegmentedRenderState
{
    bool enabled;
    bool tabs;
    std::optional<Color> trackColor;
    bool options = false;
};

struct SegmentLabelState
{
    bool enabled;
    bool selected;
    bool pressed;
    bool pressShown;
};

struct SegmentLabelStyle
{
    std::optional<ColorRecipe> color;
    bool recessed;
};

using SegmentedPaintFunction = void (*)(
    Painter&, const RectF&,
    const SegmentedRenderState&,
    std::span<const SegmentRenderItem>,
    const ColorProvider&);

using SegmentLabelStyleFunction = SegmentLabelStyle (*)(
    const SegmentLabelState&,
    const ColorProvider&);

enum class PopupKind {
    Menu,
    DropDown
};

struct PopupRenderState
{
    PopupKind kind;
    bool backdropAvailable;
};

using PopupPaintFunction = void (*)(
    Painter&, const RectF&,
    const PopupRenderState&,
    const Path* outline,
    const ColorProvider&);

using PopupGlassFunction = GlassMaterial (*)(
    const ColorProvider&);

struct MenuItemRenderState
{
    bool dropDown;
    bool enabled;
    bool checked;
    bool current;
    bool submenuOpen;
};

struct MenuItemTextStyle
{
    std::optional<ColorRecipe> text;
    std::optional<ColorRecipe> shortcut;
    std::optional<ColorRecipe> arrow;
    bool recessed;
};

using MenuItemPaintFunction = void (*)(
    Painter&, const RectF&,
    const MenuItemRenderState&,
    const ColorProvider&);

using MenuSeparatorPaintFunction = void (*)(
    Painter&, const RectF&,
    const ColorProvider&);

using MenuItemTextStyleFunction = MenuItemTextStyle (*)(
    const MenuItemRenderState&,
    const ColorProvider&);

struct NavigationRenderState
{
    bool enabled;
    bool selected;
    bool hovered;
    bool pressed;
    bool focused;
    bool branchActive;
    bool compact;
};

struct NavigationTextStyle
{
    Color ink;
    int weight;
    bool recessed;
};

using NavigationPaintFunction = void (*)(
    Painter&, const RectF&,
    const NavigationRenderState&,
    const Theme&);

using NavigationTextStyleFunction = NavigationTextStyle (*)(
    const NavigationRenderState&,
    const Theme&);

struct ScrollBarRenderState
{
    bool vertical;
    bool enabled;
    bool dragging;
    bool hovered;
    bool moving;

    double opacity;
    double trackStart;
    double trackLength;
    double handleStart;
    double handleLength;
    double thickness;
};

using ScrollBarPaintFunction = void (*)(
    Painter&, const RectF&,
    const ScrollBarRenderState&,
    const ColorProvider&);

using ScrollIndicatorPaintFunction = void (*)(
    Painter&, const RectF&,
    const ColorProvider&);

struct DialogButtonRenderState
{
    bool enabled;
    bool primary;
    bool destructive;
    bool hovered;
    bool pressed;
    bool focused;
};

struct DialogButtonTextStyle
{
    std::optional<ColorRecipe> color;
    bool recessed;
};

using DialogButtonPaintFunction = void (*)(
    Painter&, const RectF&,
    const DialogButtonRenderState&,
    const ColorProvider&);

using DialogButtonTextStyleFunction = DialogButtonTextStyle (*)(
    const DialogButtonRenderState&,
    const ColorProvider&);

using DialogSurfacePaintFunction = void (*)(
    Painter&, const RectF&, bool,
    const ColorProvider&);

struct HeaderButtonRenderState
{
    std::string artwork;
    std::string glyph;

    double glyphSize;
    double size;
    double hoveredAlpha;
    double pressedAlpha;

    bool enabled;
    bool active;
    bool hovered;
    bool pressed;
    bool highlighted;

    std::optional<Color> glyphColor;
};

using WindowControlPaintFunction = void (*)(
    Painter&, const RectF&,
    const window_controls::State&,
    const ColorProvider&);

using HeaderButtonPaintFunction = void (*)(
    Painter&, const RectF&,
    const HeaderButtonRenderState&,
    const ColorProvider&);

struct RecessedLabelStyle
{
    Color lowerEdge;
    Color upperEdge;
};

using FrostedSurfacePaintFunction = void (*)(
    Painter&, RectF, double, FrostedRole,
    double, bool, const Theme&);

using PaperSurfacePaintFunction = void (*)(
    Painter&, RectF, const PaperStyle&,
    const Theme&);

using RecessedLabelStyleFunction =
    std::optional<RecessedLabelStyle> (*)(const Theme&);

struct SplitDividerRenderState
{
    bool enabled;
    bool hovered;
    bool dragging;
    bool focused;
};

using SplitDividerPaintFunction = void (*)(
    Painter&, const RectF&,
    const SplitDividerRenderState&,
    const Theme&);

struct ScrollViewStyle
{
    double edgeInset;
    double cornerGap;
    bool avoidCornerOverlap;
};

struct TextAreaRenderState
{
    bool enabled;
    bool focused;
    double bottomPadding;
};

struct TextAreaSelectionStyle
{
    bool insetToLineHeight;
    std::optional<double> defaultOpacity;
};

using TextAreaPaintFunction = void (*)(
    Painter&, const RectF&,
    const TextAreaRenderState&,
    const ColorProvider&);

using TextAreaSelectionStyleFunction =
    TextAreaSelectionStyle (*)(const ColorProvider&);

using TextAreaSelectionPaintFunction = void (*)(
    SkCanvas&, const SkRect&, double,
    Color, double, const ColorProvider&);

struct FloatingPanelBackdropStyle
{
    bool enabled;
    double padding;
    double blurSigma;
};

using FloatingPanelShadowPaintFunction = void (*)(
    Painter&, const RectF&, const Theme&);

using WindowPerimeterPaintFunction = void (*)(
    Painter&, RectF, double, bool,
    const WindowStates&, const Theme&);

// Extensible collection of theme-specific control renderers.
struct ContentTileRenderState
{
    bool enabled;
    bool hovered;
    bool pressed;
    bool focused;
    bool selected;
    std::optional<Color> pigment = std::nullopt;
};

using ContentTilePaintFunction = void (*)(
    Painter&,
    const RectF&,
    const ContentTileRenderState&,
    const ColorProvider&);

struct ControlRenderers
{
    ButtonPaintFunction paintButton = nullptr;
    bool recessedButtonLabel = false;
    TogglePaintFunction paintCheckBox = nullptr;
    TogglePaintFunction paintRadioButton = nullptr;
    SwitchPaintFunction paintSwitch = nullptr;
    CheckMarkStyleFunction checkMarkStyle = nullptr;
    SliderPaintFunction paintSlider = nullptr;
    ProgressPaintFunction paintProgressBar = nullptr;
    RotaryPaintFunction paintRotaryKnob = nullptr;
    SliderHandleHeightFunction sliderHandleHeight = nullptr;
    double progressBarHeight = 0.;
    InputPaintFunction paintInput = nullptr;
    InputTextStyleFunction inputTextStyle = nullptr;
    SelectionPaintFunction paintSelection = nullptr;
    SegmentedPaintFunction paintSegmented = nullptr;
    SegmentLabelStyleFunction segmentLabelStyle = nullptr;
    PopupPaintFunction paintPopup = nullptr;
    PopupGlassFunction popupGlassMaterial = nullptr;
    MenuItemPaintFunction paintMenuItem = nullptr;
    MenuSeparatorPaintFunction paintMenuSeparator = nullptr;
    MenuItemTextStyleFunction menuItemTextStyle = nullptr;
    NavigationPaintFunction paintNavigation = nullptr;
    NavigationTextStyleFunction navigationTextStyle = nullptr;
    ScrollBarPaintFunction paintScrollBar = nullptr;
    ScrollIndicatorPaintFunction paintScrollIndicator = nullptr;
    double scrollBarThickness = 0.;
    std::optional<bool> persistentScrollBar;
    DialogButtonPaintFunction paintDialogButton = nullptr;
    DialogButtonTextStyleFunction dialogButtonTextStyle = nullptr;
    DialogSurfacePaintFunction paintDialogSurface = nullptr;
    PopupGlassFunction dialogGlassMaterial = nullptr;
    std::optional<bool> dialogGlassEnabled;
    std::optional<bool> dynamicDialogButtons;
    WindowControlPaintFunction paintWindowControl = nullptr;
    HeaderButtonPaintFunction paintHeaderButton = nullptr;
    FrostedSurfacePaintFunction paintFrostedSurface = nullptr;
    PaperSurfacePaintFunction paintPaperSurface = nullptr;
    RecessedLabelStyleFunction recessedLabelStyle = nullptr;
    SplitDividerPaintFunction paintSplitDivider = nullptr;
    std::optional<ScrollViewStyle> scrollViewStyle;
    TextAreaPaintFunction paintTextArea = nullptr;
    TextAreaSelectionStyleFunction textAreaSelectionStyle = nullptr;
    TextAreaSelectionPaintFunction paintTextAreaSelection = nullptr;
    FloatingPanelShadowPaintFunction paintFloatingPanelShadow = nullptr;
    std::optional<FloatingPanelBackdropStyle> floatingPanelBackdropStyle;
    WindowPerimeterPaintFunction paintWindowPerimeter = nullptr;
    TogglePaintFunction paintImageSelector = nullptr;
    TogglePaintFunction paintImageSelectorGloss = nullptr;
    ContentTilePaintFunction paintContentTile = nullptr;
};

// Register an independent renderer collection for a theme.
// Intended for UI-thread initialization before creating views.
// Missing functions inherit the built-in renderer.
// Rejects empty or duplicate registrations.
bool registerControlRenderers(
    BuiltinThemeId id,
    ControlRenderers renderers);

// Register renderers for an independently named theme.
// The theme must already exist in the theme registry.
// Built-in keys and names are accepted as well.
bool registerControlRenderers(
    std::string_view id,
    ControlRenderers renderers);

// Restore the inherited renderer collection.
bool unregisterControlRenderers(std::string_view id);

// Restore the built-in renderer collection.
bool unregisterControlRenderers(BuiltinThemeId id);

// References must not be retained across registry changes.
RectF imageSelectorFaceRect(
    const RectF&,
    const ToggleRenderState&,
    const ColorProvider&);

void paintImageSelectorGloss(
    Painter&, const RectF&,
    const ToggleRenderState&, const ColorProvider&);

void paintImageSelector(
    Painter&, const RectF&,
    const ToggleRenderState&, const ColorProvider&);

const ControlRenderers& controlRenderersFor(
    const Theme& theme);

} // namespace nord::ui


namespace nord::ui {

RectF softGlassFlushKeyFace(
    const RectF& bounds,
    bool latched);

void paintSoftGlassFlushKey(
    Painter& painter,
    const RectF& bounds,
    double radius,
    bool enabled,
    bool hovered,
    bool latched,
    bool selected,
    const Theme& theme,
    bool navigationHousing = false);

} // namespace nord::ui


namespace nord::ui {

bool usesBuiltinSoftGlassNavigation(
    const Theme& theme);

} // namespace nord::ui
