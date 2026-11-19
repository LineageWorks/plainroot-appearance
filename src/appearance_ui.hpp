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
};

struct AudioSourceChoice {
  uint32_t kind = PLAINROOT_SETTINGS_VISUALIZER_SOURCE_DEFAULT_OUTPUT_MONITOR;
  std::string node_name;
  std::string label;
};

struct VisualizerPreferences {
  plainroot_settings_visualizer_state_v1 state{
      sizeof(plainroot_settings_visualizer_state_v1),
      PLAINROOT_SETTINGS_VISUALIZER_FIELD_ALL, 0,
      PLAINROOT_SETTINGS_VISUALIZER_SOURCE_DEFAULT_OUTPUT_MONITOR,
      PLAINROOT_SETTINGS_VISUALIZER_VIEW_BARS, 24, 0, 0, 1.0};
  std::string output_name;
  std::string source_node_name;
  std::string accent_color;
  bool available = false;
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
                  VisualizerPreferences visualizer_preferences,
                  std::vector<AudioSourceChoice> audio_sources,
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
  bool select_wallpaper_path(const std::string& path);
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
  void set_visualizer_state_status(const std::string& message);
  bool visualizer_preferences_for_save(
      VisualizerPreferences* preferences) const;
  bool visualizer_preferences_have_unapplied_changes() const;
  const VisualizerPreferences& visualizer_preferences_snapshot() const noexcept {
    return visualizer_preferences_;
  }
  bool set_visualizer_preferences(const VisualizerPreferences& preferences,
                                  bool update_controls, std::string* error);
  bool visualizer_preferences_ready() const noexcept {
    return visualizer_preferences_.available;
  }
  void mark_visualizer_preferences_saved(
      const VisualizerPreferences& preferences, uint64_t revision);
  void set_visualizer_state_save_request(std::function<void()> request) {
    visualizer_state_save_request_ = std::move(request);
  }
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
    pictures,
  };
  struct ChoiceBinding {
    AppearanceUi* owner;
    ChoiceKind kind;
  };
  struct MenuChoiceBinding {
    AppearanceUi* owner;
    ChoiceKind kind;
    int32_t value;
    plainroot_ui_widget* item;
  };
  struct ContrastPreview {
    uint32_t background_role = 0;
    uint32_t foreground_role = 0;
    plainroot_ui_widget* label = nullptr;
    std::array<float, 4> light_background{};
    std::array<float, 4> light_foreground{};
    std::array<float, 4> dark_background{};
    std::array<float, 4> dark_foreground{};
  };

  static void choice_changed(void* user_data, plainroot_ui_widget* widget);
  static void menu_choice_clicked(void* user_data,
                                  plainroot_ui_widget* widget);
  static void theme_menu_clicked(void* user_data,
                                 plainroot_ui_widget* action);
  static void desktop_menu_clicked(void* user_data,
                                  plainroot_ui_widget* action);
  static int render_contrast_preview(void* user_data,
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
  static void visualizer_state_edited(void* user_data,
                                      plainroot_ui_widget* widget);
  static void save_visualizer_state_clicked(void* user_data,
                                            plainroot_ui_widget* button);
  bool build(std::string* error);
  bool build_wallpaper_assignment_controls(plainroot_ui_widget* parent,
                                          std::string* error);
  bool build_visualizer_page(std::string* error);
  bool append(plainroot_ui_widget* parent, plainroot_ui_widget* child,
              std::string* error);
  bool add_heading(plainroot_ui_widget* parent, const char* title,
                   const char* description, std::string* error,
                   uint32_t typography = PLAINROOT_UI_LABEL_TITLE_MEDIUM);
  bool add_page(plainroot_ui_widget* page, uint32_t id, const char* label,
                uint32_t icon, std::string* error);
  bool build_menus(std::string* error);
  bool append_menu_choice(plainroot_ui_widget* menu, ChoiceKind kind,
                          int32_t value, const char* label, bool selected,
                          std::string* error);
  void apply_menu_choice(ChoiceKind kind, int32_t value);
  void sync_menu_selections();
  void open_menu(plainroot_ui_widget* menu, plainroot_ui_widget* anchor);
  bool build_color_previews(plainroot_ui_widget* parent, std::string* error);
  void update_preview();
  void update_color_previews();

  std::vector<WallpaperSource> wallpapers_;
  std::vector<DisplayTarget> outputs_;
  std::vector<AudioSourceChoice> visualizer_source_choices_;
  std::vector<std::string> visualizer_output_names_;
  std::vector<ChoiceBinding> bindings_;
  std::vector<MenuChoiceBinding> menu_bindings_;
  std::function<void(std::size_t)> wallpaper_request_;
  std::function<void()> apply_request_;
  std::function<void()> default_output_request_;
  std::function<void(const std::string&)> wallpaper_state_request_;
  std::function<void()> wallpaper_state_save_request_;
  std::function<void()> wallpaper_assignment_apply_request_;
  std::function<void()> visualizer_state_save_request_;
  plainroot_ui_context* context_ = nullptr;
  plainroot_toolkit_navigation_host* navigation_host_ = nullptr;
  plainroot_ui_widget* theme_menu_ = nullptr;
  plainroot_ui_widget* desktop_menu_ = nullptr;
  plainroot_ui_widget* source_menu_ = nullptr;
  plainroot_ui_widget* palette_strategy_menu_ = nullptr;
  plainroot_ui_widget* profile_menu_ = nullptr;
  plainroot_ui_widget* output_dropdown_ = nullptr;
  plainroot_ui_widget* default_output_status_ = nullptr;
  plainroot_ui_widget* wallpaper_reactive_switch_ = nullptr;
  plainroot_ui_widget* wallpaper_gain_slider_ = nullptr;
  plainroot_ui_widget* wallpaper_state_status_ = nullptr;
  plainroot_ui_widget* wallpaper_assignment_dropdown_ = nullptr;
  plainroot_ui_widget* wallpaper_assignment_color_field_ = nullptr;
  plainroot_ui_widget* wallpaper_assignment_status_ = nullptr;
  plainroot_ui_widget* wallpaper_assignment_apply_button_ = nullptr;
  plainroot_ui_widget* visualizer_enabled_switch_ = nullptr;
  plainroot_ui_widget* visualizer_output_dropdown_ = nullptr;
  plainroot_ui_widget* visualizer_source_dropdown_ = nullptr;
  plainroot_ui_widget* visualizer_view_dropdown_ = nullptr;
  plainroot_ui_widget* visualizer_gain_slider_ = nullptr;
  plainroot_ui_widget* visualizer_accent_field_ = nullptr;
  plainroot_ui_widget* visualizer_bar_count_stepper_ = nullptr;
  plainroot_ui_widget* visualizer_state_status_ = nullptr;
  plainroot_ui_widget* apply_status_ = nullptr;
  plainroot_ui_widget* pictures_scroll_ = nullptr;
  plainroot_ui_widget* pictures_list_ = nullptr;
  plainroot_ui_widget* wallpaper_preview_ = nullptr;
  plainroot_ui_widget* wallpaper_status_ = nullptr;
  plainroot_ui_widget* theme_name_ = nullptr;
  plainroot_ui_widget* theme_summary_ = nullptr;
  std::array<ContrastPreview, 13> color_previews_{};
  std::size_t selected_wallpaper_ = 0;
  std::size_t selected_output_ = 0;
  bool has_initial_selection_ = false;
  bool selected_wallpaper_palette_ready_ = false;
  bool loading_wallpaper_state_ = false;
  bool loading_visualizer_state_ = false;
  bool wallpaper_state_ready_ = false;
  VisualizerPreferences visualizer_preferences_{};
  plainroot_settings_wallpaper_state_v1 wallpaper_state_ = {
      sizeof(plainroot_settings_wallpaper_state_v1),
      PLAINROOT_SETTINGS_WALLPAPER_NONE, 0, 0, 0, 1.0};
  std::string wallpaper_state_image_path_;
  std::string wallpaper_state_solid_color_;
  ThemeSelection selection_{};
};

}  // namespace plainroot::appearance
