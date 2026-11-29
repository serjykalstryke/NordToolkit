// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/theme.h"

#include "ui/application.h"
#include "ui/softglass_palette.h"
#include "ui/text_context.h"

namespace nord::ui {

static Theme s_base = Theme::light();
static Theme s_current = s_base;

static std::optional<SoftGlassPalette>
    s_applicationPalette;
static uint64_t s_generation = 0;

Theme Theme::light()
{
    Theme theme;
    theme.darkMode = false;
    theme.background = Color::rgb(0xF5F6FA);
    theme.secondBackground = Color::rgb(0xFFFFFF);
    theme.alternateBackground = Color::rgb(0xF2F4F5);
    theme.text = Color::rgb(0x323238);
    theme.disabledText = Color::rgb(0x64646E);
    theme.highlight = accent::blue;
    theme.highlightedText = Color::rgb(0xFFFFFF);
    return theme;
}

Theme Theme::dark()
{
    Theme theme;
    theme.darkMode = true;
    theme.background = Color::rgb(0x1C1C1D);
    theme.secondBackground = Color::rgb(0x2C2C2D);
    theme.alternateBackground = Color::rgb(0x3C3C3D);
    theme.text = Color::rgb(0xFFFFFF);
    theme.disabledText = Color::rgb(0x888888);
    theme.highlight = accent::blue;
    theme.highlightedText = Color::rgb(0xFFFFFF);
    return theme;
}

const std::array<BuiltinThemeDefinition, 4>& builtinThemes()
{
    static const std::array<BuiltinThemeDefinition, 4> themes{{
        {BuiltinThemeId::Cutefish, "Cutefish", "cutefish",
            std::nullopt},
        {BuiltinThemeId::Boreal, "Boreal", "boreal",
            SoftGlassPalette::Boreal},
        {BuiltinThemeId::Arctic, "Arctic", "arctic",
            SoftGlassPalette::Arctic},
        {BuiltinThemeId::Tundra, "Tundra", "tundra",
            SoftGlassPalette::Tundra}
    }};

    return themes;
}

std::optional<BuiltinThemeId>
findBuiltinTheme(std::string_view name)
{
    for (const auto& definition : builtinThemes()) {
        if (name == definition.name ||
            name == definition.key)
            return definition.id;
    }

    return std::nullopt;
}

BuiltinThemeId builtinThemeId(const Theme& theme)
{
    for (const auto& definition : builtinThemes()) {
        if (definition.palette == theme.palette)
            return definition.id;
    }

    return BuiltinThemeId::Boreal;
}

Theme applyBuiltinTheme(
    Theme base, BuiltinThemeId id, bool dark)
{
    const auto& definition =
        builtinThemes().at(static_cast<size_t>(id));

    const auto colors =
        dark ? Theme::dark() : Theme::light();

    if (definition.palette) {
        if (!base.palette && base.fontFamily.empty())
            base.fontFamily = colors.fontFamily;

        return softGlassTheme(
            base, *definition.palette, dark);
    }

    if (base.palette &&
        base.fontFamily == colors.fontFamily)
        base.fontFamily.clear();

    base.palette.reset();
    base.darkMode = dark;

    base.background = colors.background;
    base.secondBackground = colors.secondBackground;
    base.alternateBackground = colors.alternateBackground;
    base.text = colors.text;
    base.disabledText = colors.disabledText;
    base.highlight = colors.highlight;
    base.highlightedText = colors.highlightedText;

    return base;
}

Theme makeBuiltinTheme(BuiltinThemeId id, bool dark)
{
    auto base = dark ? Theme::dark() : Theme::light();

    if (id == BuiltinThemeId::Cutefish)
        base.fontFamily.clear();

    return applyBuiltinTheme(base, id, dark);
}

const Theme& Theme::current()
{
    return s_current;
}

const Theme& Theme::baseTheme()
{
    return s_base;
}

void Theme::setApplicationPaletteOverride(
    std::optional<SoftGlassPalette> palette)
{
    if (s_applicationPalette == palette)
        return;

    s_applicationPalette = palette;
    refreshEffectiveTheme();
}

std::optional<SoftGlassPalette>
Theme::applicationPaletteOverride()
{
    return s_applicationPalette;
}

void Theme::setCurrent(const Theme& theme)
{
    s_base = theme;
    refreshEffectiveTheme();
}

void Theme::refreshEffectiveTheme()
{
    const auto theme = s_applicationPalette
        ? softGlassTheme(
            s_base,
            *s_applicationPalette,
            s_base.darkMode)
        : s_base;

    const bool fontChanged = theme.fontFamily != s_current.fontFamily;
    s_current = theme;
    if (Application* application = Application::instance(); application && fontChanged)
        application->fontsChanged();
    ++s_generation;
    if (Application* application = Application::instance())
        application->themeChanged();
    changed().emit();
}

uint64_t Theme::generation()
{
    return s_generation;
}

base::Signal<>& Theme::changed()
{
    static base::Signal<> signal;
    return signal;
}

} // namespace nord::ui
