#pragma once

#include "theme_model.hpp"

#include <filesystem>

namespace plainroot::appearance {

bool export_cursor_theme(const ThemeSelection& selection,
                         const std::filesystem::path& data_directory,
                         std::string* error);

}  // namespace plainroot::appearance
