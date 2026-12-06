#pragma once

#include "appearance_ui.hpp"

#include <plainroot/toolkit/toolkit.h>

#include <cstddef>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <string>
#include <vector>

namespace plainroot::appearance {

class WallpaperLoader final {
 public:
  WallpaperLoader(plainroot_toolkit_application* application,
                  AppearanceUi* ui) noexcept;
  ~WallpaperLoader();
  void set_window(plainroot_toolkit_window* window);
  void request(std::size_t index);
  void request_thumbnail(std::size_t index) noexcept;
  void join();

 private:
  struct LoadedImage;
  struct Request {
    std::size_t index;
    std::string path;
    PaletteStrategy strategy = PaletteStrategy::balanced;
    uint64_t preview_revision = 0;
    uint64_t window_generation = 0;
    bool thumbnail = false;
  };
  static void complete(void* user_data);
  static void destroy_result(void* user_data);
  void worker_loop();
  std::unique_ptr<LoadedImage> load(const Request& request);
  void apply(LoadedImage& result);

  plainroot_toolkit_application* application_ = nullptr;
  plainroot_toolkit_window* window_ = nullptr;
  AppearanceUi* ui_ = nullptr;
  plainroot_render_image_id preview_image_ = 0;
  std::mutex mutex_;
  std::condition_variable ready_;
  std::optional<Request> pending_;
  std::deque<Request> thumbnails_;
  uint64_t preview_revision_ = 0;
  uint64_t window_generation_ = 0;
  std::thread worker_;
  bool stopping_ = false;
};

}  // namespace plainroot::appearance
