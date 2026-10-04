#pragma once

#include "theme_model.hpp"

#include <string>

namespace lattice::appearance {

bool export_terminal_themes(const ThemeSelection& selection,
                            std::string* error);

}  // namespace lattice::appearance
