#include "appearance_ui.hpp"
#include "i18n.hpp"

#include <plainroot/core/log.hpp>
#include <plainroot/ui/style.h>

#include <filesystem>
#include <string>

namespace plainroot::appearance {

void AppearanceUi::apply_clicked(void* user_data, plainroot_ui_widget*) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner != nullptr && owner->apply_request_) owner->apply_request_();
}

void AppearanceUi::default_output_clicked(void* user_data,
                                           plainroot_ui_widget*) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner != nullptr && owner->default_output_request_)
    owner->default_output_request_();
}

void AppearanceUi::wallpaper_state_edited(void* user_data,
                                           plainroot_ui_widget*) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner == nullptr || owner->loading_wallpaper_state_) return;
  owner->set_wallpaper_state_status(
      tr("Wallpaper effect changes are not saved yet."));
}

void AppearanceUi::save_wallpaper_state_clicked(void* user_data,
                                                 plainroot_ui_widget*) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner != nullptr && owner->wallpaper_state_save_request_)
    owner->wallpaper_state_save_request_();
}

void AppearanceUi::choice_changed(void* user_data,
                                  plainroot_ui_widget* widget) {
  auto* binding = static_cast<ChoiceBinding*>(user_data);
  auto& owner = *binding->owner;
  int32_t value = 0;
  uint32_t has_value = 0;
  if (binding->kind == ChoiceKind::output) {
    if (plainroot_ui_dropdown_get_value_v1(widget, &value, &has_value) ==
            PLAINROOT_UI_RESULT_OK && has_value != 0 && value >= 0 &&
        static_cast<std::size_t>(value) < owner.outputs_.size()) {
      owner.selected_output_ = static_cast<std::size_t>(value);
      const auto& output = owner.outputs_[owner.selected_output_];
      if (owner.wallpaper_state_request_ && !output.stable_name.empty())
        owner.wallpaper_state_request_(output.stable_name);
    }
  } else if (binding->kind == ChoiceKind::pictures) {
    if (plainroot_ui_list_box_get_value_v1(widget, &value, &has_value) ==
            PLAINROOT_UI_RESULT_OK && has_value != 0 && value >= 0 &&
        static_cast<std::size_t>(value) < owner.wallpapers_.size()) {
      owner.selected_wallpaper_ = static_cast<std::size_t>(value);
      owner.selection_.source = PaletteSource::wallpaper;
      owner.selection_.wallpaper_label =
          owner.wallpapers_[owner.selected_wallpaper_].label;
      owner.selection_.wallpaper_content_id.clear();
      owner.selected_wallpaper_palette_ready_ = false;
      owner.selection_.wallpaper_palette_size = 0;
      if (owner.wallpaper_request_)
        owner.wallpaper_request_(owner.selected_wallpaper_);
    }
  }
  owner.update_preview();
}

void AppearanceUi::menu_choice_clicked(void* user_data,
                                       plainroot_ui_widget*) {
  auto* binding = static_cast<MenuChoiceBinding*>(user_data);
  if (binding != nullptr && binding->owner != nullptr)
    binding->owner->apply_menu_choice(binding->kind, binding->value);
}

void AppearanceUi::theme_menu_clicked(void* user_data,
                                      plainroot_ui_widget* action) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner != nullptr) owner->open_menu(owner->theme_menu_, action);
}

void AppearanceUi::desktop_menu_clicked(void* user_data,
                                        plainroot_ui_widget* action) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner != nullptr) owner->open_menu(owner->desktop_menu_, action);
}

bool AppearanceUi::append_menu_choice(plainroot_ui_widget* menu,
                                      ChoiceKind kind, int32_t value,
                                      const char* label, bool selected,
                                      std::string* error) {
  menu_bindings_.push_back({this, kind, value, nullptr});
  auto& binding = menu_bindings_.back();
  binding.item = plainroot_ui_menu_radio_item_create_v1(
      context_, label, static_cast<uint32_t>(std::char_traits<char>::length(label)),
      selected ? 1U : 0U, 0.0F, menu_choice_clicked, &binding);
  return append(menu, binding.item, error);
}

void AppearanceUi::open_menu(plainroot_ui_widget* menu,
                             plainroot_ui_widget* anchor) {
  if (menu == nullptr || anchor == nullptr) return;
  uint32_t open = 0;
  (void)plainroot_ui_menu_get_open_v1(menu, &open);
  (void)plainroot_ui_menu_set_anchor_v1(menu, anchor);
  (void)plainroot_ui_menu_set_open_v1(menu, open == 0 ? 1U : 0U);
}

