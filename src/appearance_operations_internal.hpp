#pragma once

#include "theme_model.hpp"

#include <plainroot/appearance/operations.h>

#include <string>

namespace plainroot::appearance {

plainroot_appearance_result_v1 apply_prepared_appearance(
    const ThemeSelection& selection, const std::string& output_name,
    const std::string& wallpaper_path,
    plainroot_appearance_apply_report_v1* report, std::string* message);

}  // namespace plainroot::appearance
