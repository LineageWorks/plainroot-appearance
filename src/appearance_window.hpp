#pragma once

#include <plainroot/toolkit/toolkit.h>
#include <string>

namespace plainroot::appearance {

class AppearanceUi;
class WallpaperLoader;

class AppearanceWindow final {
 public:
  AppearanceWindow(plainroot_toolkit_application* application, AppearanceUi& ui,
                   WallpaperLoader& loader);
  ~AppearanceWindow();
  AppearanceWindow(const AppearanceWindow&) = delete;
  AppearanceWindow& operator=(const AppearanceWindow&) = delete;

  bool initialize(std::string* error);
  void shutdown();

 private:
  bool open(std::string* error);
  void restore();
  void minimize();
  void toggle_window_mode() const;
  void update_actions();

  plainroot_toolkit_application* application_;
  AppearanceUi& ui_;
  WallpaperLoader& loader_;
  plainroot_toolkit_window* window_ = nullptr;
  plainroot_toolkit_tray_item* tray_ = nullptr;
  plainroot_ui_widget* menu_ = nullptr;
  plainroot_ui_widget* minimize_ = nullptr;
  plainroot_ui_widget* window_mode_ = nullptr;
  std::string hyprctl_;
  uint32_t width_ = 1200;
  uint32_t height_ = 900;
};

}  // namespace plainroot::appearance
