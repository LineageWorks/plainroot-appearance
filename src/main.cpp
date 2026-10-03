#include "appearance_ui.hpp"
#include "wallpaper_loader.hpp"

#include <lattice/toolkit/toolkit.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>

namespace {

struct RunState {
  lattice::appearance::AppearanceUi* ui;
  lattice::appearance::WallpaperLoader* loader;
};

void window_ready(void* user_data, lattice_toolkit_window* window) {
  auto& state = *static_cast<RunState*>(user_data);
  state.loader->set_window(window);
  state.ui->request_selected_wallpaper();
}

}  // namespace

int main(int argc, char** argv) {
  const std::string font_path =
      argc > 1 ? argv[1] : "/usr/share/fonts/TTF/DejaVuSans.ttf";
  std::string error;
  lattice::appearance::AppearanceUi ui;
  auto wallpapers = lattice::appearance::discover_wallpapers();
  if (!ui.initialize(font_path, std::move(wallpapers), &error)) {
    std::fprintf(stderr, "lattice-appearance: %s\n", error.c_str());
    return 1;
  }

  std::array<char, 512> message{};
  lattice_toolkit_application_options_v1 application_options{};
  application_options.struct_size = sizeof(application_options);
  auto* application = lattice_toolkit_application_create_v1(
      &application_options, message.data(), message.size());
  if (application == nullptr) {
    std::fprintf(stderr, "lattice-appearance: %s\n", message.data());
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
    std::fprintf(stderr, "lattice-appearance: %s\n", message.data());
    lattice_toolkit_application_destroy(application);
    return 1;
  }
  if (lattice_toolkit_window_set_ready_callback_v1(
          window, window_ready, &run_state) != LATTICE_TOOLKIT_RESULT_OK) {
    std::fprintf(stderr,
                 "lattice-appearance: unable to register window ready callback\n");
    lattice_toolkit_window_destroy(window);
    lattice_toolkit_application_destroy(application);
    return 1;
  }

  const auto result = lattice_toolkit_application_run_v1(
      application, message.data(), message.size());
  wallpaper_loader.join();
  if (result != LATTICE_TOOLKIT_RESULT_OK)
    std::fprintf(stderr, "lattice-appearance: %s\n", message.data());
  lattice_toolkit_window_destroy(window);
  lattice_toolkit_application_destroy(application);
  return result == LATTICE_TOOLKIT_RESULT_OK ? 0 : 1;
}
