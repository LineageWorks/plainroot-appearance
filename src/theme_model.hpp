#pragma once

#include <lattice/ui/ui.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace lattice::appearance {

enum class PaletteSource : int32_t { nord = 1, solarized = 2 };
enum class StyleProfile : int32_t {
  default_style = 1,
  retro = 2,
  modern = 3,
  compact = 4,
};
enum class ColorVariant : int32_t { light = 1, dark = 2 };

struct ThemeSelection {
  PaletteSource source = PaletteSource::nord;
  StyleProfile profile = StyleProfile::default_style;
  ColorVariant variant = ColorVariant::dark;
};

std::string_view source_id(PaletteSource source) noexcept;
std::string_view source_name(PaletteSource source) noexcept;
std::string_view profile_id(StyleProfile profile) noexcept;
std::string_view profile_name(StyleProfile profile) noexcept;
std::string generated_theme_id(const ThemeSelection& selection);
std::string generated_theme_label(const ThemeSelection& selection);
lattice_ui_theme_v1 make_ui_theme(const ThemeSelection& selection);

}  // namespace lattice::appearance
