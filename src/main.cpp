#include "appearance_ui.hpp"
#include "appearance_apply.hpp"
#include "wallpaper_loader.hpp"

#include <lattice/core/log.hpp>
#include <lattice/settings/client.h>
#include <lattice/toolkit/toolkit.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

struct RunState {
  lattice::appearance::AppearanceUi* ui;
  lattice::appearance::WallpaperLoader* loader;
};

class LoggingLifetime final {
 public:
  ~LoggingLifetime() { lattice::core::logging::shutdown(); }
};

void log(lattice_log_level_v1 level, std::string_view component,
         std::string_view message) {
  (void)lattice::core::logging::write(level, component, message);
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
      std::puts("Usage: lattice-appearance [--debug] [FONT_PATH]");
      return ArgumentResult::help;
    } else if (argument.starts_with("--") || has_font_path) {
      std::fprintf(stderr,
                   "Usage: lattice-appearance [--debug] [FONT_PATH]\n");
      return ArgumentResult::invalid;
    } else {
      *font_path = argument;
      has_font_path = true;
    }
  }
  return ArgumentResult::ok;
}

void window_ready(void* user_data, lattice_toolkit_window* window) {
  auto& state = *static_cast<RunState*>(user_data);
  state.loader->set_window(window);
  log(LATTICE_LOG_LEVEL_DEBUG, "window",
      "window is ready; requesting the initial wallpaper preview");
  state.ui->request_selected_wallpaper();
}

}  // namespace

