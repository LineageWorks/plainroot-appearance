#include "appearance_ui.hpp"
#include "appearance_apply.hpp"
#include "i18n.hpp"
#include "theme_model.hpp"
#include "wallpaper_loader.hpp"
#include "wallpaper_command.hpp"

#include <plainroot/core/log.hpp>
#include <plainroot/core/filesystem.hpp>
#include <plainroot/audio/audio.h>
#include <plainroot/i18n/i18n.h>
#include <plainroot/settings/client.h>
#include <plainroot/toolkit/toolkit.h>

#include <jansson.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <memory>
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

struct SettingsRefreshState {
  plainroot::appearance::AppearanceUi* ui = nullptr;
  plainroot_settings_client* client = nullptr;
  std::function<void(const std::string&, bool)> load_wallpaper_state;
  std::function<void()> load_visualizer_state;
};

class LoggingLifetime final {
 public:
  ~LoggingLifetime() { plainroot::core::logging::shutdown(); }
};

void log(plainroot_log_level_v1 level, std::string_view component,
         std::string_view message) {
  (void)plainroot::core::logging::write(level, component, message);
}

void wallpaper_state_changed(void* user_data, const char* output_name,
                             uint64_t revision) {
  auto* refresh = static_cast<SettingsRefreshState*>(user_data);
  if (refresh == nullptr || refresh->ui == nullptr || output_name == nullptr)
    return;
  const auto* selected_output = refresh->ui->selected_output();
  if (selected_output == nullptr || selected_output->stable_name != output_name ||
      revision <= refresh->ui->wallpaper_state_snapshot().revision)
    return;
  if (refresh->ui->wallpaper_preferences_have_unapplied_changes()) {
    refresh->ui->set_wallpaper_state_status(
        tr("Wallpaper settings changed elsewhere. Select this monitor again to reload."));
    refresh->ui->set_wallpaper_assignment_status(
        tr("Wallpaper settings changed elsewhere. Select this monitor again to reload."));
    return;
  }
  if (refresh->load_wallpaper_state)
    refresh->load_wallpaper_state(output_name, true);
}

void visualizer_state_changed(void* user_data, uint64_t revision) {
  auto* refresh = static_cast<SettingsRefreshState*>(user_data);
  if (refresh == nullptr || refresh->ui == nullptr ||
      revision <= refresh->ui->visualizer_preferences_snapshot().state.revision)
    return;
  if (refresh->ui->visualizer_preferences_have_unapplied_changes()) {
    refresh->ui->set_visualizer_state_status(
        tr("Visualizer preferences changed elsewhere. Reopen Appearance to load the latest values."));
    return;
  }
  if (refresh->load_visualizer_state) refresh->load_visualizer_state();
}

bool json_number(const json_t* node, double* output) {
  if (!json_is_number(node) || output == nullptr) return false;
  *output = json_number_value(node);
  return std::isfinite(*output);
}

struct JsonDeleter {
  void operator()(json_t* value) const noexcept { json_decref(value); }
};

