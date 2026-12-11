#include "appearance_operations_internal.hpp"
#include "generated_file.hpp"
#include "gtk_theme_exporter.hpp"
#include "terminal_theme_exporter.hpp"
#include "theme_targets.hpp"
#include "wezterm_theme_exporter.hpp"
#ifdef PLAINROOT_APPEARANCE_CURSOR_EXPORT
#include "cursor_theme_exporter.hpp"
#endif

#include <plainroot/settings/client.h>

#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string_view>
#include <system_error>
#include <sys/file.h>
#include <unistd.h>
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
  if (xdg_data != nullptr && *xdg_data == '/') return xdg_data;
  const char* home = std::getenv("HOME");
  return std::filesystem::path(home == nullptr ? "." : home) / ".local" /
         "share";
}

bool write_theme_bundle(const ThemeSelection& selection,
                        std::vector<ThemeTargetFile>& target_files,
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
  output << "  \"ui_theme\": ";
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
  std::string serialized = output.str();
  plainroot_ui_theme_v5 validated_theme{};
  validated_theme.struct_size = sizeof(validated_theme);
  if (plainroot_ui_theme_parse_bundle_json_v1(
          serialized.data(), serialized.size(),
          PLAINROOT_UI_THEME_VARIANT_FOLLOW_ACTIVE, &validated_theme) !=
      PLAINROOT_UI_RESULT_OK) {
    if (error != nullptr)
      *error = "generated theme bundle failed semantic validation";
    return false;
  }
  if (!generate_theme_targets(data_directory(), material_roles, serialized, target_files, error))
    return false;
  return detail::write_generated_file(path, serialized, error);
}

class AppearanceApplyLock {
 public:
  ~AppearanceApplyLock() {
    if (descriptor_ >= 0) close(descriptor_);
  }

  bool acquire(std::string* error) {
    const auto directory = data_directory() / "plainroot" / "appearance";
    if (!detail::create_generated_directories(
            directory, "unable to create the Appearance coordination directory",
            error))
      return false;
    const auto path = directory / ".apply.lock";
    descriptor_ = open(path.c_str(), O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_RDWR,
                       S_IRUSR | S_IWUSR);
    if (descriptor_ < 0) {
      if (error != nullptr)
        *error = "unable to open Appearance apply lock " + path.string() +
                 ": " + std::error_code(errno, std::generic_category()).message();
      return false;
    }
    while (flock(descriptor_, LOCK_EX) != 0) {
      if (errno == EINTR) continue;
      if (error != nullptr)
        *error = "unable to lock Appearance apply: " +
                 std::error_code(errno, std::generic_category()).message();
      return false;
    }
    return true;
  }

 private:
  int descriptor_ = -1;
};

}  // namespace

namespace {

void set_outcome(plainroot_appearance_apply_report_v1* report,
                 plainroot_appearance_apply_target_v1 target,
                 plainroot_appearance_apply_status_v1 status) {
  if (report == nullptr) return;
  for (uint32_t index = 0; index < report->outcome_count; ++index) {
    if (report->outcomes[index].target == static_cast<uint32_t>(target)) {
      report->outcomes[index].status = static_cast<uint32_t>(status);
      return;
    }
  }
}

}  // namespace

