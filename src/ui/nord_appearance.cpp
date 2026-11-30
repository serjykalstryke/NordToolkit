#include "ui/nord_appearance.h"
#include "ui/softglass_palette.h"

#include "base/paths.h"
#include "base/settings.h"

#include <cstdlib>
#include <cmath>
#include <filesystem>

namespace nord::ui {

std::string nordAppearancePath()
{
    const char* xdg = std::getenv("XDG_CONFIG_HOME");

    const auto config =
        xdg && std::filesystem::path(xdg).is_absolute()
        ? std::filesystem::path(xdg)
        : std::filesystem::path(base::paths::configHome());

    return (config / "nordos" / "appearance.conf").string();
}

Theme loadNordAppearance()
{
    return loadNordAppearance(nordAppearancePath());
}

Theme loadNordAppearance(const std::string& path)
{
    const base::Settings settings(path);

    const auto name =
        settings.stringValue("Palette", "Boreal");

    const auto id = findBuiltinTheme(name).value_or(
        BuiltinThemeId::Boreal);

    const auto mode =
        settings.stringValue("Mode", "Light");

    const bool dark =
        mode == "Dark" ||
        (mode == "Auto" &&
         settings.stringValue("EffectiveMode", "Light") == "Dark");

    auto theme = makeBuiltinTheme(id, dark);

    theme.fontFamily =
        settings.stringValue("FontFamily", theme.fontFamily);

    theme.fixedFontFamily =
        settings.stringValue(
            "FixedFontFamily", theme.fixedFontFamily);

    const double pointSize =
        settings.doubleValue("FontPointSize", theme.fontPointSize);

    if (std::isfinite(pointSize) &&
        pointSize >= 7. && pointSize <= 40.)
        theme.fontPointSize = pointSize;

    theme.reduceTransparency =
        settings.boolValue("ReduceTransparency", false);

    theme.reduceMotion =
        settings.boolValue("ReduceMotion", false);

    if (settings.contains("FontAntialias"))
        theme.fontAntialias =
            settings.boolValue("FontAntialias", true);

    const auto hint = settings.stringValue("FontHinting");

    if (hint == "None")
        theme.fontHinting = FontHinting::None;
    else if (hint == "Slight")
        theme.fontHinting = FontHinting::Slight;
    else if (hint == "Medium")
        theme.fontHinting = FontHinting::Medium;
    else if (hint == "Full")
        theme.fontHinting = FontHinting::Full;

    return theme;
}


namespace {

bool ensureAppearanceDirectory(const std::string& path)
{
    const auto parent =
        std::filesystem::path(path).parent_path();

    if (parent.empty())
        return true;

    std::error_code error;
    std::filesystem::create_directories(parent, error);

    return !error;
}

} // namespace

bool saveNordAppearanceTheme(
    BuiltinThemeId id,
    const std::string& path)
{
    for (const auto& definition : builtinThemes()) {
        if (definition.id != id)
            continue;

        if (!ensureAppearanceDirectory(path))
            return false;

        base::Settings settings(path);
        settings.setValue("Palette", definition.name);

        return settings.sync();
    }

    return false;
}

NordAppearanceMode loadNordAppearanceMode(
    const std::string& path)
{
    const base::Settings settings(path);
    const auto mode = settings.stringValue("Mode", "Light");

    if (mode == "Auto")
        return NordAppearanceMode::Auto;

    if (mode == "Dark")
        return NordAppearanceMode::Dark;

    return NordAppearanceMode::Light;
}

bool saveNordAppearanceMode(
    NordAppearanceMode mode,
    const std::string& path)
{
    if (!ensureAppearanceDirectory(path))
        return false;

    base::Settings settings(path);

    switch (mode) {
    case NordAppearanceMode::Light:
        settings.setValue("Mode", "Light");
        settings.remove("EffectiveMode");
        break;

    case NordAppearanceMode::Dark:
        settings.setValue("Mode", "Dark");
        settings.remove("EffectiveMode");
        break;

    case NordAppearanceMode::Auto:
        // Retain the current appearance until Foundation
        // publishes the schedule's effective mode.
        if (settings.stringValue("Mode") != "Auto")
            settings.setValue(
                "EffectiveMode",
                settings.stringValue("Mode") == "Dark"
                    ? "Dark" : "Light");

        settings.setValue("Mode", "Auto");
        break;

    default:
        return false;
    }

    return settings.sync();
}

bool saveNordAppearanceMode(
    bool dark,
    const std::string& path)
{
    return saveNordAppearanceMode(
        dark ? NordAppearanceMode::Dark
             : NordAppearanceMode::Light,
        path);
}


namespace {

bool saveFontPreference(
    const std::string& key,
    const std::string& family,
    const std::string& path)
{
    if (!ensureAppearanceDirectory(path))
        return false;

    base::Settings settings(path);

    if (family.empty())
        settings.remove(key);
    else
        settings.setValue(key, family);

    return settings.sync();
}

} // namespace

bool saveNordAppearanceFontFamily(
    const std::string& family,
    const std::string& path)
{
    return saveFontPreference("FontFamily", family, path);
}

bool saveNordAppearanceFixedFontFamily(
    const std::string& family,
    const std::string& path)
{
    return saveFontPreference(
        "FixedFontFamily", family, path);
}

bool saveNordAppearanceFontPointSize(
    double size,
    const std::string& path)
{
    if (!std::isfinite(size) || size < 7. || size > 40.)
        return false;

    if (!ensureAppearanceDirectory(path))
        return false;

    base::Settings settings(path);
    settings.setValue("FontPointSize", size);

    return settings.sync();
}


bool saveNordAppearanceAntialias(
    std::optional<bool> enabled,
    const std::string& path)
{
    if (!ensureAppearanceDirectory(path))
        return false;

    base::Settings settings(path);

    if (enabled.has_value())
        settings.setValue("FontAntialias", *enabled);
    else
        settings.remove("FontAntialias");

    return settings.sync();
}

bool saveNordAppearanceHinting(
    std::optional<FontHinting> hinting,
    const std::string& path)
{
    if (!ensureAppearanceDirectory(path))
        return false;

    base::Settings settings(path);

    if (!hinting) {
        settings.remove("FontHinting");
    } else {
        switch (*hinting) {
        case FontHinting::None:
            settings.setValue("FontHinting", "None");
            break;
        case FontHinting::Slight:
            settings.setValue("FontHinting", "Slight");
            break;
        case FontHinting::Medium:
            settings.setValue("FontHinting", "Medium");
            break;
        case FontHinting::Full:
            settings.setValue("FontHinting", "Full");
            break;
        default:
            return false;
        }
    }

    return settings.sync();
}

} // namespace nord::ui
