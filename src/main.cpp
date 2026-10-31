#include "appearance_ui.hpp"
#include "appearance_apply.hpp"
#include "i18n.hpp"
#include "theme_model.hpp"
#include "wallpaper_loader.hpp"
#include "wallpaper_command.hpp"

#include <plainroot/core/log.hpp>
#include <plainroot/core/filesystem.hpp>
#include <plainroot/i18n/i18n.h>
#include <plainroot/settings/client.h>
#include <plainroot/toolkit/toolkit.h>

#include <json-glib/json-glib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using plainroot::appearance::format;
using plainroot::appearance::tr;
using plainroot::appearance::trf;

struct RunState {
  plainroot::appearance::AppearanceUi* ui;
  plainroot::appearance::WallpaperLoader* loader;
};

class LoggingLifetime final {
 public:
  ~LoggingLifetime() { plainroot::core::logging::shutdown(); }
};

void log(plainroot_log_level_v1 level, std::string_view component,
         std::string_view message) {
  (void)plainroot::core::logging::write(level, component, message);
}

bool json_number(JsonNode* node, double* output) {
  if (node == nullptr || output == nullptr || !JSON_NODE_HOLDS_VALUE(node))
    return false;
  const auto type = json_node_get_value_type(node);
  if (!g_type_is_a(type, G_TYPE_DOUBLE) && !g_type_is_a(type, G_TYPE_INT64) &&
      !g_type_is_a(type, G_TYPE_INT))
    return false;
  *output = g_type_is_a(type, G_TYPE_DOUBLE)
                ? json_node_get_double(node)
                : static_cast<double>(json_node_get_int(node));
  return std::isfinite(*output);
}

bool read_theme_bundle(std::string_view id, std::string* contents) {
  if (contents == nullptr || id.empty()) return false;
  std::filesystem::path data_home;
  const char* xdg_data_home = std::getenv("XDG_DATA_HOME");
  if (xdg_data_home != nullptr && xdg_data_home[0] == '/') {
    data_home = xdg_data_home;
  } else {
    const char* home = std::getenv("HOME");
    if (home == nullptr || home[0] != '/') return false;
    data_home = std::filesystem::path(home) / ".local" / "share";
  }
  const auto path = data_home / "plainroot" / "appearance" / "themes" /
                    (std::string(id) + ".json");
  plainroot::core::filesystem::Buffer buffer;
  if (plainroot::core::filesystem::read_utf8(
          path.native(), buffer, {1024 * 1024}) != PLAINROOT_CORE_FS_OK ||
      buffer.bytes().empty())
    return false;
  contents->assign(buffer.text());
  return true;
}

bool restore_selected_theme(plainroot_settings_client* settings_client,
                            plainroot::appearance::ThemeSelection* selection) {
  if (settings_client == nullptr || selection == nullptr) return false;
  std::array<char, 256> id{};
  std::array<char, 64> color_scheme{};
  std::array<char, 512> error{};
  if (plainroot_settings_client_get_active_theme_v1(
          settings_client, id.data(), id.size(), error.data(), error.size()) !=
          PLAINROOT_SETTINGS_RESULT_OK ||
      id[0] == '\0')
    return false;
  error.fill('\0');
  (void)plainroot_settings_client_get_color_scheme_v1(
      settings_client, color_scheme.data(), color_scheme.size(), error.data(),
      error.size());
  if (!plainroot::appearance::parse_generated_theme_id(
          id.data(), color_scheme.data(), selection))
    return false;

  if (selection->source != plainroot::appearance::PaletteSource::wallpaper)
    return true;
  std::string contents;
  if (!read_theme_bundle(id.data(), &contents)) return true;
  JsonParser* parser = json_parser_new();
  if (parser == nullptr) return true;
  GError* parse_error = nullptr;
  const gboolean loaded = json_parser_load_from_data(
      parser, contents.data(), static_cast<gssize>(contents.size()),
      &parse_error);
  if (parse_error != nullptr) g_error_free(parse_error);
  if (!loaded) {
    g_object_unref(parser);
    return true;
  }
  JsonNode* root = json_parser_get_root(parser);
  if (!JSON_NODE_HOLDS_OBJECT(root)) {
    g_object_unref(parser);
    return true;
  }
  JsonObject* object = json_node_get_object(root);
  if (!json_object_has_member(object, "source_palette")) {
    g_object_unref(parser);
    return true;
  }
  JsonNode* palette_node = json_object_get_member(object, "source_palette");
  if (!JSON_NODE_HOLDS_ARRAY(palette_node)) {
    g_object_unref(parser);
    return true;
  }
  JsonArray* palette = json_node_get_array(palette_node);
  const auto count = std::min<std::size_t>(
      json_array_get_length(palette),
      plainroot::appearance::wallpaper_palette_limit);
  for (std::size_t index = 0; index < count; ++index) {
    JsonNode* swatch_node = json_array_get_element(palette, index);
    if (!JSON_NODE_HOLDS_OBJECT(swatch_node)) break;
    JsonObject* swatch = json_node_get_object(swatch_node);
    if (!json_object_has_member(swatch, "rgb") ||
        !json_object_has_member(swatch, "weight"))
      break;
    JsonNode* rgb_node = json_object_get_member(swatch, "rgb");
    double weight = 0.0;
    if (!JSON_NODE_HOLDS_ARRAY(rgb_node) ||
        json_array_get_length(json_node_get_array(rgb_node)) != 3 ||
        !json_number(json_object_get_member(swatch, "weight"), &weight) ||
        weight < 0.0 || weight > 1.0)
      break;
    auto& output = selection->wallpaper_palette[index];
    bool valid = true;
    for (std::size_t channel = 0; channel < 3; ++channel) {
      double value = 0.0;
      if (!json_number(json_array_get_element(json_node_get_array(rgb_node),
                                               channel),
                       &value) ||
          value < 0.0 || value > 1.0) {
        valid = false;
        break;
      }
      output.rgb[channel] = static_cast<float>(value);
    }
    if (!valid) break;
    output.weight = static_cast<float>(weight);
    selection->wallpaper_palette_size = index + 1;
  }
  g_object_unref(parser);
  return true;
}

