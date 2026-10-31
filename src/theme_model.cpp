#include "theme_model.hpp"
#include "i18n.hpp"
#include "operations_selection.hpp"

#include <plainroot/appearance/operations.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace plainroot::appearance {
namespace {

void copy_semantic_colors(const plainroot_appearance_theme_snapshot_v1& source,
                          plainroot_ui_theme_v3* target) {
  if (target == nullptr) return;
  constexpr auto offset = PLAINROOT_UI_COLOR_ROLE_COUNT;
  for (std::size_t role = 0;
       role < PLAINROOT_APPEARANCE_COLOR_ROLE_COUNT_V1; ++role)
    std::copy(source.colors[role], source.colors[role] + 4,
              target->colors[offset + role]);

  constexpr std::array<std::pair<uint32_t, std::size_t>, 9> legacy_roles{{
      {PLAINROOT_UI_COLOR_CANVAS, PLAINROOT_APPEARANCE_COLOR_SURFACE_V1},
      {PLAINROOT_UI_COLOR_SURFACE,
       PLAINROOT_APPEARANCE_COLOR_SURFACE_CONTAINER_LOW_V1},
      {PLAINROOT_UI_COLOR_SURFACE_VARIANT,
       PLAINROOT_APPEARANCE_COLOR_SURFACE_VARIANT_V1},
      {PLAINROOT_UI_COLOR_TEXT_PRIMARY,
       PLAINROOT_APPEARANCE_COLOR_ON_SURFACE_V1},
      {PLAINROOT_UI_COLOR_TEXT_SECONDARY,
       PLAINROOT_APPEARANCE_COLOR_ON_SURFACE_VARIANT_V1},
      {PLAINROOT_UI_COLOR_ACCENT, PLAINROOT_APPEARANCE_COLOR_PRIMARY_V1},
      {PLAINROOT_UI_COLOR_ON_ACCENT,
       PLAINROOT_APPEARANCE_COLOR_ON_PRIMARY_V1},
      {PLAINROOT_UI_COLOR_FOCUS, PLAINROOT_APPEARANCE_COLOR_PRIMARY_V1},
      {PLAINROOT_UI_COLOR_DANGER, PLAINROOT_APPEARANCE_COLOR_ERROR_V1},
  }};
  for (const auto& [legacy, semantic] : legacy_roles) {
    const float* color = source.colors[semantic];
    std::copy(color, color + 4, target->colors[legacy]);
    std::copy(color, color + 4, target->base.base.colors[legacy]);
  }

  target->base.base.font_size = source.font_size;
  target->base.base.line_height = source.line_height;
  target->base.base.spacing = source.spacing;
  target->base.base.control_radius = source.control_radius;
  target->base.base.focus_width = source.focus_width;
  target->base.base.motion_scale = source.motion_scale;
  target->base.base.reduced_motion = source.reduced_motion;
  std::copy(source.spacing_scale,
            source.spacing_scale + PLAINROOT_APPEARANCE_SPACING_COUNT_V1,
            target->base.spacing);
}

bool generate_snapshot(const ThemeSelection& selection,
                       plainroot_appearance_theme_snapshot_v1* snapshot) {
  if (snapshot == nullptr) return false;
  OperationsSelection request(selection);
  snapshot->struct_size = sizeof(*snapshot);
  std::array<char, 256> error{};
  return plainroot_appearance_generate_theme_v1(
             &request.value, snapshot, error.data(), error.size()) ==
         PLAINROOT_APPEARANCE_RESULT_OK;
}

}  // namespace

std::string_view source_id(PaletteSource source) noexcept {
  const auto* id = plainroot_appearance_palette_source_id_v1(
      static_cast<uint32_t>(source));
  return id == nullptr ? std::string_view("unknown") : std::string_view(id);
}

std::string_view source_name(PaletteSource source) noexcept {
  switch (source) {
    case PaletteSource::nord: return tr("Nord palette");
    case PaletteSource::solarized: return tr("Solarized palette");
    case PaletteSource::wallpaper: return tr("Wallpaper");
  }
  return tr("Unknown palette");
}

std::string_view profile_id(StyleProfile profile) noexcept {
  const auto* id = plainroot_appearance_style_profile_id_v1(
      static_cast<uint32_t>(profile));
  return id == nullptr ? std::string_view("unknown") : std::string_view(id);
}

std::string_view profile_name(StyleProfile profile) noexcept {
  switch (profile) {
    case StyleProfile::default_style: return tr("Default");
    case StyleProfile::retro: return tr("Retro");
    case StyleProfile::modern: return tr("Modern");
    case StyleProfile::compact: return tr("Compact");
  }
  return tr("Unknown");
}

std::string_view palette_strategy_id(PaletteStrategy strategy) noexcept {
  const auto* id = plainroot_appearance_palette_strategy_id_v1(
      static_cast<uint32_t>(strategy));
  return id == nullptr ? std::string_view("unknown") : std::string_view(id);
}

std::string_view palette_strategy_name(PaletteStrategy strategy) noexcept {
  switch (strategy) {
    case PaletteStrategy::balanced: return tr("Balanced");
    case PaletteStrategy::dominant: return tr("Dominant colors");
    case PaletteStrategy::vivid: return tr("Vivid colors");
  }
  return tr("Balanced");
}