plainroot_appearance_result_v1 apply_prepared_appearance(
    const ThemeSelection& selection, const std::string& output_name,
    const std::string& wallpaper_path,
    plainroot_appearance_apply_report_v1* report, std::string* message) {
  if (selection.source == PaletteSource::wallpaper &&
      selection.wallpaper_content_id.empty()) {
    if (message != nullptr)
      *message = "wait for the wallpaper palette to finish loading";
    return PLAINROOT_APPEARANCE_RESULT_PALETTE_NOT_READY;
  }
  if (selection.source == PaletteSource::wallpaper &&
      output_name.empty()) {
    if (message != nullptr)
      *message = "the selected monitor has no stable output name";
    return PLAINROOT_APPEARANCE_RESULT_OUTPUT_REQUIRED;
  }

  std::array<char, 512> error{};
  std::string operation_error;
  plainroot_settings_client* client =
      plainroot_settings_client_create_v1(error.data(), error.size());
  if (client == nullptr) {
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_SETTINGS,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr)
      *message = "settings service is unavailable: " +
                 std::string(error.data());
    return PLAINROOT_APPEARANCE_RESULT_SETTINGS_ERROR;
  }

  std::array<char, 512> expected_active{};
  std::array<char, 512> expected_gtk{};
  std::array<char, 64> expected_scheme{};
  uint64_t expected_wallpaper_revision = 0;
  const std::string snapshot_output =
      selection.source == PaletteSource::wallpaper ? output_name : "";
  auto settings_result = plainroot_settings_client_get_appearance_snapshot_v2(
      client, snapshot_output.c_str(), expected_active.data(),
      expected_active.size(), expected_gtk.data(), expected_gtk.size(),
      expected_scheme.data(), expected_scheme.size(), &expected_wallpaper_revision,
      error.data(), error.size());
  if (settings_result != PLAINROOT_SETTINGS_RESULT_OK) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_SETTINGS,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr)
      *message = "unable to capture current appearance settings: " +
                 std::string(error.data());
    return PLAINROOT_APPEARANCE_RESULT_SETTINGS_ERROR;
  }

  AppearanceApplyLock apply_lock;
  if (!apply_lock.acquire(&operation_error)) {
    plainroot_settings_client_destroy(client);
    if (message != nullptr) *message = operation_error;
    return PLAINROOT_APPEARANCE_RESULT_IO_ERROR;
  }

  std::array<char, 512> latest_active{};
  std::array<char, 512> latest_gtk{};
  std::array<char, 64> latest_scheme{};
  uint64_t latest_wallpaper_revision = 0;
  error.fill('\0');
  settings_result = plainroot_settings_client_get_appearance_snapshot_v2(
      client, snapshot_output.c_str(), latest_active.data(),
      latest_active.size(), latest_gtk.data(), latest_gtk.size(),
      latest_scheme.data(), latest_scheme.size(), &latest_wallpaper_revision,
      error.data(), error.size());
  if (settings_result != PLAINROOT_SETTINGS_RESULT_OK) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_SETTINGS,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr)
      *message = "unable to verify current appearance settings: " +
                 std::string(error.data());
    return PLAINROOT_APPEARANCE_RESULT_SETTINGS_ERROR;
  }
  if (std::strcmp(expected_active.data(), latest_active.data()) != 0 ||
      std::strcmp(expected_gtk.data(), latest_gtk.data()) != 0 ||
      std::strcmp(expected_scheme.data(), latest_scheme.data()) != 0 ||
      expected_wallpaper_revision != latest_wallpaper_revision) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_SETTINGS,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (selection.source == PaletteSource::wallpaper)
      set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_WALLPAPER,
                  PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr)
      *message = "appearance changed before this apply could start; review "
                 "the current selection and apply again";
    return PLAINROOT_APPEARANCE_RESULT_CONFLICT;
  }

  const auto starship = prepare_starship_config(selection, &operation_error);
  if (starship.empty()) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_TERMINAL_THEMES,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr) *message = operation_error;
    return PLAINROOT_APPEARANCE_RESULT_IO_ERROR;
  }

  std::vector<ThemeTargetFile> target_files;
  if (!write_theme_bundle(selection, target_files, &operation_error)) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_THEME_BUNDLE,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr) *message = operation_error;
    return PLAINROOT_APPEARANCE_RESULT_IO_ERROR;
  }
  set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_THEME_BUNDLE,
              PLAINROOT_APPEARANCE_APPLY_SUCCEEDED);

  std::string gtk_theme_name;
  operation_error.clear();
  if (!export_gtk_theme(selection, &gtk_theme_name, &operation_error)) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_GTK_THEME,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr)
      *message = "theme bundle saved, but GTK theme generation failed: " +
                 operation_error;
    return PLAINROOT_APPEARANCE_RESULT_IO_ERROR;
  }
  set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_GTK_THEME,
              PLAINROOT_APPEARANCE_APPLY_SUCCEEDED);

  operation_error.clear();
  if (!export_terminal_themes(selection, starship, &operation_error)) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_TERMINAL_THEMES,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr)
      *message = "GTK theme saved, but terminal theme generation failed: " +
                 operation_error;
    return PLAINROOT_APPEARANCE_RESULT_IO_ERROR;
  }
  set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_TERMINAL_THEMES,
              PLAINROOT_APPEARANCE_APPLY_SUCCEEDED);

  operation_error.clear();
  const auto wezterm_path = data_directory() / "plainroot" / "appearance" /
      "themes" / (theme_filename_stem(selection) + ".wezterm.lua");
  if (!export_wezterm_theme(selection, wezterm_path, &operation_error)) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_WEZTERM_THEME,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr)
      *message = "GTK and terminal themes saved, but WezTerm theme generation failed: " +
                 operation_error;
    return PLAINROOT_APPEARANCE_RESULT_IO_ERROR;
  }
  set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_WEZTERM_THEME,
              PLAINROOT_APPEARANCE_APPLY_SUCCEEDED);