void AppearanceUi::apply_menu_choice(ChoiceKind kind, int32_t value) {
  bool request_wallpaper = false;
  switch (kind) {
    case ChoiceKind::source:
      if (value == static_cast<int32_t>(PaletteSource::nord) ||
          value == static_cast<int32_t>(PaletteSource::solarized)) {
        selection_.source = static_cast<PaletteSource>(value);
      } else if (value == static_cast<int32_t>(PaletteSource::wallpaper) &&
                 !wallpapers_.empty()) {
        const bool changed = selection_.source != PaletteSource::wallpaper;
        selection_.source = PaletteSource::wallpaper;
        selection_.wallpaper_label = wallpapers_[selected_wallpaper_].label;
        if (changed) {
          selected_wallpaper_palette_ready_ = false;
          selection_.wallpaper_palette_size = 0;
          request_wallpaper = true;
        }
      }
      break;
    case ChoiceKind::palette_strategy:
      if (value >= static_cast<int32_t>(PaletteStrategy::balanced) &&
          value <= static_cast<int32_t>(PaletteStrategy::vivid) &&
          value != static_cast<int32_t>(selection_.palette_strategy)) {
        selection_.palette_strategy = static_cast<PaletteStrategy>(value);
        if (selection_.source == PaletteSource::wallpaper) {
          selected_wallpaper_palette_ready_ = false;
          selection_.wallpaper_palette_size = 0;
          request_wallpaper = true;
        }
      }
      break;
    case ChoiceKind::profile:
      if (value >= static_cast<int32_t>(StyleProfile::default_style) &&
          value <= static_cast<int32_t>(StyleProfile::compact))
        selection_.profile = static_cast<StyleProfile>(value);
      break;
    case ChoiceKind::variant:
      if (value == static_cast<int32_t>(ColorVariant::light) ||
          value == static_cast<int32_t>(ColorVariant::dark))
        selection_.variant = static_cast<ColorVariant>(value);
      break;
    case ChoiceKind::output:
    case ChoiceKind::pictures:
      return;
  }
  update_preview();
  if (request_wallpaper && wallpaper_request_)
    wallpaper_request_(selected_wallpaper_);
}

void AppearanceUi::sync_menu_selections() {
  for (const auto& binding : menu_bindings_) {
    int32_t selected_value = 0;
    switch (binding.kind) {
      case ChoiceKind::source:
        selected_value = static_cast<int32_t>(selection_.source);
        break;
      case ChoiceKind::profile:
        selected_value = static_cast<int32_t>(selection_.profile);
        break;
      case ChoiceKind::palette_strategy:
        selected_value = static_cast<int32_t>(selection_.palette_strategy);
        break;
      case ChoiceKind::variant:
        selected_value = static_cast<int32_t>(selection_.variant);
        break;
      case ChoiceKind::output:
      case ChoiceKind::pictures:
        continue;
    }
    const uint32_t selected = binding.value == selected_value ? 1U : 0U;
    uint32_t current = 0;
    if (plainroot_ui_menu_radio_item_get_selected_v1(
            binding.item, &current) == PLAINROOT_UI_RESULT_OK &&
        current != selected)
      (void)plainroot_ui_menu_radio_item_set_selected_v1(binding.item,
                                                        selected);
  }
}

const WallpaperSource* AppearanceUi::wallpaper(std::size_t index) const noexcept {
  return index < wallpapers_.size() ? &wallpapers_[index] : nullptr;
}

void AppearanceUi::request_selected_wallpaper() {
  if (!wallpapers_.empty() && wallpaper_request_) {
    if (selection_.source == PaletteSource::wallpaper &&
        selection_.wallpaper_label.empty()) {
      selection_.wallpaper_label = wallpapers_[selected_wallpaper_].label;
      update_preview();
    }
    wallpaper_request_(selected_wallpaper_);
  }
}

bool AppearanceUi::select_wallpaper_path(const std::string& path) {
  const auto target = std::filesystem::path(path).lexically_normal();
  for (std::size_t index = 0; index < wallpapers_.size(); ++index) {
    if (wallpapers_[index].path.lexically_normal() != target) continue;
    selected_wallpaper_ = index;
    selection_.source = PaletteSource::wallpaper;
    selection_.wallpaper_label = wallpapers_[index].label;
    selection_.wallpaper_content_id.clear();
    selection_.wallpaper_palette_size = 0;
    selected_wallpaper_palette_ready_ = false;
    (void)plainroot_ui_list_box_set_value_v1(
        pictures_list_, static_cast<int32_t>(index));
    update_preview();
    request_selected_wallpaper();
    return true;
  }
  return false;
}