bool parse_generated_theme_id(std::string_view id,
                              std::string_view color_scheme,
                              ThemeSelection* selection) {
  if (selection == nullptr) return false;
  const std::string id_copy(id);
  const std::string scheme_copy(color_scheme);
  plainroot_appearance_theme_identity_v1 identity{};
  identity.struct_size = sizeof(identity);
  if (plainroot_appearance_parse_theme_identity_v1(
          id_copy.c_str(), scheme_copy.c_str(), &identity) !=
      PLAINROOT_APPEARANCE_RESULT_OK)
    return false;
  ThemeSelection parsed{};
  parsed.source = static_cast<PaletteSource>(identity.source);
  parsed.profile = static_cast<StyleProfile>(identity.profile);
  parsed.variant = static_cast<ColorVariant>(identity.variant);
  parsed.palette_strategy =
      static_cast<PaletteStrategy>(identity.palette_strategy);
  if (parsed.source == PaletteSource::wallpaper)
    parsed.wallpaper_content_id = identity.wallpaper_content_id;
  *selection = std::move(parsed);
  return true;
}

std::string generated_theme_id(const ThemeSelection& selection) {
  OperationsSelection request(selection);
  std::array<char, 256> output{};
  if (plainroot_appearance_theme_id_v1(&request.value, output.data(),
                                      output.size()) !=
      PLAINROOT_APPEARANCE_RESULT_OK)
    return {};
  return output.data();
}

std::string generated_theme_label(const ThemeSelection& selection) {
  const auto source = selection.source == PaletteSource::wallpaper &&
                              !selection.wallpaper_label.empty()
                          ? selection.wallpaper_label
                          : std::string(source_name(selection.source));
  return source + " · " +
         (selection.source == PaletteSource::wallpaper
              ? std::string(palette_strategy_name(selection.palette_strategy)) +
                    " · "
              : std::string()) +
         std::string(profile_name(selection.profile)) + " · " +
         (selection.variant == ColorVariant::dark ? tr("Dark") : tr("Light"));
}

plainroot_ui_theme_v3 make_ui_theme(const ThemeSelection& selection) {
  plainroot_ui_theme_v3 result{};
  result.struct_size = sizeof(result);
  (void)plainroot_ui_theme_default_v3(
      selection.variant == ColorVariant::dark ? PLAINROOT_UI_THEME_DARK
                                               : PLAINROOT_UI_THEME_LIGHT,
      &result);
  plainroot_appearance_theme_snapshot_v1 snapshot{};
  if (generate_snapshot(selection, &snapshot))
    copy_semantic_colors(snapshot, &result);
  return result;
}

plainroot_ui_theme_v5 make_ui_theme_v5(const ThemeSelection& selection) {
  plainroot_ui_theme_v5 result{};
  result.struct_size = sizeof(result);
  (void)plainroot_ui_theme_default_v5(
      selection.variant == ColorVariant::dark ? PLAINROOT_UI_THEME_DARK
                                               : PLAINROOT_UI_THEME_LIGHT,
      &result);
  plainroot_appearance_theme_snapshot_v1 snapshot{};
  if (generate_snapshot(selection, &snapshot)) {
    copy_semantic_colors(snapshot, &result.base.base);
    result.base.motion_scheme = snapshot.motion_scheme;
    for (std::size_t role = 0;
         role < PLAINROOT_APPEARANCE_STATUS_COLOR_ROLE_COUNT_V1; ++role)
      std::copy(snapshot.status_colors[role], snapshot.status_colors[role] + 4,
                result.status_colors[role]);
  }
  return result;
}

std::array<std::array<float, 3>, wallpaper_palette_limit>
make_accent_palette(const ThemeSelection& selection) {
  const auto theme = make_ui_theme(selection);
  constexpr std::array<std::size_t, wallpaper_palette_limit> roles{
      PLAINROOT_UI_COLOR_PRIMARY_V3, PLAINROOT_UI_COLOR_SECONDARY_V3,
      PLAINROOT_UI_COLOR_TERTIARY_V3, PLAINROOT_UI_COLOR_ERROR_V3,
      PLAINROOT_UI_COLOR_INVERSE_PRIMARY_V3};
  std::array<std::array<float, 3>, wallpaper_palette_limit> result{};
  for (std::size_t index = 0; index < roles.size(); ++index)
    std::copy(theme.colors[roles[index]], theme.colors[roles[index]] + 3,
              result[index].begin());
  return result;
}

std::string_view material_scheme_variant_id() noexcept {
  return "tonal_spot";
}

double material_scheme_contrast_level() noexcept { return 0.0; }

WallpaperPalette extract_wallpaper_palette(uint32_t width, uint32_t height,
                                            std::size_t row_stride,
                                            std::span<const uint8_t> rgba,
                                            PaletteStrategy strategy) {
  WallpaperPalette result{};
  result.strategy = strategy;
  plainroot_appearance_wallpaper_palette_v1 palette{};
  palette.struct_size = sizeof(palette);
  std::array<char, 256> error{};
  const auto status = plainroot_appearance_extract_wallpaper_palette_v1(
      width, height, row_stride, rgba.data(), rgba.size(),
      static_cast<uint32_t>(strategy), &palette, error.data(), error.size());
  if (status != PLAINROOT_APPEARANCE_RESULT_OK) return result;
  result.content_id = palette.content_id;
  result.strategy = static_cast<PaletteStrategy>(palette.strategy);
  result.count = std::min<std::size_t>(palette.color_count,
                                      result.colors.size());
  for (std::size_t index = 0; index < result.count; ++index) {
    std::copy(std::begin(palette.colors[index].rgb),
              std::end(palette.colors[index].rgb),
              result.colors[index].rgb.begin());
    result.colors[index].weight = palette.colors[index].weight;
  }
  return result;
}

}  // namespace plainroot::appearance
