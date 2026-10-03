#pragma once

#include "appearance_ui.hpp"

#include <string>
#include <string_view>

namespace lattice::appearance {

bool apply_appearance(const ThemeSelection& selection,
                      const DisplayTarget& target,
                      std::string_view wallpaper_path,
                      std::string* message);

}  // namespace lattice::appearance
