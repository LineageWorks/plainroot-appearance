#pragma once

#include "theme_model.hpp"

#include <string>

namespace plainroot::appearance {

bool export_gtk_theme(const ThemeSelection& selection,
                      std::string* theme_name, std::string* error);

}  // namespace plainroot::appearance
