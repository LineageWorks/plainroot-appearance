#pragma once

#include "theme_model.hpp"
#include "wallpaper_catalog.hpp"

#include <lattice/ui/widgets.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace lattice::appearance {

struct DisplayTarget {
  uint64_t output_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t scale = 1;
  bool is_default = false;
  std::string stable_name;
  std::string label;
};

class AppearanceUi final {
 public:
  AppearanceUi() = default;
  ~AppearanceUi();
  AppearanceUi(const AppearanceUi&) = delete;
  AppearanceUi& operator=(const AppearanceUi&) = delete;

  bool initialize(const std::string& font_path,
                  std::vector<WallpaperSource> wallpapers,
                  std::vector<DisplayTarget> outputs, std::string* error);
  lattice_ui_context* context() const noexcept { return context_; }
  void set_wallpaper_request(
      std::function<void(std::size_t)> request) {
    wallpaper_request_ = std::move(request);
  }
  void request_selected_wallpaper();
  bool select_wallpaper_path(const std::string& path);
  std::size_t selected_wallpaper() const noexcept {
    return selected_wallpaper_;
  }
  const DisplayTarget* selected_output() const noexcept {
    return selected_output_ < outputs_.size() ? &outputs_[selected_output_]
                                               : nullptr;
  }
  const ThemeSelection& selection() const noexcept { return selection_; }
  void set_apply_request(std::function<void()> request) {
    apply_request_ = std::move(request);
  }
  void set_default_output_request(std::function<void()> request) {
    default_output_request_ = std::move(request);
  }
  void mark_default_output(const std::string& stable_name);
  void set_default_output_status(const std::string& message);
  void set_apply_status(const std::string& message);
  const WallpaperSource* wallpaper(std::size_t index) const noexcept;
  void accept_wallpaper_preview(std::size_t index,
                               lattice_render_image_id image_id,
                               uint32_t width, uint32_t height,
                               const WallpaperPalette& palette);
  void set_wallpaper_status(std::size_t index, const std::string& message);

 private:
  enum class ChoiceKind {
    source,
    profile,
    palette_strategy,
    output,
    variant,
    pictures,
  };
  struct ChoiceBinding {
    AppearanceUi* owner;
    ChoiceKind kind;
  };

  static void choice_changed(void* user_data, lattice_ui_widget* widget);
  static void apply_clicked(void* user_data, lattice_ui_widget* button);
  static void default_output_clicked(void* user_data,
                                     lattice_ui_widget* button);
  bool build(std::string* error);
  bool append(lattice_ui_widget* parent, lattice_ui_widget* child,
              std::string* error);
  bool add_heading(lattice_ui_widget* parent, const char* title,
                   const char* description, std::string* error);
  void update_preview();

  std::vector<char> font_data_;
  std::vector<WallpaperSource> wallpapers_;
  std::vector<DisplayTarget> outputs_;
  std::vector<ChoiceBinding> bindings_;
  std::function<void(std::size_t)> wallpaper_request_;
  std::function<void()> apply_request_;
  std::function<void()> default_output_request_;
  lattice_ui_context* context_ = nullptr;
  lattice_ui_widget* source_dropdown_ = nullptr;
  lattice_ui_widget* profile_dropdown_ = nullptr;
  lattice_ui_widget* palette_strategy_dropdown_ = nullptr;
  lattice_ui_widget* output_dropdown_ = nullptr;
  lattice_ui_widget* output_summary_ = nullptr;
  lattice_ui_widget* default_output_status_ = nullptr;
  lattice_ui_widget* apply_status_ = nullptr;
  lattice_ui_widget* variants_ = nullptr;
  lattice_ui_widget* pictures_scroll_ = nullptr;
  lattice_ui_widget* pictures_list_ = nullptr;
  lattice_ui_widget* wallpaper_preview_ = nullptr;
  lattice_ui_widget* wallpaper_status_ = nullptr;
  lattice_ui_widget* theme_name_ = nullptr;
  lattice_ui_widget* theme_id_ = nullptr;
  std::size_t selected_wallpaper_ = 0;
  std::size_t selected_output_ = 0;
  ThemeSelection selection_{};
};

}  // namespace lattice::appearance