enum class ArgumentResult { ok, help, invalid };

ArgumentResult parse_arguments(int argc, char** argv, bool* debug,
                               std::string* font_path) {
  bool has_font_path = false;
  for (int index = 1; index < argc; ++index) {
    const std::string_view argument(argv[index]);
    if (argument == "--debug") {
      *debug = true;
    } else if (argument == "--help" || argument == "-h") {
      std::puts(tr("Usage: plainroot-appearance [--debug] [FONT_PATH]"));
      return ArgumentResult::help;
    } else if (argument.starts_with("--") || has_font_path) {
      std::fprintf(stderr, "%s\n",
                   tr("Usage: plainroot-appearance [--debug] [FONT_PATH]"));
      return ArgumentResult::invalid;
    } else {
      *font_path = argument;
      has_font_path = true;
    }
  }
  return ArgumentResult::ok;
}

void window_ready(void* user_data, plainroot_toolkit_window* window) {
  auto& state = *static_cast<RunState*>(user_data);
  state.loader->set_window(window);
  log(PLAINROOT_LOG_LEVEL_DEBUG, "window",
      "window is ready; requesting the initial wallpaper preview");
  state.ui->request_selected_wallpaper();
}

}  // namespace

int main(int argc, char** argv) {
  bool debug = false;
  for (int index = 1; index < argc; ++index)
    if (std::string_view(argv[index]) == "--debug") debug = true;
  std::string logging_error;
  const auto minimum_level =
      debug ? PLAINROOT_LOG_LEVEL_DEBUG : PLAINROOT_LOG_LEVEL_INFO;
  if (plainroot::core::logging::configure(
          {"plainroot-appearance", minimum_level}, &logging_error) !=
      PLAINROOT_LOG_RESULT_OK) {
    std::fprintf(stderr, "plainroot-appearance: unable to configure logging: %s\n",
                 logging_error.c_str());
    return 1;
  }
  LoggingLifetime logging_lifetime;

  plainroot_i18n_options_v1 i18n_options{};
  i18n_options.struct_size = sizeof(i18n_options);
  std::array<char, 512> i18n_error{};
  if (plainroot_i18n_initialize_v1(
          &i18n_options, i18n_error.data(), i18n_error.size()) !=
      PLAINROOT_I18N_RESULT_OK) {
    std::fprintf(stderr, "plainroot-appearance: %s\n", i18n_error.data());
    return 1;
  }
  if (plainroot_i18n_bind_domain_v1("plainroot-appearance", nullptr,
                                    i18n_error.data(), i18n_error.size()) !=
      PLAINROOT_I18N_RESULT_OK) {
    std::fprintf(stderr, "plainroot-appearance: %s\n", i18n_error.data());
    return 1;
  }

  bool only_global_options = true;
  for (int index = 1; index < argc; ++index) {
    const std::string_view argument(argv[index]);
    if (argument == "wallpapers" && only_global_options)
      return run_wallpaper_command(argc, argv);
    if (argument != "--debug" && argument != "--json")
      only_global_options = false;
  }

  std::string font_path;
  const auto arguments = parse_arguments(argc, argv, &debug, &font_path);
  if (arguments != ArgumentResult::ok)
    return arguments == ArgumentResult::help ? 0 : 2;
  log(PLAINROOT_LOG_LEVEL_INFO, "startup", "starting appearance application");
  if (debug)
    log(PLAINROOT_LOG_LEVEL_DEBUG, "startup", "debug logging enabled");

  std::string error;
  std::array<char, 512> message{};
  plainroot_toolkit_application_options_v1 application_options{};
  application_options.struct_size = sizeof(application_options);
  auto* application = plainroot_toolkit_application_create_v1(
      &application_options, message.data(), message.size());
  if (application == nullptr) {
    log(PLAINROOT_LOG_LEVEL_ERROR, "application", message.data());
    return 1;
  }

  auto* settings_client = plainroot_settings_client_create_v1(
      message.data(), message.size());
  plainroot::appearance::ThemeSelection initial_theme_selection{};
  const bool has_initial_theme_selection =
      restore_selected_theme(settings_client, &initial_theme_selection);
  if (has_initial_theme_selection)
    log(PLAINROOT_LOG_LEVEL_DEBUG, "theme",
        "restored the active generated theme selection before building the window");
  std::array<char, 256> preferred_output{};
  bool has_preferred_output = false;
  const auto default_output_result = settings_client == nullptr
      ? PLAINROOT_SETTINGS_RESULT_BUS_ERROR
      : plainroot_settings_client_get_default_output_v1(
            settings_client, preferred_output.data(), preferred_output.size(),
            message.data(), message.size());
  if (default_output_result == PLAINROOT_SETTINGS_RESULT_OK) {
    has_preferred_output = preferred_output[0] != '\0';
  } else {
    log(PLAINROOT_LOG_LEVEL_WARN, "settings",
        "unable to read the saved default monitor; using the compositor output fallback");
  }

  std::vector<plainroot::appearance::DisplayTarget> outputs;
  const auto output_count =
      plainroot_toolkit_application_output_count_v1(application);
  outputs.reserve(output_count);
  for (std::size_t index = 0; index < output_count; ++index) {
    plainroot_toolkit_output_v1 output{};
    output.struct_size = sizeof(output);
    if (plainroot_toolkit_application_get_output_v1(application, index,
                                                   &output) !=
        PLAINROOT_TOOLKIT_RESULT_OK) {
      log(PLAINROOT_LOG_LEVEL_WARN, "display",
          "skipping an output whose metadata could not be read");
      continue;
    }
    plainroot::appearance::DisplayTarget target{};
    target.output_id = output.output_id;
    target.x = output.x;
    target.y = output.y;
    target.width = output.width_logical;
    target.height = output.height_logical;
    target.scale = output.scale;
    target.stable_name = output.name;
    const char* output_name = output.name[0] != '\0'
        ? output.name
        : output.description[0] != '\0' ? output.description : nullptr;
    target.label = output_name == nullptr
        ? format(trf("Display %u"), static_cast<unsigned>(index + 1))
        : output_name;
    if (target.width > 0 && target.height > 0)
      target.label += " · " + std::to_string(target.width) + "×" +
                      std::to_string(target.height);
    outputs.push_back(std::move(target));
  }
  if (!outputs.empty()) {
    std::size_t default_index = 0;
    bool found_saved_output = false;
    if (has_preferred_output) {
      for (std::size_t index = 0; index < outputs.size(); ++index) {
        if (outputs[index].stable_name == preferred_output.data()) {
          default_index = index;
          found_saved_output = true;
          break;
        }
      }
    }
    if (!found_saved_output) {
      bool found_origin_output = false;
      for (std::size_t index = 0; index < outputs.size(); ++index) {
        if (outputs[index].x == 0 && outputs[index].y == 0) {
          default_index = index;
          found_origin_output = true;
          break;
        }
      }
      if (!found_origin_output)
        log(PLAINROOT_LOG_LEVEL_WARN, "display",
            "no output is positioned at the desktop origin; using the first reported output as default");
      if (has_preferred_output)
        log(PLAINROOT_LOG_LEVEL_WARN, "display",
            "saved default monitor is disconnected; using the compositor output fallback");
    }
    outputs[default_index].is_default = true;
    log(PLAINROOT_LOG_LEVEL_DEBUG, "display",
        "selected default generation target " + outputs[default_index].label);
  } else {
    log(PLAINROOT_LOG_LEVEL_WARN, "display",
        "no monitor outputs were reported by the Wayland compositor");
  }

  plainroot::appearance::AppearanceUi ui;
  auto wallpapers = plainroot::appearance::discover_wallpapers();
  if (settings_client != nullptr) {
    for (const auto& output : outputs) {
      if (output.stable_name.empty()) continue;
      std::array<char, 4096> assigned_wallpaper{};
      std::array<char, 512> settings_error{};
      const auto result = plainroot_settings_client_get_wallpaper_for_output_v1(
          settings_client, output.stable_name.c_str(), assigned_wallpaper.data(),
          assigned_wallpaper.size(), settings_error.data(),
          settings_error.size());
      if (result != PLAINROOT_SETTINGS_RESULT_OK) {
        if (output.is_default)
          log(PLAINROOT_LOG_LEVEL_WARN, "wallpaper",
              "unable to read the default monitor wallpaper assignment");
        continue;
      }
      if (assigned_wallpaper[0] == '\0') continue;
      if (plainroot::appearance::include_assigned_wallpaper(
              &wallpapers, assigned_wallpaper.data(), output.is_default)) {
        log(PLAINROOT_LOG_LEVEL_DEBUG, "wallpaper",
            std::string(output.is_default ? "using the default monitor's assigned wallpaper: "
                                          : "added an assigned monitor wallpaper: ") +
                assigned_wallpaper.data());
      } else if (output.is_default) {
        log(PLAINROOT_LOG_LEVEL_WARN, "wallpaper",
            "the default monitor wallpaper is unavailable or has an unsupported image format");
      }
    }
  }
  log(PLAINROOT_LOG_LEVEL_DEBUG, "wallpaper",
      "available " + std::to_string(wallpapers.size()) + " wallpaper images");
  if (!ui.initialize(font_path, plainroot_i18n_language_tag_v1(),
                     std::move(wallpapers), std::move(outputs),
                     has_initial_theme_selection ? &initial_theme_selection
                                                 : nullptr,
                     &error)) {
    log(PLAINROOT_LOG_LEVEL_ERROR, "startup", error);
    plainroot_toolkit_application_destroy(application);
    plainroot_settings_client_destroy(settings_client);
    return 1;
  }
  plainroot::appearance::WallpaperLoader wallpaper_loader(application, &ui);
  ui.set_apply_request([&ui] {
    if (ui.selection().source ==
            plainroot::appearance::PaletteSource::wallpaper &&
        !ui.selected_wallpaper_palette_ready()) {
      ui.set_apply_status(
          tr("Choose a wallpaper matching the selected theme before applying."));
      return;
    }
    const auto* selected_target = ui.selected_output();
    if (selected_target == nullptr &&
        ui.selection().source == plainroot::appearance::PaletteSource::wallpaper) {
      ui.set_apply_status(tr("No monitor is available."));
      return;
    }
    const plainroot::appearance::DisplayTarget no_target{};
    const auto& target = selected_target == nullptr ? no_target
                                                     : *selected_target;
    std::string wallpaper_path;
    if (ui.selection().source == plainroot::appearance::PaletteSource::wallpaper) {
      const auto* wallpaper = ui.wallpaper(ui.selected_wallpaper());
      if (wallpaper != nullptr) wallpaper_path = wallpaper->path.string();
    }
    std::string status;
    const bool applied = plainroot::appearance::apply_appearance(
        ui.selection(), target, wallpaper_path, &status);
    const char* apply_summary = applied ? tr("Appearance applied.")
                                        : tr("Apply failed; see the log.");
    ui.set_apply_status(apply_summary);
    log(applied ? PLAINROOT_LOG_LEVEL_INFO : PLAINROOT_LOG_LEVEL_ERROR,
        "apply", status);
  });
  ui.set_default_output_request([&ui, settings_client] {
    const auto* target = ui.selected_output();
    if (target == nullptr || target->stable_name.empty()) {
      ui.set_default_output_status(
          tr("The selected monitor has no stable output name."));
      return;
    }
    std::array<char, 512> error{};
    const auto result = settings_client == nullptr
        ? PLAINROOT_SETTINGS_RESULT_BUS_ERROR
        : plainroot_settings_client_set_default_output_v1(
              settings_client, target->stable_name.c_str(), error.data(),
              error.size());
    if (result != PLAINROOT_SETTINGS_RESULT_OK) {
      const std::string detail = error[0] == '\0'
          ? tr("settings service is unavailable")
          : error.data();
      ui.set_default_output_status(
          format(trf("Unable to save default monitor: %s"), detail.c_str()));
      return;
    }
    const auto name = target->stable_name;
    ui.mark_default_output(name);
    std::array<char, 4096> assigned_wallpaper{};
    std::array<char, 512> wallpaper_error{};
    const auto wallpaper_result =
        plainroot_settings_client_get_wallpaper_for_output_v1(
            settings_client, name.c_str(), assigned_wallpaper.data(),
            assigned_wallpaper.size(), wallpaper_error.data(),
            wallpaper_error.size());
    if (wallpaper_result == PLAINROOT_SETTINGS_RESULT_OK &&
        assigned_wallpaper[0] != '\0') {
      if (ui.select_wallpaper_path(assigned_wallpaper.data())) {
        ui.set_default_output_status(format(
            trf("Default monitor and palette source saved: %s"),
            target->label.c_str()));
      } else {
        ui.set_default_output_status(tr(
            "Default monitor saved, but its assigned wallpaper could not be loaded."));
      }
    } else if (wallpaper_result == PLAINROOT_SETTINGS_RESULT_OK) {
      ui.set_default_output_status(tr(
          "Default monitor saved; it has no assigned wallpaper. Choose a palette image."));
    } else {
      ui.set_default_output_status(tr(
          "Default monitor saved, but its wallpaper assignment could not be read."));
    }
  });
  ui.set_wallpaper_request([&wallpaper_loader](std::size_t index) {
    wallpaper_loader.request(index);
  });
  RunState run_state{&ui, &wallpaper_loader};

  plainroot_toolkit_window_options_v1 window_options{};
  window_options.struct_size = sizeof(window_options);
  window_options.title = tr("PlainrootDE Appearance");
  window_options.app_id = "org.plainroot.plainroot.appearance";
  window_options.initial_width = 1440;
  window_options.initial_height = 900;
  window_options.minimum_width = 1120;
  window_options.minimum_height = 700;
  window_options.ui_context = ui.context();
  window_options.clear_color[0] = 0.055F;
  window_options.clear_color[1] = 0.065F;
  window_options.clear_color[2] = 0.085F;
  window_options.clear_color[3] = 1.0F;
  plainroot_toolkit_window* window = nullptr;
  if (plainroot_toolkit_window_create_v1(
          application, &window_options, nullptr, nullptr, &window,
          message.data(), message.size()) != PLAINROOT_TOOLKIT_RESULT_OK) {
    log(PLAINROOT_LOG_LEVEL_ERROR, "window", message.data());
    plainroot_toolkit_application_destroy(application);
    plainroot_settings_client_destroy(settings_client);
    return 1;
  }
  if (plainroot_toolkit_navigation_host_attach_window_v1(
          ui.navigation_host(), window) != PLAINROOT_TOOLKIT_RESULT_OK) {
    log(PLAINROOT_LOG_LEVEL_ERROR, "window",
        "unable to attach the appearance navigation host");
    plainroot_toolkit_window_destroy(window);
    plainroot_toolkit_application_destroy(application);
    plainroot_settings_client_destroy(settings_client);
    return 1;
  }
  if (plainroot_toolkit_window_set_ready_callback_v1(
          window, window_ready, &run_state) != PLAINROOT_TOOLKIT_RESULT_OK) {
    log(PLAINROOT_LOG_LEVEL_ERROR, "window",
        "unable to register the window ready callback");
    plainroot_toolkit_window_destroy(window);
    plainroot_toolkit_application_destroy(application);
    plainroot_settings_client_destroy(settings_client);
    return 1;
  }

  const auto result = plainroot_toolkit_application_run_v1(
      application, message.data(), message.size());
  wallpaper_loader.join();
  if (result != PLAINROOT_TOOLKIT_RESULT_OK)
    log(PLAINROOT_LOG_LEVEL_ERROR, "application", message.data());
  else
    log(PLAINROOT_LOG_LEVEL_INFO, "application", "application stopped");
  plainroot_toolkit_window_destroy(window);
  plainroot_toolkit_application_destroy(application);
  plainroot_settings_client_destroy(settings_client);
  return result == PLAINROOT_TOOLKIT_RESULT_OK ? 0 : 1;
}
