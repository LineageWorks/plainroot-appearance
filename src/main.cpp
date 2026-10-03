#include "appearance_ui.hpp"
#include "wallpaper_loader.hpp"

#include <lattice/core/log.hpp>
#include <lattice/toolkit/toolkit.h>

#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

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
  lattice::appearance::AppearanceUi ui;
  auto wallpapers = lattice::appearance::discover_wallpapers();
  log(LATTICE_LOG_LEVEL_DEBUG, "wallpaper",
      "discovered " + std::to_string(wallpapers.size()) + " image files");
  if (!ui.initialize(font_path, std::move(wallpapers), &error)) {
    log(LATTICE_LOG_LEVEL_ERROR, "startup", error);
    return 1;
  }

  std::array<char, 512> message{};
  lattice_toolkit_application_options_v1 application_options{};
  application_options.struct_size = sizeof(application_options);
  auto* application = lattice_toolkit_application_create_v1(
      &application_options, message.data(), message.size());
  if (application == nullptr) {
    log(LATTICE_LOG_LEVEL_ERROR, "application", message.data());
    return 1;
  }
  lattice::appearance::WallpaperLoader wallpaper_loader(application, &ui);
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
    return 1;
  }
  if (lattice_toolkit_window_set_ready_callback_v1(
          window, window_ready, &run_state) != LATTICE_TOOLKIT_RESULT_OK) {
    log(LATTICE_LOG_LEVEL_ERROR, "window",
        "unable to register the window ready callback");
    lattice_toolkit_window_destroy(window);
    lattice_toolkit_application_destroy(application);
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
  return result == LATTICE_TOOLKIT_RESULT_OK ? 0 : 1;
}
