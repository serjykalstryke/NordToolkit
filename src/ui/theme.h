// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>
#include <array>
#include <string_view>
#include <string>
#include <optional>

#include "base/signal.h"
#include "ui/geometry.h"

namespace nord::ui {

// The desktop's colours and metrics. Lengths are logical pixels; font sizes are
// kept in points, as the appearance settings store them.
enum class SoftGlassPalette {
    Boreal,
    Arctic,
    Tundra
};

enum class BuiltinThemeId {
    Cutefish,
    Boreal,
    Arctic,
    Tundra
};

struct BuiltinThemeDefinition
{
    BuiltinThemeId id;
    std::string_view name;
    std::string_view key;
    std::optional<SoftGlassPalette> palette;
};

enum class FontHinting {
    None,
    Slight,
    Medium,
    Full
};

struct Theme
{
    bool darkMode = false;
    std::optional<SoftGlassPalette> palette;
    bool reduceTransparency = false;
    bool reduceMotion = false;


    Color background;
    Color secondBackground;
    Color alternateBackground;
    Color text;
    Color disabledText;
    Color highlight;
    Color highlightedText;

    double smallRadius = 8;
    double mediumRadius = 10;
    double bigRadius = 12;
    double hugeRadius = 14;
    double windowRadius = 14;

    double smallSpacing = 6;
    double mediumSpacing = 9;
    double largeSpacing = 12;

    // Nord Software's primary interface typeface.
    // An explicit override may select another family.
    // Empty: fontconfig's system default.
    std::string fontFamily = "Lora";
    // The appearance's fixed-pitch family; empty for the platform's default.
    std::string fixedFontFamily;
    double fontPointSize = 9;
    std::string iconTheme = "Cutefish";
    // The compositor's window corners on large panels.
    bool continuousCorners = true;

    // Independent registered theme identity.
    // Empty for legacy and built-in theme construction.
    std::string themeId;

    std::optional<bool> fontAntialias;
    std::optional<FontHinting> fontHinting;

    // Points to logical pixels at the 96 dpi logical resolution.
    double fontSize() const { return fontPointSize * 4 / 3; }
    double smallFontSize() const { return (fontPointSize - 2) * 4 / 3; }

    static Theme light();
    static Theme dark();

    // Underlying theme before application overrides.
    static const Theme& baseTheme();

    // Effective application theme.
    static const Theme& current();

    static void setApplicationPaletteOverride(
        std::optional<SoftGlassPalette> palette);

    static std::optional<SoftGlassPalette>
        applicationPaletteOverride();
    // Every window lays out and paints again.
    static void setCurrent(const Theme& theme);
    // Counts the changes, for caches of what the theme decides.
    static uint64_t generation();
    // After setCurrent has reached the windows: for what takes the theme
    // outside them.
    static base::Signal<>& changed();

private:
    static void refreshEffectiveTheme();
};

// Built-in theme registration and selection.
const std::array<BuiltinThemeDefinition, 4>& builtinThemes();

std::optional<BuiltinThemeId>
findBuiltinTheme(std::string_view name);

BuiltinThemeId builtinThemeId(const Theme& theme);

Theme makeBuiltinTheme(BuiltinThemeId id, bool dark);

Theme applyBuiltinTheme(
    Theme base, BuiltinThemeId id, bool dark);

// A named theme can define its own appearance without
// introducing another toolkit-specific palette enum.
//
// rendererBase identifies the existing renderer family
// inherited by this theme until independently overridden.
struct NamedThemeDefinition
{
    std::string id;
    std::string name;

    BuiltinThemeId rendererBase =
        BuiltinThemeId::Cutefish;

    Theme light;
    Theme dark;
};

// Registration is intended for UI-thread initialization.
// Definitions remain registered for the process lifetime.
bool registerNamedTheme(NamedThemeDefinition definition);

const NamedThemeDefinition* findNamedTheme(
    std::string_view id);

// Stable identity for built-in and independently named themes.
std::string themeIdentity(const Theme& theme);

// Resolve any registered theme or built-in theme.
std::optional<Theme> makeTheme(
    std::string_view id, bool dark);

namespace accent {
inline constexpr Color blue = Color::rgb(0x3385FF);
inline constexpr Color red = Color::rgb(0xFF5C6D);
inline constexpr Color green = Color::rgb(0x35BF56);
inline constexpr Color purple = Color::rgb(0x8266FF);
inline constexpr Color pink = Color::rgb(0xCA64AC);
inline constexpr Color orange = Color::rgb(0xFEA042);
inline constexpr Color grey = Color::rgb(0x4F596B);
} // namespace accent

} // namespace nord::ui
