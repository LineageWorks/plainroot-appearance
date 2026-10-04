#pragma once

#include "theme_model.hpp"

#include <string>

namespace lattice::appearance {

bool export_wezterm_theme(const ThemeSelection& selection, std::string* error);

}  // namespace lattice::appearance
