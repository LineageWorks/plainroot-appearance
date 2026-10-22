#include "appearance_apply.hpp"
#include "generated_file.hpp"
#include "gtk_theme_exporter.hpp"
#include "terminal_theme_exporter.hpp"
#include "wezterm_theme_exporter.hpp"

#include <plainroot/settings/client.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string_view>
#include <utility>

namespace plainroot::appearance {
namespace {

void write_json_string(std::ostream& output, std::string_view value) {
  output << '"';
  constexpr char hex[] = "0123456789abcdef";
  for (const unsigned char byte : value) {
    if (byte == '"' || byte == '\\') {
      output << '\\' << static_cast<char>(byte);
    } else if (byte < 0x20) {
      output << "\\u00" << hex[byte >> 4] << hex[byte & 0x0f];
    } else {
      output << static_cast<char>(byte);
    }
  }
  output << '"';
}

std::filesystem::path data_directory() {
  const char* xdg_data = std::getenv("XDG_DATA_HOME");
  if (xdg_data != nullptr && *xdg_data != '\0') return xdg_data;
  const char* home = std::getenv("HOME");
  return std::filesystem::path(home == nullptr ? "." : home) / ".local" /
         "share";
}

bool write_theme_bundle(const ThemeSelection& selection,
                        std::filesystem::path* saved_path,
                        std::string* error) {
  const auto theme = make_ui_theme(selection);
  const auto status_theme = make_ui_theme_v5(selection);
  auto light_selection = selection;
  light_selection.variant = ColorVariant::light;
  const auto light_theme = make_ui_theme(light_selection);
  const auto light_status_theme = make_ui_theme_v5(light_selection);
  auto dark_selection = selection;
  dark_selection.variant = ColorVariant::dark;
  const auto dark_theme = make_ui_theme(dark_selection);
  const auto dark_status_theme = make_ui_theme_v5(dark_selection);
  const auto accent_palette = make_accent_palette(selection);
  const auto id = generated_theme_id(selection);
  const auto directory = data_directory() / "plainroot" / "appearance" / "themes";
  if (!detail::create_generated_directories(
          directory, "unable to create the generated theme directory", error))
    return false;

  const auto path = directory / (id + ".json");
  static constexpr std::array<std::string_view, 9> color_names{
      "canvas", "surface", "surface_variant", "text_primary",
      "text_secondary", "accent", "on_accent", "focus", "danger"};
  static constexpr std::array<std::pair<std::string_view, uint32_t>,
                                PLAINROOT_UI_MATERIAL_COLOR_ROLE_COUNT_V3>
      material_roles{{
          {"primary", PLAINROOT_UI_COLOR_PRIMARY_V3},
          {"on_primary", PLAINROOT_UI_COLOR_ON_PRIMARY_V3},
          {"primary_container", PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3},
          {"on_primary_container", PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3},
          {"secondary", PLAINROOT_UI_COLOR_SECONDARY_V3},
          {"on_secondary", PLAINROOT_UI_COLOR_ON_SECONDARY_V3},
          {"secondary_container", PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3},
          {"on_secondary_container", PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3},
          {"tertiary", PLAINROOT_UI_COLOR_TERTIARY_V3},
          {"on_tertiary", PLAINROOT_UI_COLOR_ON_TERTIARY_V3},
          {"tertiary_container", PLAINROOT_UI_COLOR_TERTIARY_CONTAINER_V3},
          {"on_tertiary_container", PLAINROOT_UI_COLOR_ON_TERTIARY_CONTAINER_V3},
          {"error", PLAINROOT_UI_COLOR_ERROR_V3},
          {"on_error", PLAINROOT_UI_COLOR_ON_ERROR_V3},
          {"error_container", PLAINROOT_UI_COLOR_ERROR_CONTAINER_V3},
          {"on_error_container", PLAINROOT_UI_COLOR_ON_ERROR_CONTAINER_V3},
          {"surface", PLAINROOT_UI_COLOR_SURFACE_V3},
          {"on_surface", PLAINROOT_UI_COLOR_ON_SURFACE_V3},
          {"surface_variant", PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3},
          {"on_surface_variant", PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3},
          {"surface_dim", PLAINROOT_UI_COLOR_SURFACE_DIM_V3},
          {"surface_bright", PLAINROOT_UI_COLOR_SURFACE_BRIGHT_V3},
          {"surface_container_lowest", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOWEST_V3},
          {"surface_container_low", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3},
          {"surface_container", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3},
          {"surface_container_high", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3},
          {"surface_container_highest", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3},
          {"outline", PLAINROOT_UI_COLOR_OUTLINE_V3},
          {"outline_variant", PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3},
          {"inverse_surface", PLAINROOT_UI_COLOR_INVERSE_SURFACE_V3},
          {"inverse_on_surface", PLAINROOT_UI_COLOR_INVERSE_ON_SURFACE_V3},
          {"inverse_primary", PLAINROOT_UI_COLOR_INVERSE_PRIMARY_V3},
          {"shadow", PLAINROOT_UI_COLOR_SHADOW_V3},
          {"scrim", PLAINROOT_UI_COLOR_SCRIM_V3},
          {"surface_tint", PLAINROOT_UI_COLOR_SURFACE_TINT_V3},
          {"primary_fixed", PLAINROOT_UI_COLOR_PRIMARY_FIXED_V3},
          {"primary_fixed_dim", PLAINROOT_UI_COLOR_PRIMARY_FIXED_DIM_V3},
          {"on_primary_fixed", PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_V3},
          {"on_primary_fixed_variant", PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_VARIANT_V3},
          {"secondary_fixed", PLAINROOT_UI_COLOR_SECONDARY_FIXED_V3},
          {"secondary_fixed_dim", PLAINROOT_UI_COLOR_SECONDARY_FIXED_DIM_V3},
          {"on_secondary_fixed", PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_V3},
          {"on_secondary_fixed_variant", PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_VARIANT_V3},
          {"tertiary_fixed", PLAINROOT_UI_COLOR_TERTIARY_FIXED_V3},
          {"tertiary_fixed_dim", PLAINROOT_UI_COLOR_TERTIARY_FIXED_DIM_V3},
          {"on_tertiary_fixed", PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_V3},
          {"on_tertiary_fixed_variant", PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_VARIANT_V3},
      }};
  std::ostringstream output;
  output << "{\n  \"schema_version\": 6,\n  \"id\": ";
  write_json_string(output, id);
  output << ",\n  \"label\": ";
  write_json_string(output, generated_theme_label(selection));
  output << ",\n  \"source\": ";
  write_json_string(output, source_id(selection.source));
  output << ",\n  \"profile\": ";
  write_json_string(output, profile_id(selection.profile));
  output << ",\n  \"palette_strategy\": ";
  write_json_string(output, selection.source == PaletteSource::wallpaper
                                ? palette_strategy_id(selection.palette_strategy)
                                : std::string_view("none"));
  output << ",\n  \"variant\": ";
  write_json_string(output, selection.variant == ColorVariant::dark
                                ? "dark" : "light");
  output << ",\n  \"color_scheme\": \"material_3\",\n"
         << "  \"color_scheme_variant\": \""
         << material_scheme_variant_id() << "\",\n"
         << "  \"contrast_level\": "
         << material_scheme_contrast_level() << ",\n"
         << "  \"colors\": {\n";
  output << std::fixed << std::setprecision(6);
  for (std::size_t role = 0; role < color_names.size(); ++role) {
    output << "    \"" << color_names[role] << "\": ["
           << theme.colors[role][0] << ", " << theme.colors[role][1]
           << ", " << theme.colors[role][2] << ", "
           << theme.colors[role][3] << "]"
           << (role + 1 == color_names.size() ? "\n" : ",\n");
  }
  output << "  },\n  \"material_roles\": {\n";
  for (std::size_t index = 0; index < material_roles.size(); ++index) {
    const auto [name, role] = material_roles[index];
    output << "    \"" << name << "\": ["
           << theme.colors[role][0] << ", " << theme.colors[role][1]
           << ", " << theme.colors[role][2] << ", "
           << theme.colors[role][3] << "]"
           << (index + 1 == material_roles.size() ? "\n" : ",\n");
  }
  static constexpr std::array<std::pair<std::string_view, uint32_t>, 16>
      status_roles{{
          {"danger", PLAINROOT_UI_COLOR_ERROR_V3},
          {"on_danger", PLAINROOT_UI_COLOR_ON_ERROR_V3},
          {"danger_container", PLAINROOT_UI_COLOR_ERROR_CONTAINER_V3},
          {"on_danger_container", PLAINROOT_UI_COLOR_ON_ERROR_CONTAINER_V3},
          {"success", PLAINROOT_UI_COLOR_SUCCESS_V5},
          {"on_success", PLAINROOT_UI_COLOR_ON_SUCCESS_V5},
          {"success_container", PLAINROOT_UI_COLOR_SUCCESS_CONTAINER_V5},
          {"on_success_container", PLAINROOT_UI_COLOR_ON_SUCCESS_CONTAINER_V5},
          {"warning", PLAINROOT_UI_COLOR_WARNING_V5},
          {"on_warning", PLAINROOT_UI_COLOR_ON_WARNING_V5},
          {"warning_container", PLAINROOT_UI_COLOR_WARNING_CONTAINER_V5},
          {"on_warning_container", PLAINROOT_UI_COLOR_ON_WARNING_CONTAINER_V5},
          {"info", PLAINROOT_UI_COLOR_INFO_V5},
          {"on_info", PLAINROOT_UI_COLOR_ON_INFO_V5},
          {"info_container", PLAINROOT_UI_COLOR_INFO_CONTAINER_V5},
          {"on_info_container", PLAINROOT_UI_COLOR_ON_INFO_CONTAINER_V5},
      }};
  output << "  },\n  \"status_roles\": {\n";
  for (std::size_t index = 0; index < status_roles.size(); ++index) {
    const auto [name, role] = status_roles[index];
    const float* color = role < PLAINROOT_UI_COLOR_ROLE_COUNT_V3
        ? theme.colors[role]
        : status_theme.status_colors[role -
                                     PLAINROOT_UI_COLOR_ROLE_COUNT_V3];
    output << "    \"" << name << "\": [" << color[0] << ", "
           << color[1] << ", " << color[2] << ", " << color[3] << "]"
           << (index + 1 == status_roles.size() ? "\n" : ",\n");
  }
  output << "  },\n  \"source_palette\": [\n";
  if (selection.source == PaletteSource::wallpaper) {
    for (std::size_t index = 0; index < selection.wallpaper_palette_size;
         ++index) {
      const auto& swatch = selection.wallpaper_palette[index];
      output << "    {\"rgb\": [" << swatch.rgb[0] << ", "
             << swatch.rgb[1] << ", " << swatch.rgb[2]
             << "], \"weight\": " << swatch.weight << "}"
             << (index + 1 == selection.wallpaper_palette_size ? "\n" : ",\n");
    }
  }
  output << "  ],\n  \"accent_palette\": [\n";
  for (std::size_t index = 0; index < accent_palette.size(); ++index) {
    const auto& color = accent_palette[index];
    output << "    [" << color[0] << ", " << color[1] << ", "
           << color[2] << "]"
           << (index + 1 == accent_palette.size() ? "\n" : ",\n");
  }
  output << "  ],\n";
  const auto write_ui_theme = [&output](
      const plainroot_ui_theme_v3& value,
      const plainroot_ui_theme_v5& status_value) {
    output << "{\n"
         << "    \"schema_version\": 1,\n"
         << "    \"font_size\": " << value.base.base.font_size << ",\n"
         << "    \"line_height\": " << value.base.base.line_height << ",\n"
         << "    \"spacing\": " << value.base.base.spacing << ",\n"
         << "    \"control_radius\": " << value.base.base.control_radius
         << ",\n"
         << "    \"focus_width\": " << value.base.base.focus_width << ",\n"
         << "    \"motion_scale\": " << value.base.base.motion_scale
         << ",\n    \"reduced_motion\": "
         << (value.base.base.reduced_motion != 0 ? "true" : "false")
         << ",\n    \"spacing_scale\": [";
  for (std::size_t index = 0; index < PLAINROOT_UI_SPACING_COUNT_V2; ++index)
    output << (index == 0 ? "" : ", ") << value.base.spacing[index];
  output << "],\n    \"colors\": [\n";
  for (std::size_t role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT_V3; ++role) {
    output << "      [" << value.colors[role][0] << ", "
           << value.colors[role][1] << ", " << value.colors[role][2]
           << ", " << value.colors[role][3] << "]"
           << (role + 1 == PLAINROOT_UI_COLOR_ROLE_COUNT_V3 ? "\n" : ",\n");
  }
  output << "    ],\n    \"status_colors\": [\n";
  for (std::size_t role = 0;
       role < PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5; ++role) {
    output << "      [" << status_value.status_colors[role][0] << ", "
           << status_value.status_colors[role][1] << ", "
           << status_value.status_colors[role][2] << ", "
           << status_value.status_colors[role][3] << "]"
           << (role + 1 == PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5
                   ? "\n" : ",\n");
  }
  output << "    ]\n  }";
  };
  output << ",\n  \"ui_theme\": ";
  write_ui_theme(theme, status_theme);
  output << ",\n  \"ui_theme_light\": ";
  write_ui_theme(light_theme, light_status_theme);
  output << ",\n  \"ui_theme_dark\": ";
  write_ui_theme(dark_theme, dark_status_theme);
  output << ",\n  \"metrics\": {\n"
         << "    \"font_size\": " << theme.base.base.font_size << ",\n"
         << "    \"line_height\": " << theme.base.base.line_height << ",\n"
         << "    \"spacing\": " << theme.base.base.spacing << ",\n"
         << "    \"control_radius\": " << theme.base.base.control_radius << ",\n"
         << "    \"focus_width\": " << theme.base.base.focus_width << ",\n"
         << "    \"motion_scale\": " << theme.base.base.motion_scale << "\n"
         << "  }\n}\n";
  const std::string serialized = output.str();
  if (!detail::write_generated_file(path, serialized, error)) return false;
  if (saved_path != nullptr) *saved_path = path;
  return true;
}

}  // namespace

bool apply_appearance(const ThemeSelection& selection,
                      const DisplayTarget& target,
                      std::string_view wallpaper_path,
                      std::string* message) {
  if (selection.source == PaletteSource::wallpaper &&
      selection.wallpaper_content_id.empty()) {
    if (message != nullptr)
      *message = "wait for the wallpaper palette to finish loading";
    return false;
  }
  if (selection.source == PaletteSource::wallpaper &&
      target.stable_name.empty()) {
    if (message != nullptr)
      *message = "the selected monitor has no stable output name";
    return false;
  }

  std::filesystem::path bundle_path;
  if (!write_theme_bundle(selection, &bundle_path, message)) return false;
  std::string gtk_theme_name;
  if (!export_gtk_theme(selection, &gtk_theme_name, message)) {
    if (message != nullptr)
      *message = "theme bundle saved, but GTK theme generation failed: " +
                 *message;
    return false;
  }
  if (!export_terminal_themes(selection, message)) {
    if (message != nullptr)
      *message = "GTK theme saved, but terminal theme generation failed: " +
                 *message;
    return false;
  }
  if (!export_wezterm_theme(selection, message)) {
    if (message != nullptr)
      *message = "GTK and terminal themes saved, but WezTerm theme generation failed: " +
                 *message;
    return false;
  }

  std::array<char, 512> error{};
  plainroot_settings_client* client =
      plainroot_settings_client_create_v1(error.data(), error.size());
  if (client == nullptr) {
    if (message != nullptr)
      *message = "theme saved, but settings service is unavailable: " +
                 std::string(error.data());
    return false;
  }
  error.fill('\0');
  const auto destroy_client = [&client] {
    plainroot_settings_client_destroy(client);
  };

  auto result = plainroot_settings_client_set_active_theme_v1(
      client, generated_theme_id(selection).c_str(), error.data(), error.size());
  if (result != PLAINROOT_SETTINGS_RESULT_OK) {
    destroy_client();
    if (message != nullptr)
      *message = "theme saved, but its active selection failed: " +
                 std::string(error.data());
    return false;
  }
  error.fill('\0');
  result = plainroot_settings_client_set_gtk_theme_v1(
      client, gtk_theme_name.c_str(), error.data(), error.size());
  if (result != PLAINROOT_SETTINGS_RESULT_OK) {
    destroy_client();
    if (message != nullptr)
      *message = "theme selected, but GTK theme selection failed: " +
                 std::string(error.data());
    return false;
  }
  error.fill('\0');
  const char* color_scheme = selection.variant == ColorVariant::dark
      ? "prefer-dark" : "prefer-light";
  result = plainroot_settings_client_set_color_scheme_v1(
      client, color_scheme, error.data(), error.size());
  if (result != PLAINROOT_SETTINGS_RESULT_OK) {
    destroy_client();
    if (message != nullptr)
      *message = "theme selected, but color mode update failed: " +
                 std::string(error.data());
    return false;
  }
  if (selection.source == PaletteSource::wallpaper) {
    error.fill('\0');
    result = plainroot_settings_client_set_wallpaper_for_output_v1(
        client, target.stable_name.c_str(),
        std::string(wallpaper_path).c_str(), error.data(), error.size());
    if (result != PLAINROOT_SETTINGS_RESULT_OK) {
      destroy_client();
      if (message != nullptr)
        *message = "theme selected, but wallpaper assignment failed: " +
                   std::string(error.data());
      return false;
    }
  }
  destroy_client();
  if (message != nullptr) {
    *message = "Saved and selected " + generated_theme_label(selection) +
               "; generated GTK theme " + gtk_theme_name +
               " plus Bash, Vim (~/.vim/color.vim), Starship, and WezTerm "
               "themes";
    if (selection.source == PaletteSource::wallpaper)
      *message += "; wallpaper will update on " + target.label;
  }
  (void)bundle_path;
  return true;
}

}  // namespace plainroot::appearance
