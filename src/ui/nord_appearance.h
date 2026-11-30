#pragma once

#include <string>
#include "ui/theme.h"

namespace nord::ui {

std::string nordAppearancePath();

Theme loadNordAppearance();
Theme loadNordAppearance(const std::string& path);

// Persist a preference without overwriting unrelated settings.
// Running native applications follow the configuration file.
bool saveNordAppearanceTheme(
    BuiltinThemeId id,
    const std::string& path = nordAppearancePath());

bool saveNordAppearanceMode(
    bool dark,
    const std::string& path = nordAppearancePath());

} // namespace nord::ui
