#pragma once

#include <lattice/ui/ui.h>

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <string>
#include <string_view>

namespace lattice::appearance {

enum class PaletteSource : int32_t { nord = 1, solarized = 2, wallpaper = 3 };
enum class StyleProfile : int32_t {
  default_style = 1,
  retro = 2,
  modern = 3,
  compact = 4,
};
enum class ColorVariant : int32_t { light = 1, dark = 2 };
inline constexpr std::size_t wallpaper_palette_limit = 5;

struct PaletteColor {
  std::array<float, 3> rgb{};
  float weight = 0.0F;
};

struct ThemeSelection {
  PaletteSource source = PaletteSource::nord;
  StyleProfile profile = StyleProfile::default_style;
  ColorVariant variant = ColorVariant::dark;
  std::string wallpaper_content_id;
  std::string wallpaper_label;
  std::array<PaletteColor, wallpaper_palette_limit> wallpaper_palette{};
  std::size_t wallpaper_palette_size = 0;
};

struct WallpaperPalette {
  std::string content_id;
  std::array<PaletteColor, wallpaper_palette_limit> colors{};
  std::size_t count = 0;
};

std::string_view source_id(PaletteSource source) noexcept;
std::string_view source_name(PaletteSource source) noexcept;
std::string_view profile_id(StyleProfile profile) noexcept;
std::string_view profile_name(StyleProfile profile) noexcept;
std::string generated_theme_id(const ThemeSelection& selection);
std::string generated_theme_label(const ThemeSelection& selection);
lattice_ui_theme_v1 make_ui_theme(const ThemeSelection& selection);
std::array<std::array<float, 3>, wallpaper_palette_limit>
make_accent_palette(const ThemeSelection& selection);
WallpaperPalette extract_wallpaper_palette(uint32_t width, uint32_t height,
                                            std::size_t row_stride,
                                            std::span<const uint8_t> rgba);

}  // namespace lattice::appearance