void AppearanceUi::accept_wallpaper_preview(
    std::size_t index, plainroot_render_image_id image_id, uint32_t width,
    uint32_t height, const WallpaperPalette& palette) {
  if (index != selected_wallpaper_ || wallpaper_preview_ == nullptr)
    return;
  (void)plainroot_ui_image_set_resource_v1(wallpaper_preview_, image_id, width,
                                         height);
  if (palette.strategy != selection_.palette_strategy) return;
  selection_.wallpaper_label = wallpapers_[index].label;
  if (selection_.source == PaletteSource::wallpaper) {
    if (!selection_.wallpaper_content_id.empty() &&
        selection_.wallpaper_content_id != palette.content_id) {
      selected_wallpaper_palette_ready_ = false;
      set_wallpaper_status(
          index, tr("Preview loaded; the saved theme uses a different wallpaper."));
      return;
    }
    selection_.wallpaper_content_id = palette.content_id;
    selection_.wallpaper_palette = palette.colors;
    selection_.wallpaper_palette_size = palette.count;
    selected_wallpaper_palette_ready_ = true;
    (void)plainroot_ui_list_box_set_value_v1(
        pictures_list_, static_cast<int32_t>(index));
    update_preview();
    set_wallpaper_status(index, {});
  } else {
    set_wallpaper_status(
        index,
        tr("Preview ready. Select Wallpaper image to use these colors."));
  }
}

void AppearanceUi::set_wallpaper_status(std::size_t index,
                                        const std::string& message) {
  if (index != selected_wallpaper_ || wallpaper_status_ == nullptr)
    return;
  (void)plainroot_ui_widget_set_visible_v1(wallpaper_status_, !message.empty());
  (void)plainroot_ui_widget_set_text_v1(
      wallpaper_status_, message.c_str(), static_cast<uint32_t>(message.size()));
}

void AppearanceUi::set_apply_status(const std::string& message) {
  set_paragraph(apply_status_, message);
}

void AppearanceUi::set_wallpaper_state(
    const plainroot_settings_wallpaper_state_v1& state,
    std::string image_path, std::string solid_color, bool update_controls) {
  loading_wallpaper_state_ = true;
  wallpaper_state_ = state;
  wallpaper_state_image_path_ = std::move(image_path);
  wallpaper_state_solid_color_ = std::move(solid_color);
  wallpaper_state_ready_ = true;
  if (update_controls && wallpaper_reactive_switch_ != nullptr)
    (void)plainroot_ui_switch_set_checked_v1(
        wallpaper_reactive_switch_, state.audio_reactive_enabled);
  if (update_controls && wallpaper_gain_slider_ != nullptr)
    (void)plainroot_ui_slider_set_value_v1(wallpaper_gain_slider_,
                                           state.audio_gain);
  if (update_controls && wallpaper_assignment_dropdown_ != nullptr)
    (void)plainroot_ui_dropdown_set_value_v1(wallpaper_assignment_dropdown_, 0);
  if (update_controls && wallpaper_assignment_color_field_ != nullptr) {
    const std::string color =
        state.assignment_kind == PLAINROOT_SETTINGS_WALLPAPER_SOLID
            ? wallpaper_state_solid_color_
            : std::string{};
    (void)plainroot_ui_widget_set_text_v1(
        wallpaper_assignment_color_field_, color.c_str(),
        static_cast<uint32_t>(color.size()));
  }
  loading_wallpaper_state_ = false;
  bool show_current_assignment = update_controls;
  if (!show_current_assignment && wallpaper_assignment_dropdown_ != nullptr) {
    int32_t choice = -1;
    uint32_t has_choice = 0;
    show_current_assignment =
        plainroot_ui_dropdown_get_value_v1(wallpaper_assignment_dropdown_,
                                           &choice, &has_choice) ==
            PLAINROOT_UI_RESULT_OK &&
        has_choice != 0 && choice == 0;
  }
  if (update_controls) {
    set_wallpaper_state_status(
        tr("Wallpaper settings loaded for this monitor."));
  }
  if (show_current_assignment) {
    if (wallpaper_assignment_color_field_ != nullptr)
      (void)plainroot_ui_widget_set_visible_v1(wallpaper_assignment_color_field_, 0);
    switch (state.assignment_kind) {
      case PLAINROOT_SETTINGS_WALLPAPER_IMAGE:
        set_wallpaper_assignment_status(
            tr("An image is currently assigned to this monitor."));
        break;
      case PLAINROOT_SETTINGS_WALLPAPER_SOLID: {
        const auto message = format(
            trf("Solid color currently assigned: %s."),
            wallpaper_state_solid_color_.c_str());
        set_wallpaper_assignment_status(message);
        break;
      }
      case PLAINROOT_SETTINGS_WALLPAPER_NONE:
      default:
        set_wallpaper_assignment_status(
            tr("No wallpaper is assigned; this monitor displays black."));
        break;
    }
  }
}

