#include "appearance_apply.hpp"
#include "operations_selection.hpp"

#include <plainroot/appearance/operations.h>

#include <array>
#include <string>

namespace plainroot::appearance {

bool apply_appearance(const ThemeSelection& selection,
                      const DisplayTarget& target,
                      std::string_view wallpaper_path,
                      std::string* message) {
  OperationsSelection request(selection);
  const bool uses_wallpaper = selection.source == PaletteSource::wallpaper;
  const std::string path(wallpaper_path);
  std::array<char, 512> error{};
  plainroot_appearance_plan* plan = nullptr;
  auto result = plainroot_appearance_prepare_v1(
      &request.value,
      uses_wallpaper ? target.stable_name.c_str() : nullptr,
      uses_wallpaper ? path.c_str() : nullptr, &plan, error.data(),
      error.size());
  if (result == PLAINROOT_APPEARANCE_RESULT_OK)
    result = plainroot_appearance_apply_v1(plan, error.data(), error.size());
  plainroot_appearance_plan_destroy_v1(plan);

  if (message != nullptr) {
    if (result != PLAINROOT_APPEARANCE_RESULT_OK) {
      *message = error[0] == '\0' ? "appearance operation failed"
                                   : std::string(error.data());
    } else {
      *message = "Applied " + generated_theme_label(selection);
      if (uses_wallpaper)
        *message += "; wallpaper will update on " + target.label;
    }
  }
  return result == PLAINROOT_APPEARANCE_RESULT_OK;
}

}  // namespace plainroot::appearance
