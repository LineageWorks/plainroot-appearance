#pragma once

#include "theme_model.hpp"

#include <filesystem>
#include <string>

namespace plainroot::appearance {

bool export_wezterm_theme(const ThemeSelection& selection,
                          const std::filesystem::path& generated_path,
                          std::string* error);

}  // namespace plainroot::appearance