void AppearanceUi::set_wallpaper_state_unavailable(
    const std::string& message) {
  wallpaper_state_ready_ = false;
  set_wallpaper_state_status(message);
  set_wallpaper_assignment_status(message);
}

plainroot_settings_wallpaper_state_v1
AppearanceUi::wallpaper_state_for_save() const {
  auto state = wallpaper_state_;
  state.struct_size = sizeof(state);
  uint32_t enabled = 0;
  double gain = state.audio_gain;
  if (wallpaper_reactive_switch_ != nullptr)
    (void)plainroot_ui_switch_get_checked_v1(wallpaper_reactive_switch_,
                                             &enabled);
  if (wallpaper_gain_slider_ != nullptr)
    (void)plainroot_ui_slider_get_value_v1(wallpaper_gain_slider_, &gain);
  state.audio_reactive_enabled = enabled;
  state.audio_gain = gain;
  return state;
}

void AppearanceUi::set_wallpaper_state_status(const std::string& message) {
  if (wallpaper_state_status_ == nullptr) return;
  (void)plainroot_ui_widget_set_text_v1(
      wallpaper_state_status_, message.c_str(),
      static_cast<uint32_t>(message.size()));
}

void AppearanceUi::mark_default_output(const std::string& stable_name) {
  for (auto& output : outputs_)
    output.is_default = output.stable_name == stable_name;
  update_preview();
}

void AppearanceUi::set_default_output_status(const std::string& message) {
  if (default_output_status_ == nullptr) return;
  (void)plainroot_ui_widget_set_text_v1(
      default_output_status_, message.c_str(),
      static_cast<uint32_t>(message.size()));
}

void AppearanceUi::update_preview() {
  const bool wallpaper_source = selection_.source == PaletteSource::wallpaper;
  const auto* output = selected_output();
  if (apply_button_ != nullptr)
    (void)plainroot_ui_widget_set_enabled_v1(
        apply_button_, !wallpaper_source ||
                           (selected_wallpaper_palette_ready_ && output != nullptr &&
                            !output->stable_name.empty()));
  set_apply_status({});
  const bool has_preview_palette =
      selection_.source != PaletteSource::wallpaper ||
      selection_.wallpaper_palette_size > 0;
  if (context_ != nullptr && has_preview_palette) {
    const auto theme = make_ui_theme_v5(selection_);
    (void)plainroot_ui_context_set_theme_v5(context_, &theme);
  }

  const auto* wallpaper_source_file = wallpaper(selected_wallpaper_);
  const auto label = wallpaper_source && wallpaper_source_file != nullptr
      ? wallpaper_source_file->path.filename().string()
      : std::string(source_name(selection_.source));
  if (theme_name_ != nullptr) {
    (void)plainroot_ui_widget_set_text_v1(theme_name_, label.c_str(),
                                        static_cast<uint32_t>(label.size()));
  }
  if (apply_scope_ != nullptr) {
    std::string scope;
    if (!wallpaper_source)
      scope = tr("Applies the theme system-wide.");
    else if (output != nullptr && !output->stable_name.empty())
      scope = format(trf("Applies the theme system-wide and changes the wallpaper on %s."),
                     output->label.c_str());
    else
      scope = tr("No monitor is available.");
    set_paragraph(apply_scope_, scope);
  }
  const auto id = generated_theme_id(selection_);
  const std::string debug_message =
      "preview selection id=" + id +
      " source=" + std::string(source_id(selection_.source)) +
      " profile=" + std::string(profile_id(selection_.profile)) +
      " palette_strategy=" +
      std::string(palette_strategy_id(selection_.palette_strategy)) +
      " variant=" +
      (selection_.variant == ColorVariant::light ? "light" : "dark");
  (void)plainroot::core::logging::write(PLAINROOT_LOG_LEVEL_DEBUG, "theme",
                                        debug_message);
  update_color_previews();
  sync_menu_selections();
}

}  // namespace plainroot::appearance
