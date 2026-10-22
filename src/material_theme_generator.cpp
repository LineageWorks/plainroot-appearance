#include "theme_model.hpp"

#include <cpp/blend/blend.h>
#include <cpp/cam/hct.h>
#include <cpp/palettes/tones.h>
#include <cpp/scheme/scheme_tonal_spot.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace plainroot::appearance {
namespace {

using material_color_utilities::Argb;
using material_color_utilities::SchemeTonalSpot;
using material_color_utilities::TonalPalette;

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

void set_color(plainroot_ui_theme_v3* theme, std::uint32_t role, Argb color) {
  const auto channels = rgba(color);
  std::copy(channels.begin(), channels.end(), theme->colors[role]);
}

void set_status_color(plainroot_ui_theme_v5* theme, std::uint32_t role,
                      Argb color) {
  const auto channels = rgba(color);
  std::copy(channels.begin(), channels.end(),
            theme->status_colors[role - PLAINROOT_UI_COLOR_ROLE_COUNT_V3]);
}

void set_status_palette(plainroot_ui_theme_v5* theme,
                        const ThemeSelection& selection) {
  struct StatusSeed {
    Argb color;
    std::uint32_t color_role;
    std::uint32_t on_color_role;
    std::uint32_t container_role;
    std::uint32_t on_container_role;
  };
  constexpr StatusSeed status_seeds[]{
      {0xff006e1cU, PLAINROOT_UI_COLOR_SUCCESS_V5,
       PLAINROOT_UI_COLOR_ON_SUCCESS_V5,
       PLAINROOT_UI_COLOR_SUCCESS_CONTAINER_V5,
       PLAINROOT_UI_COLOR_ON_SUCCESS_CONTAINER_V5},
      {0xff795900U, PLAINROOT_UI_COLOR_WARNING_V5,
       PLAINROOT_UI_COLOR_ON_WARNING_V5,
       PLAINROOT_UI_COLOR_WARNING_CONTAINER_V5,
       PLAINROOT_UI_COLOR_ON_WARNING_CONTAINER_V5},
      {0xff0061a4U, PLAINROOT_UI_COLOR_INFO_V5,
       PLAINROOT_UI_COLOR_ON_INFO_V5,
       PLAINROOT_UI_COLOR_INFO_CONTAINER_V5,
       PLAINROOT_UI_COLOR_ON_INFO_CONTAINER_V5},
  };
  const bool dark = selection.variant == ColorVariant::dark;
  const auto source = seed_color(selection);
  for (const auto& status : status_seeds) {
    const auto harmonized =
        material_color_utilities::BlendHarmonize(status.color, source);
    const TonalPalette tones{material_color_utilities::Hct(harmonized)};
    set_status_color(theme, status.color_role, tones.get(dark ? 80.0 : 40.0));
    set_status_color(theme, status.on_color_role,
                     tones.get(dark ? 20.0 : 100.0));
    set_status_color(theme, status.container_role,
                     tones.get(dark ? 30.0 : 90.0));
    set_status_color(theme, status.on_container_role,
                     tones.get(dark ? 90.0 : 10.0));
  }
}

void project_legacy(plainroot_ui_theme_v3* theme, std::uint32_t legacy_role,
                    std::uint32_t material_role) {
  std::copy(theme->colors[material_role], theme->colors[material_role] + 4,
            theme->base.base.colors[legacy_role]);
  std::copy(theme->colors[material_role], theme->colors[material_role] + 4,
            theme->colors[legacy_role]);
}

}  // namespace

