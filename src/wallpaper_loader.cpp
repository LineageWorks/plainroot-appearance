#include "wallpaper_loader.hpp"
#include "i18n.hpp"

#include <plainroot/core/log.hpp>
#include <plainroot/image/image.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <utility>

namespace plainroot::appearance {

struct WallpaperLoader::LoadedImage {
  WallpaperLoader* loader = nullptr;
  std::size_t index = 0;
  uint64_t preview_revision = 0;
  uint64_t window_generation = 0;
  bool thumbnail = false;
  uint32_t width = 0;
  uint32_t height = 0;
  std::size_t row_stride = 0;
  std::vector<uint8_t> rgba;
  WallpaperPalette palette;
  std::string error;
};

WallpaperLoader::WallpaperLoader(plainroot_toolkit_application* application,
                                 AppearanceUi* ui) noexcept
    : application_(application), ui_(ui) {}

WallpaperLoader::~WallpaperLoader() { join(); }

void WallpaperLoader::set_window(plainroot_toolkit_window* window) {
  if (window_ == window) return;
  window_ = window;
  ++window_generation_;
  preview_image_ = 0;
  ui_->reset_window_images();
  std::lock_guard lock(mutex_);
  pending_.reset();
  thumbnails_.clear();
}

void WallpaperLoader::request(std::size_t index) {
  const auto* source = ui_ == nullptr ? nullptr : ui_->wallpaper(index);
  if (source == nullptr || application_ == nullptr || window_ == nullptr) return;
  ui_->set_wallpaper_status(index,
                            tr("Loading wallpaper preview and palette…"));
  (void)plainroot::core::logging::write(
      PLAINROOT_LOG_LEVEL_DEBUG, "wallpaper",
      "queued preview decode for " + source->path.string());
  try {
    if (!worker_.joinable())
      worker_ = std::thread(&WallpaperLoader::worker_loop, this);
    {
      std::lock_guard lock(mutex_);
      if (stopping_) return;
      pending_ = Request{index, source->path.string(),
                         ui_->selection().palette_strategy, ++preview_revision_, window_generation_};
    }
    ready_.notify_one();
  } catch (...) {
    ui_->set_wallpaper_status(index, tr("Unable to start wallpaper decoding."));
  }
}

void WallpaperLoader::request_thumbnail(std::size_t index) noexcept {
  const auto* source = ui_ == nullptr ? nullptr : ui_->wallpaper(index);
  if (source == nullptr || application_ == nullptr || window_ == nullptr) return;
  try {
    if (!worker_.joinable())
      worker_ = std::thread(&WallpaperLoader::worker_loop, this);
    {
      std::lock_guard lock(mutex_);
      if (stopping_) return;
      thumbnails_.push_back({index, source->path.string(),
                             PaletteStrategy::balanced, 0, window_generation_, true});
    }
    ready_.notify_one();
  } catch (...) {
    (void)plainroot::core::logging::write(
        PLAINROOT_LOG_LEVEL_WARN, "wallpaper", "unable to queue wallpaper thumbnail");
  }
}

void WallpaperLoader::join() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
    pending_.reset();
  }
  ready_.notify_all();
  if (worker_.joinable()) worker_.join();
}

void WallpaperLoader::worker_loop() {
  while (true) {
    Request request{};
    {
      std::unique_lock lock(mutex_);
      ready_.wait(lock, [this] {
        return stopping_ || pending_.has_value() || !thumbnails_.empty();
      });
      if (stopping_) return;
      if (pending_) {
        request = std::move(*pending_);
        pending_.reset();
      } else {
        request = std::move(thumbnails_.front());
        thumbnails_.pop_front();
      }
    }
    (void)plainroot::core::logging::write(
        PLAINROOT_LOG_LEVEL_DEBUG, "wallpaper",
        "decoding image " + request.path);
    auto result = load(request);
    if (result == nullptr) continue;
    if (!result->error.empty()) {
      (void)plainroot::core::logging::write(
          PLAINROOT_LOG_LEVEL_WARN, "wallpaper",
          "unable to decode " + request.path + ": " + result->error);
    } else {
      (void)plainroot::core::logging::write(
          PLAINROOT_LOG_LEVEL_DEBUG, "wallpaper",
          "decoded " + request.path + " (" + std::to_string(result->width) +
              "x" + std::to_string(result->height) + ")");
    }
    auto* payload = result.release();
    if (plainroot_toolkit_application_post_v1(application_, complete, payload,
                                             destroy_result) !=
        PLAINROOT_TOOLKIT_RESULT_OK) {
      (void)plainroot::core::logging::write(
          PLAINROOT_LOG_LEVEL_ERROR, "wallpaper",
          "unable to post the decoded image to the UI thread");
      delete payload;
    }
  }
}

