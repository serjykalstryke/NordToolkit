// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/theme.h"

#include <map>
#include <utility>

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
    base.themeId.clear();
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

namespace {

using NamedThemeRegistry =
    std::map<
        std::string,
        NamedThemeDefinition,
        std::less<>
    >;

NamedThemeRegistry& namedThemeRegistry()
{
    static NamedThemeRegistry registry;
    return registry;
}

bool validThemeId(std::string_view id)
{
    if (id.empty() || id.size() > 128)
        return false;

    const auto alphanumeric = [](char ch) {
        return (ch >= 'a' && ch <= 'z') ||
               (ch >= '0' && ch <= '9');
    };

    if (!alphanumeric(id.front()) ||
        !alphanumeric(id.back()))
        return false;

    for (char ch : id) {
        if (!alphanumeric(ch) &&
            ch != '.' &&
            ch != '-' &&
            ch != '_')
            return false;
    }

    return true;
}

} // namespace

bool registerNamedTheme(NamedThemeDefinition definition)
{
    if (!validThemeId(definition.id) ||
        definition.name.empty() ||
        findBuiltinTheme(definition.id) ||
        findNamedTheme(definition.id))
        return false;

    const BuiltinThemeDefinition* base = nullptr;

    for (const auto& builtin : builtinThemes()) {
        if (builtin.id == definition.rendererBase) {
            base = &builtin;
            break;
        }
    }

    if (!base)
        return false;

    // Inherited renderers must receive the material
    // data they expect. Independently designed themes
    // may use the palette-free renderer foundation.
    if (definition.light.palette != base->palette ||
        definition.dark.palette != base->palette)
        return false;

    definition.light.darkMode = false;
    definition.dark.darkMode = true;

    definition.light.themeId = definition.id;
    definition.dark.themeId = definition.id;

    const auto id = definition.id;

    return namedThemeRegistry().emplace(
        id, std::move(definition)).second;
}

const NamedThemeDefinition* findNamedTheme(
    std::string_view id)
{
    const auto& registry = namedThemeRegistry();

    const auto found = registry.find(id);

    return found == registry.end()
        ? nullptr
        : &found->second;
}

std::string themeIdentity(const Theme& theme)
{
    if (!theme.themeId.empty()) {
        if (const auto* named =
                findNamedTheme(theme.themeId))
            return named->id;
    }

    const auto id = builtinThemeId(theme);

    return std::string(
        builtinThemes()
            .at(static_cast<size_t>(id))
            .key);
}

std::optional<Theme> makeTheme(
    std::string_view id, bool dark)
{
    if (const auto* named = findNamedTheme(id))
        return dark ? named->dark : named->light;

    if (const auto builtin = findBuiltinTheme(id))
        return makeBuiltinTheme(*builtin, dark);

    return std::nullopt;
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

    const bool fontChanged =
        theme.fontFamily != s_current.fontFamily ||
        theme.fixedFontFamily != s_current.fixedFontFamily ||
        theme.fontAntialias != s_current.fontAntialias ||
        theme.fontHinting != s_current.fontHinting;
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
