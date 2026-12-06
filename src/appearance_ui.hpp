#pragma once

#include "theme_model.hpp"
#include "wallpaper_catalog.hpp"

#include <plainroot/ui/widgets.h>
#include <plainroot/toolkit/toolkit.h>
#include <plainroot/settings/client.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace plainroot::appearance {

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
  bool operator==(const DisplayTarget&) const = default;
};

struct WallpaperAssignmentPreview {
  bool changed = false;
  uint32_t assignment_kind = PLAINROOT_SETTINGS_WALLPAPER_NONE;
  std::string image_path;
  std::string solid_color;
};

class AppearanceUi final {
 public:
  AppearanceUi() = default;
  ~AppearanceUi();
  AppearanceUi(const AppearanceUi&) = delete;
  AppearanceUi& operator=(const AppearanceUi&) = delete;

  bool initialize(const std::string& font_path, const char* language_tag,
                  std::vector<WallpaperSource> wallpapers,
                  std::vector<DisplayTarget> outputs,
                  const ThemeSelection* initial_selection,
                  std::string* error);
  plainroot_ui_context* context() const noexcept { return context_; }
  plainroot_toolkit_navigation_host* navigation_host() const noexcept {
    return navigation_host_;
  }
  void set_wallpaper_request(
      std::function<void(std::size_t)> request) {
    wallpaper_request_ = std::move(request);
  }
  void request_selected_wallpaper();
  void set_thumbnail_request(std::function<void(std::size_t)> request) {
    thumbnail_request_ = std::move(request);
  }
  void accept_thumbnail(std::size_t index, plainroot_render_image_id image,
                        uint32_t width, uint32_t height);
  void reset_window_images();
  std::size_t selected_wallpaper() const noexcept {
    return selected_wallpaper_;
  }
  bool selected_wallpaper_palette_ready() const noexcept {
    return selected_wallpaper_palette_ready_;
  }
  const DisplayTarget* selected_output() const noexcept {
    return selected_output_ < outputs_.size() ? &outputs_[selected_output_]
                                               : nullptr;
  }
  bool replace_outputs(std::vector<DisplayTarget> outputs, std::string* error);
  const ThemeSelection& selection() const noexcept { return selection_; }
  void set_apply_request(std::function<void()> request) {
    apply_request_ = std::move(request);
  }
  void set_default_output_request(std::function<void()> request) {
    default_output_request_ = std::move(request);
  }
  void set_wallpaper_state_request(
      std::function<void(const std::string&)> request) {
    wallpaper_state_request_ = std::move(request);
  }
  void set_wallpaper_state_save_request(std::function<void()> request) {
    wallpaper_state_save_request_ = std::move(request);
  }
  void set_wallpaper_assignment_apply_request(std::function<void()> request) {
    wallpaper_assignment_apply_request_ = std::move(request);
  }
  void set_wallpaper_state(
      const plainroot_settings_wallpaper_state_v1& state,
      std::string image_path, std::string solid_color,
      bool update_controls = true);
  void set_wallpaper_state_unavailable(const std::string& message);
  plainroot_settings_wallpaper_state_v1 wallpaper_state_for_save() const;
  plainroot_settings_wallpaper_state_v1 wallpaper_state_snapshot() const {
    return wallpaper_state_;
  }
  bool wallpaper_assignment_for_apply(WallpaperAssignmentPreview* preview,
                                      std::string* error) const;
  void mark_wallpaper_assignment_saved(
      const plainroot_settings_wallpaper_state_v1& state,
      std::string image_path, std::string solid_color);
  bool wallpaper_state_ready() const noexcept {
    return wallpaper_state_ready_;
  }
  const std::string& wallpaper_state_image_path() const noexcept {
    return wallpaper_state_image_path_;
  }
  const std::string& wallpaper_state_solid_color() const noexcept {
    return wallpaper_state_solid_color_;
  }
  void set_wallpaper_state_status(const std::string& message);
  void set_wallpaper_assignment_status(const std::string& message);
  bool wallpaper_preferences_have_unapplied_changes() const;
  void mark_default_output(const std::string& stable_name);
  void set_default_output_status(const std::string& message);
  void set_apply_status(const std::string& message);
  const WallpaperSource* wallpaper(std::size_t index) const noexcept;
  void accept_wallpaper_preview(std::size_t index,
                               plainroot_render_image_id image_id,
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
  };
  struct ChoiceBinding {
    AppearanceUi* owner;
    ChoiceKind kind;
  };
  struct MonitorTile {
    AppearanceUi* owner = nullptr;
    std::size_t index = 0;
    plainroot_ui_widget* widget = nullptr;
  };
  struct Thumbnail {
    AppearanceUi* owner = nullptr;
    std::size_t index = 0;
    plainroot_ui_widget* tile = nullptr;
    plainroot_render_image_id image = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    bool requested = false;
  };