std::unique_ptr<WallpaperLoader::LoadedImage> WallpaperLoader::load(
    const Request& request) {
  std::unique_ptr<LoadedImage> result;
  try {
    result = std::make_unique<LoadedImage>();
    result->loader = this;
    result->index = request.index;
    result->preview_revision = request.preview_revision;
    result->window_generation = request.window_generation;
    result->thumbnail = request.thumbnail;
    plainroot::image::Image image;
    if (!plainroot::image::Image::load_file(request.path, &image,
                                          &result->error))
      return result;
    if (!request.thumbnail)
      result->palette = extract_wallpaper_palette(
          image.width(), image.height(), image.row_stride(),
          {image.rgba(), image.byte_count()}, request.strategy);
    const uint32_t source_width = image.width();
    const uint32_t source_height = image.height();
    const double max_edge = request.thumbnail ? 160.0 : 1920.0;
    const double scale =
        std::min(1.0, max_edge / std::max(source_width, source_height));
    result->width =
        std::max(1U, static_cast<uint32_t>(source_width * scale));
    result->height =
        std::max(1U, static_cast<uint32_t>(source_height * scale));
    result->row_stride = static_cast<std::size_t>(result->width) * 4;
    result->rgba.resize(result->row_stride * result->height);
    for (uint32_t y = 0; y < result->height; ++y) {
      const double source_y =
          (static_cast<double>(y) + 0.5) * source_height / result->height - 0.5;
      const auto y0 = static_cast<uint32_t>(std::max(0.0, std::floor(source_y)));
      const auto y1 = std::min(source_height - 1, y0 + 1);
      const double fy = std::clamp(source_y - y0, 0.0, 1.0);
      for (uint32_t x = 0; x < result->width; ++x) {
        const double source_x = (static_cast<double>(x) + 0.5) * source_width /
                                    result->width -
                                0.5;
        const auto x0 = static_cast<uint32_t>(std::max(0.0, std::floor(source_x)));
        const auto x1 = std::min(source_width - 1, x0 + 1);
        const double fx = std::clamp(source_x - x0, 0.0, 1.0);
        const auto offset00 = static_cast<std::size_t>(y0) * image.row_stride() +
                              static_cast<std::size_t>(x0) * 4;
        const auto offset10 = static_cast<std::size_t>(y0) * image.row_stride() +
                              static_cast<std::size_t>(x1) * 4;
        const auto offset01 = static_cast<std::size_t>(y1) * image.row_stride() +
                              static_cast<std::size_t>(x0) * 4;
        const auto offset11 = static_cast<std::size_t>(y1) * image.row_stride() +
                              static_cast<std::size_t>(x1) * 4;
        const auto target_offset = static_cast<std::size_t>(y) * result->row_stride +
                                  static_cast<std::size_t>(x) * 4;
        for (std::size_t channel = 0; channel < 4; ++channel) {
          const double top = image.rgba()[offset00 + channel] * (1.0 - fx) +
                             image.rgba()[offset10 + channel] * fx;
          const double bottom = image.rgba()[offset01 + channel] * (1.0 - fx) +
                                image.rgba()[offset11 + channel] * fx;
          result->rgba[target_offset + channel] = static_cast<uint8_t>(
              std::clamp(top * (1.0 - fy) + bottom * fy, 0.0, 255.0));
        }
      }
    }
  } catch (const std::exception&) {
    if (!result) return nullptr;
    result->error = tr("Wallpaper decoding failed.");
  } catch (...) {
    if (!result) return nullptr;
    result->error = tr("Wallpaper decoding failed.");
  }
  return result;
}

void WallpaperLoader::complete(void* user_data) {
  auto& result = *static_cast<LoadedImage*>(user_data);
  result.loader->apply(result);
}

void WallpaperLoader::destroy_result(void* user_data) {
  delete static_cast<LoadedImage*>(user_data);
}

void WallpaperLoader::apply(LoadedImage& result) {
  if (ui_ == nullptr || window_ == nullptr || result.window_generation != window_generation_) return;
  if (!result.thumbnail && (ui_->selected_wallpaper() != result.index ||
                            result.preview_revision != preview_revision_))
    return;
  if (!result.error.empty()) {
    if (result.thumbnail) return;
    ui_->set_wallpaper_status(result.index,
                              tr("Unable to load wallpaper preview."));
    (void)plainroot_toolkit_window_request_redraw(window_);
    return;
  }

  plainroot_toolkit_image_data_v1 image{};
  image.struct_size = sizeof(image);
  image.width = result.width;
  image.height = result.height;
  image.row_stride = result.row_stride;
  image.rgba = result.rgba.data();
  image.byte_count = result.rgba.size();
  std::array<char, 512> error{};
  if (result.thumbnail) {
    plainroot_render_image_id thumbnail = 0;
    if (plainroot_toolkit_window_create_image_v1(
            window_, &image, &thumbnail, error.data(), error.size()) ==
        PLAINROOT_TOOLKIT_RESULT_OK) {
      ui_->accept_thumbnail(result.index, thumbnail, result.width, result.height);
      (void)plainroot_toolkit_window_request_redraw(window_);
    } else {
      (void)plainroot::core::logging::write(
          PLAINROOT_LOG_LEVEL_WARN, "wallpaper", "unable to upload wallpaper thumbnail");
    }
    return;
  }
  const auto status = preview_image_ == 0
      ? plainroot_toolkit_window_create_image_v1(
            window_, &image, &preview_image_, error.data(), error.size())
      : plainroot_toolkit_window_update_image_v1(
            window_, preview_image_, &image, error.data(), error.size());
  if (status != PLAINROOT_TOOLKIT_RESULT_OK) {
    (void)plainroot::core::logging::write(
        PLAINROOT_LOG_LEVEL_ERROR, "wallpaper",
        error[0] == '\0' ? "unable to upload wallpaper preview" : error.data());
    ui_->set_wallpaper_status(
        result.index, tr("Unable to upload wallpaper preview."));
    (void)plainroot_toolkit_window_request_redraw(window_);
    return;
  }
  if (const auto* source = ui_->wallpaper(result.index); source != nullptr) {
    const auto message =
        "sampled " + std::to_string(result.palette.count) +
        " colors from " + source->path.string() +
        " strategy=" + std::string(palette_strategy_id(result.palette.strategy)) +
        " content_id=" + result.palette.content_id;
    (void)plainroot::core::logging::write(PLAINROOT_LOG_LEVEL_DEBUG, "wallpaper",
                                          message);
  }
  ui_->accept_wallpaper_preview(result.index, preview_image_, result.width,
                                result.height, result.palette);
  (void)plainroot_toolkit_window_request_redraw(window_);
}

}  // namespace plainroot::appearance
