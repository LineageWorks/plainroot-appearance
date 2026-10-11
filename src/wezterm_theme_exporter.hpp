#pragma once

#include "theme_model.hpp"

#include <string>

namespace plainroot::appearance {

bool export_wezterm_theme(const ThemeSelection& selection, std::string* error);

}  // namespace plainroot::appearance
