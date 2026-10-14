#include "appearance_ui.hpp"
#include "appearance_apply.hpp"
#include "i18n.hpp"
#include "wallpaper_loader.hpp"

#include <plainroot/core/log.hpp>
#include <plainroot/i18n/i18n.h>
#include <plainroot/settings/client.h>
#include <plainroot/toolkit/toolkit.h>

#include <array>
#include <cstddef>
#include <cstdio>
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

  std::string font_path = "/usr/share/fonts/TTF/DejaVuSans.ttf";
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
        log(PLAINROOT_LOG_LEVEL_INFO, "wallpaper",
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
                     std::move(wallpapers), std::move(outputs), &error)) {
    log(PLAINROOT_LOG_LEVEL_ERROR, "startup", error);
    plainroot_toolkit_application_destroy(application);
    plainroot_settings_client_destroy(settings_client);
    return 1;
  }
  plainroot::appearance::WallpaperLoader wallpaper_loader(application, &ui);
  ui.set_apply_request([&ui] {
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
  window_options.initial_width = 640;
  window_options.initial_height = 760;
  window_options.minimum_width = 420;
  window_options.minimum_height = 420;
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