  static int render_thumbnail(void* user_data,
                              const plainroot_ui_rect_v1* bounds,
                              const plainroot_ui_theme_v1* theme,
                              plainroot_render_command_list_v2* commands);

  struct ContrastPreview {
    uint32_t background_role = 0;
    uint32_t foreground_role = 0;
    std::array<float, 4> light_background{};
    std::array<float, 4> light_foreground{};
    std::array<float, 4> dark_background{};
    std::array<float, 4> dark_foreground{};
    plainroot_ui_widget* ratios = nullptr;
  };

  static void choice_changed(void* user_data, plainroot_ui_widget* widget);
  static void monitor_tile_clicked(void* user_data, plainroot_ui_widget*);
  static int render_monitor_tile(void* user_data, const plainroot_ui_rect_v1* bounds,
                                 const plainroot_ui_theme_v1* theme,
                                 plainroot_render_command_list_v2* commands);
  static void wallpaper_tile_clicked(void* user_data, plainroot_ui_widget*);
  static void preview_sample_changed(void* user_data, plainroot_ui_widget*);
  static int render_contrast_preview(void* user_data,
                                     const plainroot_ui_rect_v1* bounds,
                                     const plainroot_ui_theme_v1* theme,
                                     plainroot_render_command_list_v2* commands);
  static int render_palette_strip(void* user_data,
                                  const plainroot_ui_rect_v1* bounds,
                                  const plainroot_ui_theme_v1* theme,
                                  plainroot_render_command_list_v2* commands);
  static void apply_clicked(void* user_data, plainroot_ui_widget* button);
  static void default_output_clicked(void* user_data,
                                     plainroot_ui_widget* button);
  static void wallpaper_state_edited(void* user_data,
                                     plainroot_ui_widget* widget);
  static void save_wallpaper_state_clicked(void* user_data,
                                           plainroot_ui_widget* button);
  static void wallpaper_assignment_edited(void* user_data,
                                          plainroot_ui_widget* widget);
  static void apply_wallpaper_assignment_clicked(
      void* user_data, plainroot_ui_widget* button);
  bool build(std::string* error);
  bool build_wallpaper_assignment_controls(plainroot_ui_widget* parent,
                                          std::string* error);
  bool append(plainroot_ui_widget* parent, plainroot_ui_widget* child,
              std::string* error);
  bool append_end_action(plainroot_ui_widget* parent, plainroot_ui_widget* action,
                         std::string* error);
  static void set_paragraph(plainroot_ui_widget* widget, std::string_view text);
  bool add_heading(plainroot_ui_widget* parent, const char* title,
                   const char* description, std::string* error,
                   uint32_t typography = PLAINROOT_UI_LABEL_TITLE_MEDIUM);
  bool add_page(plainroot_ui_widget* page, uint32_t id, const char* label,
                uint32_t icon, std::string* error);
  bool build_theme_settings(plainroot_ui_widget* parent, std::string* error);
  bool build_wallpaper_preview(plainroot_ui_widget* parent, std::string* error);
  bool build_wallpaper_collection(plainroot_ui_widget* parent, std::string* error);
  void change_theme_setting(ChoiceKind kind, int32_t value);
  void sync_theme_settings();
  void select_wallpaper(std::size_t index);
  void select_monitor(std::size_t index);
  bool build_output_selector(std::string* error);
  void sync_monitor_selection();
  void update_display_actions();
  bool build_color_previews(plainroot_ui_widget* parent, std::string* error);
  void update_preview();
  void update_color_previews();

