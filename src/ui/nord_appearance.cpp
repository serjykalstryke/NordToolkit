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

    const auto name = settings.stringValue("Palette", "Boreal");

    auto palette = SoftGlassPalette::Boreal;

    if (name == "Arctic")
        palette = SoftGlassPalette::Arctic;
    else if (name == "Tundra")
        palette = SoftGlassPalette::Tundra;

    const bool dark =
        settings.stringValue("Mode", "Light") == "Dark";

    auto theme = softGlassTheme(
        Theme::light(), palette, dark);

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

} // namespace nord::ui
