#pragma once

#include "appearance_ui.hpp"

#include <lattice/toolkit/toolkit.h>

#include <cstddef>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <string>
#include <vector>

namespace lattice::appearance {

class WallpaperLoader final {
 public:
  WallpaperLoader(lattice_toolkit_application* application,
                  AppearanceUi* ui) noexcept;
  ~WallpaperLoader();
  void set_window(lattice_toolkit_window* window) noexcept { window_ = window; }
  void request(std::size_t index);
  void join();

 private:
  struct LoadedImage;
  struct Request {
    std::size_t index;
    std::string path;
    PaletteStrategy strategy;
  };
  static void complete(void* user_data);
  static void destroy_result(void* user_data);
  void worker_loop();
  std::unique_ptr<LoadedImage> load(const Request& request);
  void apply(LoadedImage& result);

  lattice_toolkit_application* application_ = nullptr;
  lattice_toolkit_window* window_ = nullptr;
  AppearanceUi* ui_ = nullptr;
  lattice_render_image_id preview_image_ = 0;
  std::mutex mutex_;
  std::condition_variable ready_;
  std::optional<Request> pending_;
  std::thread worker_;
  bool stopping_ = false;
};

}  // namespace lattice::appearance
