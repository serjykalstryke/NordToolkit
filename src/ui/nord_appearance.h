#pragma once

#include <string>
#include "ui/theme.h"

namespace nord::ui {

std::string nordAppearancePath();

Theme loadNordAppearance();
Theme loadNordAppearance(const std::string& path);

} // namespace nord::ui
