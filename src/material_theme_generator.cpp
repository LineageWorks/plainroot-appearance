#include "theme_model.hpp"

#include <cpp/cam/hct.h>
#include <cpp/scheme/scheme_tonal_spot.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace lattice::appearance {
namespace {

using material_color_utilities::Argb;
using material_color_utilities::SchemeTonalSpot;

constexpr std::string_view scheme_variant = "tonal_spot";
constexpr double scheme_contrast_level = 0.0;

Argb seed_color(const ThemeSelection& selection) {
  if (selection.source == PaletteSource::wallpaper &&
      selection.wallpaper_palette_size > 0) {
    const auto& rgb = selection.wallpaper_palette[0].rgb;
    const auto channel = [](float value) {
      const float normalized = std::clamp(value, 0.0F, 1.0F);
      return static_cast<std::uint32_t>(std::lround(normalized * 255.0F));
    };
    return 0xff000000U | (channel(rgb[0]) << 16) | (channel(rgb[1]) << 8) |
           channel(rgb[2]);
  }

  switch (selection.source) {
    case PaletteSource::nord: return 0xff88c0d0U;
    case PaletteSource::solarized: return 0xff268bd2U;
    case PaletteSource::wallpaper: return 0xff6750a4U;
  }
  return 0xff6750a4U;
}

SchemeTonalSpot make_scheme(const ThemeSelection& selection) {
  const auto seed = material_color_utilities::Hct(seed_color(selection));
  return SchemeTonalSpot(seed, selection.variant == ColorVariant::dark,
                         scheme_contrast_level);
}

std::array<float, 4> rgba(Argb argb) {
  constexpr float byte_scale = 1.0F / 255.0F;
  return {
      static_cast<float>((argb >> 16) & 0xffU) * byte_scale,
      static_cast<float>((argb >> 8) & 0xffU) * byte_scale,
      static_cast<float>(argb & 0xffU) * byte_scale,
      static_cast<float>((argb >> 24) & 0xffU) * byte_scale,
  };
}

std::array<float, 3> rgb(Argb argb) {
  const auto color = rgba(argb);
  return {color[0], color[1], color[2]};
}

void set_color(lattice_ui_theme_v1* theme, std::uint32_t role, Argb color) {
  const auto channels = rgba(color);
  std::copy(channels.begin(), channels.end(), theme->colors[role]);
}

}  // namespace

lattice_ui_theme_v1 make_ui_theme(const ThemeSelection& selection) {
  const auto scheme = make_scheme(selection);
  lattice_ui_theme_v1 theme{};
  theme.struct_size = sizeof(theme);
  set_color(&theme, LATTICE_UI_COLOR_CANVAS, scheme.GetSurface());
  set_color(&theme, LATTICE_UI_COLOR_SURFACE, scheme.GetSurfaceContainerLow());
  set_color(&theme, LATTICE_UI_COLOR_SURFACE_VARIANT,
            scheme.GetSurfaceVariant());
  set_color(&theme, LATTICE_UI_COLOR_TEXT_PRIMARY, scheme.GetOnSurface());
  set_color(&theme, LATTICE_UI_COLOR_TEXT_SECONDARY,
            scheme.GetOnSurfaceVariant());
  set_color(&theme, LATTICE_UI_COLOR_ACCENT, scheme.GetPrimary());
  set_color(&theme, LATTICE_UI_COLOR_ON_ACCENT, scheme.GetOnPrimary());
  set_color(&theme, LATTICE_UI_COLOR_FOCUS, scheme.GetPrimary());
  set_color(&theme, LATTICE_UI_COLOR_DANGER, scheme.GetError());

  theme.font_size = selection.profile == StyleProfile::compact ? 14.0F : 16.0F;
  theme.line_height = 1.35F;
  theme.spacing = selection.profile == StyleProfile::compact ? 6.0F : 10.0F;
  theme.control_radius = selection.profile == StyleProfile::compact ? 4.0F : 9.0F;
  theme.focus_width = 2.0F;
  theme.motion_scale = 1.0F;
  return theme;
}

std::array<std::array<float, 3>, wallpaper_palette_limit>
make_accent_palette(const ThemeSelection& selection) {
  const auto scheme = make_scheme(selection);
  return {rgb(scheme.GetPrimary()), rgb(scheme.GetSecondary()),
          rgb(scheme.GetTertiary()), rgb(scheme.GetError()),
          rgb(scheme.GetInversePrimary())};
}

std::string_view material_scheme_variant_id() noexcept {
  return scheme_variant;
}

double material_scheme_contrast_level() noexcept {
  return scheme_contrast_level;
}

}  // namespace lattice::appearance