#ifdef PLAINROOT_APPEARANCE_CURSOR_EXPORT
  if (!export_cursor_theme(selection, data_directory(), &operation_error)) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_THEME_BUNDLE,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr) *message = operation_error;
    return PLAINROOT_APPEARANCE_RESULT_IO_ERROR;
  }
#endif

  if (!write_theme_targets(data_directory(), target_files, &operation_error)) {
    plainroot_settings_client_destroy(client);
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_THEME_BUNDLE,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr) *message = operation_error;
    return PLAINROOT_APPEARANCE_RESULT_IO_ERROR;
  }

  error.fill('\0');
  const char* color_scheme = selection.variant == ColorVariant::dark
      ? "prefer-dark" : "prefer-light";
  settings_result = plainroot_settings_client_apply_appearance_v2(
      client, expected_active.data(), expected_gtk.data(),
      expected_scheme.data(), expected_wallpaper_revision,
      generated_theme_id(selection).c_str(), gtk_theme_name.c_str(),
      color_scheme, snapshot_output.c_str(),
      selection.source == PaletteSource::wallpaper ? wallpaper_path.c_str()
                                                   : "",
      error.data(), error.size());
  plainroot_settings_client_destroy(client);
  if (settings_result != PLAINROOT_SETTINGS_RESULT_OK) {
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_SETTINGS,
                PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (selection.source == PaletteSource::wallpaper)
      set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_WALLPAPER,
                  PLAINROOT_APPEARANCE_APPLY_FAILED);
    if (message != nullptr) {
      if (settings_result == PLAINROOT_SETTINGS_RESULT_CONFLICT) {
        *message = "appearance changed while this apply was in progress; "
                   "review the current selection and apply again";
      } else {
        *message = "theme artifacts were saved, but the appearance settings "
                   "transaction failed: " + std::string(error.data());
      }
    }
    return settings_result == PLAINROOT_SETTINGS_RESULT_CONFLICT
        ? PLAINROOT_APPEARANCE_RESULT_CONFLICT
        : PLAINROOT_APPEARANCE_RESULT_SETTINGS_ERROR;
  }
  set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_SETTINGS,
              PLAINROOT_APPEARANCE_APPLY_SUCCEEDED);
  if (selection.source == PaletteSource::wallpaper)
    set_outcome(report, PLAINROOT_APPEARANCE_APPLY_TARGET_WALLPAPER,
                PLAINROOT_APPEARANCE_APPLY_SUCCEEDED);
  return PLAINROOT_APPEARANCE_RESULT_OK;
}

}  // namespace plainroot::appearance