int main(int argc, char** argv) {
  bool debug = false;
  std::string font_path = "/usr/share/fonts/TTF/DejaVuSans.ttf";
  const auto arguments = parse_arguments(argc, argv, &debug, &font_path);
  if (arguments != ArgumentResult::ok)
    return arguments == ArgumentResult::help ? 0 : 2;

  std::string logging_error;
  const auto minimum_level =
      debug ? LATTICE_LOG_LEVEL_DEBUG : LATTICE_LOG_LEVEL_INFO;
  if (lattice::core::logging::configure(
          {"lattice-appearance", minimum_level}, &logging_error) !=
      LATTICE_LOG_RESULT_OK) {
    std::fprintf(stderr, "lattice-appearance: unable to configure logging: %s\n",
                 logging_error.c_str());
    return 1;
  }
  LoggingLifetime logging_lifetime;
  log(LATTICE_LOG_LEVEL_INFO, "startup", "starting appearance application");
  if (debug)
    log(LATTICE_LOG_LEVEL_DEBUG, "startup", "debug logging enabled");

  std::string error;
  std::array<char, 512> message{};
  lattice_toolkit_application_options_v1 application_options{};
  application_options.struct_size = sizeof(application_options);
  auto* application = lattice_toolkit_application_create_v1(
      &application_options, message.data(), message.size());
  if (application == nullptr) {
    log(LATTICE_LOG_LEVEL_ERROR, "application", message.data());
    return 1;
  }

  auto* settings_client = lattice_settings_client_create_v1(
      message.data(), message.size());
  std::array<char, 256> preferred_output{};
  bool has_preferred_output = false;
  const auto default_output_result = settings_client == nullptr
      ? LATTICE_SETTINGS_RESULT_BUS_ERROR
      : lattice_settings_client_get_default_output_v1(
            settings_client, preferred_output.data(), preferred_output.size(),
            message.data(), message.size());
  if (default_output_result == LATTICE_SETTINGS_RESULT_OK) {
    has_preferred_output = preferred_output[0] != '\0';
  } else {
    log(LATTICE_LOG_LEVEL_WARN, "settings",
        "unable to read the saved default monitor; using the compositor output fallback");
  }

  std::vector<lattice::appearance::DisplayTarget> outputs;
  const auto output_count =
      lattice_toolkit_application_output_count_v1(application);
  outputs.reserve(output_count);
  for (std::size_t index = 0; index < output_count; ++index) {
    lattice_toolkit_output_v1 output{};
    output.struct_size = sizeof(output);
    if (lattice_toolkit_application_get_output_v1(application, index,
                                                   &output) !=
        LATTICE_TOOLKIT_RESULT_OK) {
      log(LATTICE_LOG_LEVEL_WARN, "display",
          "skipping an output whose metadata could not be read");
      continue;
    }
    lattice::appearance::DisplayTarget target{};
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
        ? "Display " + std::to_string(index + 1)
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
        log(LATTICE_LOG_LEVEL_WARN, "display",
            "no output is positioned at the desktop origin; using the first reported output as default");
      if (has_preferred_output)
        log(LATTICE_LOG_LEVEL_WARN, "display",
            "saved default monitor is disconnected; using the compositor output fallback");
    }
    outputs[default_index].is_default = true;
    log(LATTICE_LOG_LEVEL_DEBUG, "display",
        "selected default generation target " + outputs[default_index].label);
  } else {
    log(LATTICE_LOG_LEVEL_WARN, "display",
        "no monitor outputs were reported by the Wayland compositor");
  }

  lattice::appearance::AppearanceUi ui;
  auto wallpapers = lattice::appearance::discover_wallpapers();
  if (settings_client != nullptr) {
    for (const auto& output : outputs) {
      if (output.stable_name.empty()) continue;
      std::array<char, 4096> assigned_wallpaper{};
      std::array<char, 512> settings_error{};
      const auto result = lattice_settings_client_get_wallpaper_for_output_v1(
          settings_client, output.stable_name.c_str(), assigned_wallpaper.data(),
          assigned_wallpaper.size(), settings_error.data(),
          settings_error.size());
      if (result != LATTICE_SETTINGS_RESULT_OK) {
        if (output.is_default)
          log(LATTICE_LOG_LEVEL_WARN, "wallpaper",
              "unable to read the default monitor wallpaper assignment");
        continue;
      }
      if (assigned_wallpaper[0] == '\0') continue;
      if (lattice::appearance::include_assigned_wallpaper(
              &wallpapers, assigned_wallpaper.data(), output.is_default)) {
        log(LATTICE_LOG_LEVEL_INFO, "wallpaper",
            std::string(output.is_default ? "using the default monitor's assigned wallpaper: "
                                          : "added an assigned monitor wallpaper: ") +
                assigned_wallpaper.data());
      } else if (output.is_default) {
        log(LATTICE_LOG_LEVEL_WARN, "wallpaper",
            "the default monitor wallpaper is unavailable or has an unsupported image format");
      }
    }
  }
  log(LATTICE_LOG_LEVEL_DEBUG, "wallpaper",
      "available " + std::to_string(wallpapers.size()) + " wallpaper images");
  if (!ui.initialize(font_path, std::move(wallpapers), std::move(outputs),
                     &error)) {
    log(LATTICE_LOG_LEVEL_ERROR, "startup", error);
    lattice_toolkit_application_destroy(application);
    lattice_settings_client_destroy(settings_client);
    return 1;
  }
  lattice::appearance::WallpaperLoader wallpaper_loader(application, &ui);
  ui.set_apply_request([&ui] {
    const auto* selected_target = ui.selected_output();
    if (selected_target == nullptr &&
        ui.selection().source == lattice::appearance::PaletteSource::wallpaper) {
      ui.set_apply_status("No monitor is available as an apply target.");
      return;
    }
    const lattice::appearance::DisplayTarget no_target{};
    const auto& target = selected_target == nullptr ? no_target
                                                     : *selected_target;
    std::string wallpaper_path;
    if (ui.selection().source == lattice::appearance::PaletteSource::wallpaper) {
      const auto* wallpaper = ui.wallpaper(ui.selected_wallpaper());
      if (wallpaper != nullptr) wallpaper_path = wallpaper->path.string();
    }
    std::string status;
    const bool applied = lattice::appearance::apply_appearance(
        ui.selection(), target, wallpaper_path, &status);
    ui.set_apply_status(status);
    log(applied ? LATTICE_LOG_LEVEL_INFO : LATTICE_LOG_LEVEL_ERROR,
        "apply", status);
  });
  ui.set_default_output_request([&ui, settings_client] {
    const auto* target = ui.selected_output();
    if (target == nullptr || target->stable_name.empty()) {
      ui.set_default_output_status(
          "The selected monitor has no stable output name.");
      return;
    }
    std::array<char, 512> error{};
    const auto result = settings_client == nullptr
        ? LATTICE_SETTINGS_RESULT_BUS_ERROR
        : lattice_settings_client_set_default_output_v1(
              settings_client, target->stable_name.c_str(), error.data(),
              error.size());
    if (result != LATTICE_SETTINGS_RESULT_OK) {
      const std::string detail = error[0] == '\0'
          ? "settings service is unavailable"
          : error.data();
      ui.set_default_output_status("Unable to save default monitor: " + detail);
      return;
    }
    const auto name = target->stable_name;
    ui.mark_default_output(name);
    std::array<char, 4096> assigned_wallpaper{};
    std::array<char, 512> wallpaper_error{};
    const auto wallpaper_result =
        lattice_settings_client_get_wallpaper_for_output_v1(
            settings_client, name.c_str(), assigned_wallpaper.data(),
            assigned_wallpaper.size(), wallpaper_error.data(),
            wallpaper_error.size());
    if (wallpaper_result == LATTICE_SETTINGS_RESULT_OK &&
        assigned_wallpaper[0] != '\0') {
      if (ui.select_wallpaper_path(assigned_wallpaper.data())) {
        ui.set_default_output_status("Default monitor and palette source saved: " +
                                     target->label);
      } else {
        ui.set_default_output_status(
            "Default monitor saved, but its assigned wallpaper could not be loaded.");
      }
    } else if (wallpaper_result == LATTICE_SETTINGS_RESULT_OK) {
      ui.set_default_output_status(
          "Default monitor saved; it has no assigned wallpaper. Choose a palette image.");
    } else {
      ui.set_default_output_status(
          "Default monitor saved, but its wallpaper assignment could not be read.");
    }
  });
  ui.set_wallpaper_request([&wallpaper_loader](std::size_t index) {
    wallpaper_loader.request(index);
  });
  RunState run_state{&ui, &wallpaper_loader};

  lattice_toolkit_window_options_v1 window_options{};
  window_options.struct_size = sizeof(window_options);
  window_options.title = "Lattice Appearance";
  window_options.app_id = "org.praxion.lattice.appearance";
  window_options.initial_width = 640;
  window_options.initial_height = 760;
  window_options.minimum_width = 420;
  window_options.minimum_height = 420;
  window_options.ui_context = ui.context();
  window_options.clear_color[0] = 0.055F;
  window_options.clear_color[1] = 0.065F;
  window_options.clear_color[2] = 0.085F;
  window_options.clear_color[3] = 1.0F;
  lattice_toolkit_window* window = nullptr;
  if (lattice_toolkit_window_create_v1(
          application, &window_options, nullptr, nullptr, &window,
          message.data(), message.size()) != LATTICE_TOOLKIT_RESULT_OK) {
    log(LATTICE_LOG_LEVEL_ERROR, "window", message.data());
    lattice_toolkit_application_destroy(application);
    lattice_settings_client_destroy(settings_client);
    return 1;
  }
  if (lattice_toolkit_window_set_ready_callback_v1(
          window, window_ready, &run_state) != LATTICE_TOOLKIT_RESULT_OK) {
    log(LATTICE_LOG_LEVEL_ERROR, "window",
        "unable to register the window ready callback");
    lattice_toolkit_window_destroy(window);
    lattice_toolkit_application_destroy(application);
    lattice_settings_client_destroy(settings_client);
    return 1;
  }

  const auto result = lattice_toolkit_application_run_v1(
      application, message.data(), message.size());
  wallpaper_loader.join();
  if (result != LATTICE_TOOLKIT_RESULT_OK)
    log(LATTICE_LOG_LEVEL_ERROR, "application", message.data());
  else
    log(LATTICE_LOG_LEVEL_INFO, "application", "application stopped");
  lattice_toolkit_window_destroy(window);
  lattice_toolkit_application_destroy(application);
  lattice_settings_client_destroy(settings_client);
  return result == LATTICE_TOOLKIT_RESULT_OK ? 0 : 1;
}
