#pragma once

#include "theme_model.hpp"

#include <string>
#include <string_view>

namespace plainroot::appearance {

std::string theme_filename_stem(const ThemeSelection& selection);

std::string prepare_starship_config(const ThemeSelection& selection,
                                    std::string* error);
bool export_terminal_themes(const ThemeSelection& selection,
                            std::string_view starship, std::string* error);

}  // namespace plainroot::appearance