plainroot_ui_theme_v3 make_ui_theme(const ThemeSelection& selection) {
  const auto scheme = make_scheme(selection);
  plainroot_ui_theme_v3 theme{};
  theme.struct_size = sizeof(theme);
  const auto preset = selection.variant == ColorVariant::dark
      ? PLAINROOT_UI_THEME_DARK : PLAINROOT_UI_THEME_LIGHT;
  (void)plainroot_ui_theme_default_v3(preset, &theme);

  set_color(&theme, PLAINROOT_UI_COLOR_PRIMARY_V3, scheme.GetPrimary());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_PRIMARY_V3, scheme.GetOnPrimary());
  set_color(&theme, PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3,
            scheme.GetPrimaryContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3,
            scheme.GetOnPrimaryContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_SECONDARY_V3, scheme.GetSecondary());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_SECONDARY_V3,
            scheme.GetOnSecondary());
  set_color(&theme, PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3,
            scheme.GetSecondaryContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3,
            scheme.GetOnSecondaryContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_TERTIARY_V3, scheme.GetTertiary());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_TERTIARY_V3,
            scheme.GetOnTertiary());
  set_color(&theme, PLAINROOT_UI_COLOR_TERTIARY_CONTAINER_V3,
            scheme.GetTertiaryContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_TERTIARY_CONTAINER_V3,
            scheme.GetOnTertiaryContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_ERROR_V3, scheme.GetError());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_ERROR_V3, scheme.GetOnError());
  set_color(&theme, PLAINROOT_UI_COLOR_ERROR_CONTAINER_V3,
            scheme.GetErrorContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_ERROR_CONTAINER_V3,
            scheme.GetOnErrorContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_V3, scheme.GetSurface());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_SURFACE_V3, scheme.GetOnSurface());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
            scheme.GetSurfaceVariant());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
            scheme.GetOnSurfaceVariant());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_DIM_V3, scheme.GetSurfaceDim());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_BRIGHT_V3,
            scheme.GetSurfaceBright());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOWEST_V3,
            scheme.GetSurfaceContainerLowest());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
            scheme.GetSurfaceContainerLow());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3,
            scheme.GetSurfaceContainer());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3,
            scheme.GetSurfaceContainerHigh());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3,
            scheme.GetSurfaceContainerHighest());
  set_color(&theme, PLAINROOT_UI_COLOR_OUTLINE_V3, scheme.GetOutline());
  set_color(&theme, PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
            scheme.GetOutlineVariant());
  set_color(&theme, PLAINROOT_UI_COLOR_INVERSE_SURFACE_V3,
            scheme.GetInverseSurface());
  set_color(&theme, PLAINROOT_UI_COLOR_INVERSE_ON_SURFACE_V3,
            scheme.GetInverseOnSurface());
  set_color(&theme, PLAINROOT_UI_COLOR_INVERSE_PRIMARY_V3,
            scheme.GetInversePrimary());
  set_color(&theme, PLAINROOT_UI_COLOR_SHADOW_V3, scheme.GetShadow());
  set_color(&theme, PLAINROOT_UI_COLOR_SCRIM_V3, scheme.GetScrim());
  set_color(&theme, PLAINROOT_UI_COLOR_SURFACE_TINT_V3,
            scheme.GetSurfaceTint());
  set_color(&theme, PLAINROOT_UI_COLOR_PRIMARY_FIXED_V3,
            scheme.GetPrimaryFixed());
  set_color(&theme, PLAINROOT_UI_COLOR_PRIMARY_FIXED_DIM_V3,
            scheme.GetPrimaryFixedDim());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_V3,
            scheme.GetOnPrimaryFixed());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_VARIANT_V3,
            scheme.GetOnPrimaryFixedVariant());
  set_color(&theme, PLAINROOT_UI_COLOR_SECONDARY_FIXED_V3,
            scheme.GetSecondaryFixed());
  set_color(&theme, PLAINROOT_UI_COLOR_SECONDARY_FIXED_DIM_V3,
            scheme.GetSecondaryFixedDim());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_V3,
            scheme.GetOnSecondaryFixed());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_VARIANT_V3,
            scheme.GetOnSecondaryFixedVariant());
  set_color(&theme, PLAINROOT_UI_COLOR_TERTIARY_FIXED_V3,
            scheme.GetTertiaryFixed());
  set_color(&theme, PLAINROOT_UI_COLOR_TERTIARY_FIXED_DIM_V3,
            scheme.GetTertiaryFixedDim());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_V3,
            scheme.GetOnTertiaryFixed());
  set_color(&theme, PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_VARIANT_V3,
            scheme.GetOnTertiaryFixedVariant());

  project_legacy(&theme, PLAINROOT_UI_COLOR_CANVAS,
                 PLAINROOT_UI_COLOR_SURFACE_V3);
  project_legacy(&theme, PLAINROOT_UI_COLOR_SURFACE,
                 PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3);
  project_legacy(&theme, PLAINROOT_UI_COLOR_SURFACE_VARIANT,
                 PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3);
  project_legacy(&theme, PLAINROOT_UI_COLOR_TEXT_PRIMARY,
                 PLAINROOT_UI_COLOR_ON_SURFACE_V3);
  project_legacy(&theme, PLAINROOT_UI_COLOR_TEXT_SECONDARY,
                 PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3);
  project_legacy(&theme, PLAINROOT_UI_COLOR_ACCENT,
                 PLAINROOT_UI_COLOR_PRIMARY_V3);
  project_legacy(&theme, PLAINROOT_UI_COLOR_ON_ACCENT,
                 PLAINROOT_UI_COLOR_ON_PRIMARY_V3);
  project_legacy(&theme, PLAINROOT_UI_COLOR_FOCUS,
                 PLAINROOT_UI_COLOR_PRIMARY_V3);
  project_legacy(&theme, PLAINROOT_UI_COLOR_DANGER,
                 PLAINROOT_UI_COLOR_ERROR_V3);

  theme.base.base.font_size = selection.profile == StyleProfile::compact
      ? 14.0F : 16.0F;
  theme.base.base.line_height = 1.35F;
  theme.base.base.spacing = selection.profile == StyleProfile::compact
      ? 6.0F : 10.0F;
  theme.base.base.control_radius = selection.profile == StyleProfile::compact
      ? 4.0F : 9.0F;
  theme.base.base.focus_width = 2.0F;
  theme.base.base.motion_scale = 1.0F;
  constexpr std::array<float, PLAINROOT_UI_SPACING_COUNT_V2> spacing_scale{
      0.0F, 0.5F, 1.0F, 1.5F, 2.0F, 3.0F, 4.0F, 6.0F};
  for (std::size_t index = 0; index < spacing_scale.size(); ++index)
    theme.base.spacing[index] = theme.base.base.spacing * spacing_scale[index];
  return theme;
}

plainroot_ui_theme_v5 make_ui_theme_v5(const ThemeSelection& selection) {
  plainroot_ui_theme_v5 theme{};
  theme.struct_size = sizeof(theme);
  const auto preset = selection.variant == ColorVariant::dark
      ? PLAINROOT_UI_THEME_DARK : PLAINROOT_UI_THEME_LIGHT;
  (void)plainroot_ui_theme_default_v5(preset, &theme);
  theme.base.base = make_ui_theme(selection);
  set_status_palette(&theme, selection);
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

}  // namespace plainroot::appearance