using JsonOwner = std::unique_ptr<json_t, JsonDeleter>;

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
  json_error_t parse_error{};
  JsonOwner root(
      json_loadb(contents.data(), contents.size(), JSON_REJECT_DUPLICATES,
                 &parse_error));
  if (!root || !json_is_object(root.get())) return true;
  const json_t* palette = json_object_get(root.get(), "source_palette");
  if (!json_is_array(palette)) return true;
  const auto count = std::min<std::size_t>(
      json_array_size(palette), plainroot::appearance::wallpaper_palette_limit);
  for (std::size_t index = 0; index < count; ++index) {
    const json_t* swatch = json_array_get(palette, index);
    if (!json_is_object(swatch)) break;
    const json_t* rgb = json_object_get(swatch, "rgb");
    double weight = 0.0;
    if (!json_is_array(rgb) || json_array_size(rgb) != 3 ||
        !json_number(json_object_get(swatch, "weight"), &weight) ||
        weight < 0.0 || weight > 1.0)
      break;
    auto& output = selection->wallpaper_palette[index];
    bool valid = true;
    for (std::size_t channel = 0; channel < 3; ++channel) {
      double value = 0.0;
      if (!json_number(json_array_get(rgb, channel), &value) ||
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
  plainroot::appearance::VisualizerPreferences visualizer_preferences{};
  std::vector<plainroot::appearance::AudioSourceChoice> audio_sources;
  visualizer_preferences.state.struct_size =
      sizeof(visualizer_preferences.state);
  visualizer_preferences.state.update_mask =
      PLAINROOT_SETTINGS_VISUALIZER_FIELD_ALL;
  std::array<char, 4096> visualizer_output{};
  std::array<char, 4096> visualizer_source_node{};
  std::array<char, 64> visualizer_accent{};
  std::array<char, 512> visualizer_error{};
  const auto visualizer_result = settings_client == nullptr
      ? PLAINROOT_SETTINGS_RESULT_SERVICE_UNAVAILABLE
      : plainroot_settings_client_get_visualizer_state_v1(
            settings_client, &visualizer_preferences.state,
            visualizer_output.data(), visualizer_output.size(),
            visualizer_source_node.data(), visualizer_source_node.size(),
            visualizer_accent.data(), visualizer_accent.size(),
            visualizer_error.data(), visualizer_error.size());
  if (visualizer_result == PLAINROOT_SETTINGS_RESULT_OK) {
    visualizer_preferences.output_name = visualizer_output.data();
    visualizer_preferences.source_node_name = visualizer_source_node.data();
    visualizer_preferences.accent_color = visualizer_accent.data();
    visualizer_preferences.available = true;
  } else {
    log(PLAINROOT_LOG_LEVEL_WARN, "visualizer",
        "unable to load saved visualizer preferences" +
            (visualizer_error[0] == '\0'
                 ? std::string{}
                 : ": " + std::string(visualizer_error.data())));
  }
  plainroot_audio_source_list* discovered_sources = nullptr;
  visualizer_error.fill('\0');
  if (plainroot_audio_source_list_discover_v1(
          &discovered_sources, visualizer_error.data(),
          static_cast<uint32_t>(visualizer_error.size())) ==
      PLAINROOT_AUDIO_RESULT_OK) {
    const auto count =
        plainroot_audio_source_list_count_v1(discovered_sources);
    audio_sources.reserve(count);
    for (uint32_t index = 0; index < count; ++index) {
      plainroot_audio_source_info_v1 source{};
      source.struct_size = sizeof(source);
      if (plainroot_audio_source_list_get_v1(discovered_sources, index,
                                             &source) !=
              PLAINROOT_AUDIO_RESULT_OK ||
          source.node_name == nullptr || source.display_name == nullptr)
        continue;
      uint32_t settings_source_kind = 0;
      switch (source.kind) {
        case PLAINROOT_AUDIO_SOURCE_INPUT_NODE:
          settings_source_kind =
              PLAINROOT_SETTINGS_VISUALIZER_SOURCE_INPUT_NODE;
          break;
        case PLAINROOT_AUDIO_SOURCE_OUTPUT_MONITOR_NODE:
          settings_source_kind =
              PLAINROOT_SETTINGS_VISUALIZER_SOURCE_OUTPUT_MONITOR_NODE;
          break;
        case PLAINROOT_AUDIO_SOURCE_DEFAULT_OUTPUT_MONITOR:
        default:
          continue;
      }
      audio_sources.push_back({settings_source_kind, source.node_name,
                               source.display_name});
    }
    plainroot_audio_source_list_destroy_v1(discovered_sources);
  } else {
    log(PLAINROOT_LOG_LEVEL_WARN, "visualizer",
        "unable to discover PipeWire sources" +
            (visualizer_error[0] == '\0'
                 ? std::string{}
                 : ": " + std::string(visualizer_error.data())));
  }
  if (!ui.initialize(font_path, plainroot_i18n_language_tag_v1(),
                     std::move(wallpapers), std::move(outputs),
                     has_initial_theme_selection ? &initial_theme_selection
                                                 : nullptr,
                     std::move(visualizer_preferences),
                     std::move(audio_sources),
                     &error)) {
    log(PLAINROOT_LOG_LEVEL_ERROR, "startup", error);
    plainroot_toolkit_application_destroy(application);
    plainroot_settings_client_destroy(settings_client);
    return 1;
  }
  plainroot::appearance::WallpaperLoader wallpaper_loader(application, &ui);
  ui.set_visualizer_state_save_request([&ui, settings_client] {
    if (!ui.visualizer_preferences_ready()) {
      ui.set_visualizer_state_status(
          tr("Visualizer preferences are unavailable."));
      return;
    }
    plainroot::appearance::VisualizerPreferences preferences{};
    if (!ui.visualizer_preferences_for_save(&preferences)) {
      ui.set_visualizer_state_status(
          tr("Unable to read the visualizer controls."));
      return;
    }
    uint64_t new_revision = 0;
    std::array<char, 512> settings_error{};
    const auto result = settings_client == nullptr
        ? PLAINROOT_SETTINGS_RESULT_SERVICE_UNAVAILABLE
        : plainroot_settings_client_apply_visualizer_state_v1(
              settings_client, &preferences.state,
              preferences.output_name.c_str(),
              preferences.source_node_name.c_str(),
              preferences.accent_color.c_str(), &new_revision,
              settings_error.data(), settings_error.size());
    if (result == PLAINROOT_SETTINGS_RESULT_OK) {
      ui.mark_visualizer_preferences_saved(preferences, new_revision);
      ui.set_visualizer_state_status(
          tr("Visualizer preferences saved. The overlay is not running yet."));
      log(PLAINROOT_LOG_LEVEL_INFO, "visualizer",
          "saved preferences for the separately managed visualizer overlay");
      return;
    }
    log(PLAINROOT_LOG_LEVEL_WARN, "visualizer",
        "unable to save visualizer preferences" +
            (settings_error[0] == '\0'
                 ? std::string{}
                 : ": " + std::string(settings_error.data())));
    ui.set_visualizer_state_status(
        result == PLAINROOT_SETTINGS_RESULT_CONFLICT
            ? tr("Visualizer preferences changed elsewhere. Reopen Appearance to load the latest values.")
            : tr("Unable to save visualizer preferences; see the log."));
  });
  const auto load_wallpaper_state =
      [&ui, settings_client](const std::string& output_name,
                             bool update_controls = true) {
        if (settings_client == nullptr || output_name.empty()) {
          ui.set_wallpaper_state_unavailable(
              tr("Wallpaper settings are unavailable for this monitor."));
          return;
        }
        plainroot_settings_wallpaper_state_v1 state{};
        state.struct_size = sizeof(state);
        std::array<char, 4096> image_path{};
        std::array<char, 64> solid_color{};
        std::array<char, 512> settings_error{};
        const auto result = plainroot_settings_client_get_wallpaper_state_v1(
            settings_client, output_name.c_str(), &state, image_path.data(),
            image_path.size(), solid_color.data(), solid_color.size(),
            settings_error.data(), settings_error.size());
        if (result != PLAINROOT_SETTINGS_RESULT_OK) {
          log(PLAINROOT_LOG_LEVEL_WARN, "wallpaper",
              "unable to read typed wallpaper settings for " + output_name +
                  (settings_error[0] == '\0'
                       ? std::string{}
                       : ": " + std::string(settings_error.data())));
          ui.set_wallpaper_state_unavailable(
              tr("Unable to load wallpaper settings for this monitor."));
          return;
        }
        ui.set_wallpaper_state(state, image_path.data(), solid_color.data(),
                               update_controls);
      };
  ui.set_wallpaper_state_request(
      [&load_wallpaper_state](const std::string& output_name) {
        load_wallpaper_state(output_name);
      });
  if (const auto* target = ui.selected_output(); target != nullptr)
    load_wallpaper_state(target->stable_name);

  const auto load_visualizer_state = [&ui, settings_client] {
    if (settings_client == nullptr) {
      ui.set_visualizer_state_status(
          tr("Visualizer preferences are unavailable."));
      return;
    }
    plainroot::appearance::VisualizerPreferences preferences{};
    preferences.state.struct_size = sizeof(preferences.state);
    preferences.state.update_mask = PLAINROOT_SETTINGS_VISUALIZER_FIELD_ALL;
    std::array<char, 4096> output_name{};
    std::array<char, 4096> source_node_name{};
    std::array<char, 64> accent_color{};
    std::array<char, 512> settings_error{};
    const auto result = plainroot_settings_client_get_visualizer_state_v1(
        settings_client, &preferences.state, output_name.data(),
        output_name.size(), source_node_name.data(), source_node_name.size(),
        accent_color.data(), accent_color.size(), settings_error.data(),
        settings_error.size());
    if (result != PLAINROOT_SETTINGS_RESULT_OK) {
      log(PLAINROOT_LOG_LEVEL_WARN, "visualizer",
          "unable to refresh saved visualizer preferences" +
              (settings_error[0] == '\0'
                   ? std::string{}
                   : ": " + std::string(settings_error.data())));
      ui.set_visualizer_state_status(
          tr("Unable to refresh visualizer preferences; see the log."));
      return;
    }
    preferences.output_name = output_name.data();
    preferences.source_node_name = source_node_name.data();
    preferences.accent_color = accent_color.data();
    preferences.available = true;
    std::string refresh_error;
    if (!ui.set_visualizer_preferences(preferences, true, &refresh_error)) {
      log(PLAINROOT_LOG_LEVEL_WARN, "visualizer",
          "unable to update visualizer controls" +
              (refresh_error.empty() ? std::string{}
                                     : ": " + refresh_error));
      ui.set_visualizer_state_status(
          tr("Unable to refresh visualizer preferences; see the log."));
      return;
    }
    ui.set_visualizer_state_status(tr("Visualizer preferences loaded."));
  };

  SettingsRefreshState settings_refresh{
      &ui, settings_client, load_wallpaper_state, load_visualizer_state};
  if (settings_client != nullptr) {
    const auto wallpaper_subscription =
        plainroot_settings_client_subscribe_wallpaper_state_changes_v1(
            settings_client, wallpaper_state_changed, &settings_refresh);
    if (wallpaper_subscription != PLAINROOT_SETTINGS_RESULT_OK)
      log(PLAINROOT_LOG_LEVEL_WARN, "wallpaper",
          "unable to subscribe to wallpaper preference changes");
    const auto visualizer_subscription =
        plainroot_settings_client_subscribe_visualizer_state_changes_v1(
            settings_client, visualizer_state_changed, &settings_refresh);
    if (visualizer_subscription != PLAINROOT_SETTINGS_RESULT_OK)
      log(PLAINROOT_LOG_LEVEL_WARN, "visualizer",
          "unable to subscribe to visualizer preference changes");

    if (const auto* target = ui.selected_output(); target != nullptr)
      load_wallpaper_state(target->stable_name);
    load_visualizer_state();
  }

  ui.set_wallpaper_state_save_request([&ui, settings_client] {
    if (!ui.wallpaper_state_ready()) {
      ui.set_wallpaper_state_status(
          tr("Unable to load wallpaper settings for this monitor."));
      return;
    }
    const auto* target = ui.selected_output();
    if (target == nullptr || target->stable_name.empty()) {
      ui.set_wallpaper_state_status(
          tr("The selected monitor has no stable output name."));
      return;
    }
    const auto state = ui.wallpaper_state_for_save();
    uint64_t new_revision = 0;
    std::array<char, 512> settings_error{};
    const auto result = settings_client == nullptr
        ? PLAINROOT_SETTINGS_RESULT_SERVICE_UNAVAILABLE
        : plainroot_settings_client_apply_wallpaper_state_v1(
              settings_client, target->stable_name.c_str(), &state,
              ui.wallpaper_state_image_path().c_str(),
              ui.wallpaper_state_solid_color().c_str(), &new_revision,
              settings_error.data(), settings_error.size());
    if (result == PLAINROOT_SETTINGS_RESULT_OK) {
      auto updated = state;
      updated.revision = new_revision;
      ui.set_wallpaper_state(updated, ui.wallpaper_state_image_path(),
                             ui.wallpaper_state_solid_color(), false);
      ui.set_wallpaper_state_status(tr("Wallpaper effects saved."));
      log(PLAINROOT_LOG_LEVEL_INFO, "wallpaper",
          "saved audio-reactive wallpaper settings for " +
              target->stable_name);
      return;
    }
    log(PLAINROOT_LOG_LEVEL_WARN, "wallpaper",
        "unable to save wallpaper settings" +
            (settings_error[0] == '\0'
                 ? std::string{}
                 : ": " + std::string(settings_error.data())));
    ui.set_wallpaper_state_status(
        result == PLAINROOT_SETTINGS_RESULT_CONFLICT
            ? tr("Wallpaper settings changed elsewhere. Select this monitor again to reload.")
            : tr("Unable to save wallpaper settings; see the log."));
  });
  ui.set_wallpaper_assignment_apply_request([&ui, settings_client] {
    if (!ui.wallpaper_state_ready()) {
      ui.set_wallpaper_assignment_status(
          tr("Unable to load wallpaper settings for this monitor."));
      return;
    }
    const auto* target = ui.selected_output();
    if (target == nullptr || target->stable_name.empty()) {
      ui.set_wallpaper_assignment_status(
          tr("The selected monitor has no stable output name."));
      return;
    }
    plainroot::appearance::WallpaperAssignmentPreview preview{};
    std::string validation_error;
    if (!ui.wallpaper_assignment_for_apply(&preview, &validation_error)) {
      ui.set_wallpaper_assignment_status(validation_error);
      return;
    }
    if (!preview.changed) {
      ui.set_wallpaper_assignment_status(
          tr("No wallpaper assignment changes to apply."));
      return;
    }

    auto state = ui.wallpaper_state_snapshot();
    state.assignment_kind = preview.assignment_kind;
    uint64_t new_revision = 0;
    std::array<char, 512> settings_error{};
    const auto result = settings_client == nullptr
        ? PLAINROOT_SETTINGS_RESULT_SERVICE_UNAVAILABLE
        : plainroot_settings_client_apply_wallpaper_state_v1(
              settings_client, target->stable_name.c_str(), &state,
              preview.image_path.c_str(), preview.solid_color.c_str(),
              &new_revision, settings_error.data(), settings_error.size());
    if (result == PLAINROOT_SETTINGS_RESULT_OK) {
      state.revision = new_revision;
      ui.mark_wallpaper_assignment_saved(
          state, std::move(preview.image_path),
          std::move(preview.solid_color));
      log(PLAINROOT_LOG_LEVEL_INFO, "wallpaper",
          "saved wallpaper assignment for " + target->stable_name);
      return;
    }

    log(PLAINROOT_LOG_LEVEL_WARN, "wallpaper",
        "unable to save wallpaper assignment" +
            (settings_error[0] == '\0'
                 ? std::string{}
                 : ": " + std::string(settings_error.data())));
    ui.set_wallpaper_assignment_status(
        result == PLAINROOT_SETTINGS_RESULT_CONFLICT
            ? tr("Wallpaper assignment changed elsewhere. Select this monitor again to reload.")
            : tr("Unable to save wallpaper assignment; see the log."));
  });
  ui.set_apply_request([&ui, &load_wallpaper_state] {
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
    if (applied && selected_target != nullptr)
      load_wallpaper_state(selected_target->stable_name, false);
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
