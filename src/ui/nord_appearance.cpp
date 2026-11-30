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

    const bool dark =
        settings.stringValue("Mode", "Light") == "Dark";

    auto theme = makeBuiltinTheme(id, dark);

    theme.fontFamily =
        settings.stringValue("FontFamily", theme.fontFamily);

    const double pointSize =
        settings.doubleValue("FontPointSize", theme.fontPointSize);

    if (std::isfinite(pointSize) &&
        pointSize >= 7. && pointSize <= 40.)
        theme.fontPointSize = pointSize;

    theme.reduceTransparency =
        settings.boolValue("ReduceTransparency", false);

    theme.reduceMotion =
        settings.boolValue("ReduceMotion", false);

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

bool saveNordAppearanceMode(
    bool dark,
    const std::string& path)
{
    if (!ensureAppearanceDirectory(path))
        return false;

    base::Settings settings(path);
    settings.setValue("Mode", dark ? "Dark" : "Light");

    return settings.sync();
}

} // namespace nord::ui