  std::vector<WallpaperSource> wallpapers_;
  std::vector<DisplayTarget> outputs_;
  std::vector<ChoiceBinding> bindings_;
  ChoiceBinding output_binding_{this, ChoiceKind::output};
  std::vector<MonitorTile> monitor_tiles_;
  std::function<void(std::size_t)> wallpaper_request_;
  std::function<void(std::size_t)> thumbnail_request_;
  std::vector<Thumbnail> thumbnails_;
  bool rtl_ = false;
  std::function<void()> apply_request_;
  std::function<void()> default_output_request_;
  std::function<void(const std::string&)> wallpaper_state_request_;
  std::function<void()> wallpaper_state_save_request_;
  std::function<void()> wallpaper_assignment_apply_request_;
  plainroot_ui_context* context_ = nullptr;
  plainroot_toolkit_navigation_host* navigation_host_ = nullptr;
  std::array<plainroot_ui_widget*, 4> theme_settings_{};
  bool syncing_theme_settings_ = false;
  plainroot_ui_widget* preview_sample_ = nullptr;
  plainroot_ui_widget* output_selector_host_ = nullptr;
  plainroot_ui_widget* output_selector_ = nullptr;
  plainroot_ui_widget* default_output_button_ = nullptr;
  plainroot_ui_widget* save_wallpaper_effects_button_ = nullptr;
  bool syncing_monitor_selection_ = false;
  plainroot_ui_widget* output_dropdown_ = nullptr;
  plainroot_ui_widget* default_output_status_ = nullptr;
  plainroot_ui_widget* wallpaper_reactive_switch_ = nullptr;
  plainroot_ui_widget* wallpaper_gain_slider_ = nullptr;
  plainroot_ui_widget* wallpaper_state_status_ = nullptr;
  plainroot_ui_widget* wallpaper_assignment_dropdown_ = nullptr;
  plainroot_ui_widget* wallpaper_assignment_color_field_ = nullptr;
  plainroot_ui_widget* wallpaper_assignment_status_ = nullptr;
  plainroot_ui_widget* wallpaper_assignment_apply_button_ = nullptr;
  plainroot_ui_widget* apply_button_ = nullptr;
  plainroot_ui_widget* apply_status_ = nullptr;
  plainroot_ui_widget* wallpaper_preview_ = nullptr;
  plainroot_ui_widget* wallpaper_status_ = nullptr;
  plainroot_ui_widget* theme_name_ = nullptr;
  plainroot_ui_widget* apply_scope_ = nullptr;
  std::array<ContrastPreview, 13> color_previews_{};
  struct PaletteStrip {
    const AppearanceUi* owner;
    bool dark;
  };
  std::array<PaletteStrip, 2> palette_strips_{{{this, false}, {this, true}}};
  std::size_t selected_wallpaper_ = 0;
  std::size_t selected_output_ = 0;
  bool monitor_selection_required_ = false;
  bool has_initial_selection_ = false;
  bool selected_wallpaper_palette_ready_ = false;
  bool loading_wallpaper_state_ = false;
  bool wallpaper_state_ready_ = false;
  plainroot_settings_wallpaper_state_v1 wallpaper_state_ = {
      sizeof(plainroot_settings_wallpaper_state_v1),
      PLAINROOT_SETTINGS_WALLPAPER_NONE, 0, 0, 0, 1.0};
  std::string wallpaper_state_image_path_;
  std::string wallpaper_state_solid_color_;
  ThemeSelection selection_{};
};

}  // namespace plainroot::appearance
