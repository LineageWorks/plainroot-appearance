#include "appearance_ui.hpp"
#include "i18n.hpp"

#include <plainroot/core/log.hpp>

#include <cmath>
#include <filesystem>
#include <iterator>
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

void AppearanceUi::visualizer_state_edited(void* user_data,
                                            plainroot_ui_widget*) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner != nullptr && !owner->loading_visualizer_state_)
    owner->set_visualizer_state_status(
        tr("Visualizer preference changes are not saved yet."));
}

void AppearanceUi::save_visualizer_state_clicked(void* user_data,
                                                  plainroot_ui_widget*) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner != nullptr && owner->visualizer_state_save_request_)
    owner->visualizer_state_save_request_();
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
    set_wallpaper_status(index, tr("Wallpaper palette ready."));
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
  (void)plainroot_ui_widget_set_text_v1(
      wallpaper_status_, message.c_str(), static_cast<uint32_t>(message.size()));
}

void AppearanceUi::set_apply_status(const std::string& message) {
  if (apply_status_ == nullptr) return;
  (void)plainroot_ui_widget_set_text_v1(
      apply_status_, message.c_str(), static_cast<uint32_t>(message.size()));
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

void AppearanceUi::set_visualizer_state_status(const std::string& message) {
  if (visualizer_state_status_ == nullptr) return;
  (void)plainroot_ui_widget_set_text_v1(
      visualizer_state_status_, message.c_str(),
      static_cast<uint32_t>(message.size()));
}

bool AppearanceUi::visualizer_preferences_for_save(
    VisualizerPreferences* preferences) const {
  if (preferences == nullptr || !visualizer_preferences_.available ||
      visualizer_enabled_switch_ == nullptr ||
      visualizer_output_dropdown_ == nullptr ||
      visualizer_source_dropdown_ == nullptr ||
      visualizer_view_dropdown_ == nullptr || visualizer_gain_slider_ == nullptr ||
      visualizer_accent_field_ == nullptr ||
      visualizer_bar_count_stepper_ == nullptr)
    return false;

  auto updated = visualizer_preferences_;
  updated.state.struct_size = sizeof(updated.state);
  updated.state.update_mask = PLAINROOT_SETTINGS_VISUALIZER_FIELD_ALL;

  uint32_t enabled = 0;
  int32_t output_index = 0;
  int32_t source_index = 0;
  int32_t view = 0;
  uint32_t has_output = 0;
  uint32_t has_source = 0;
  uint32_t has_view = 0;
  double gain = updated.state.gain;
  double bar_count = updated.state.bar_count;
  const char* accent = nullptr;
  uint32_t accent_length = 0;
  if (plainroot_ui_switch_get_checked_v1(visualizer_enabled_switch_,
                                         &enabled) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_dropdown_get_value_v1(visualizer_output_dropdown_,
                                         &output_index, &has_output) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_dropdown_get_value_v1(visualizer_source_dropdown_,
                                         &source_index, &has_source) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_dropdown_get_value_v1(visualizer_view_dropdown_, &view,
                                         &has_view) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_slider_get_value_v1(visualizer_gain_slider_, &gain) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_number_stepper_get_value_v1(visualizer_bar_count_stepper_,
                                                &bar_count) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_text_field_get_text_v1(visualizer_accent_field_, &accent,
                                          &accent_length) !=
          PLAINROOT_UI_RESULT_OK ||
      has_output == 0 || has_source == 0 || has_view == 0 ||
      output_index < 0 ||
      static_cast<std::size_t>(output_index) >= visualizer_output_names_.size() ||
      source_index < 0 ||
      static_cast<std::size_t>(source_index) >=
          visualizer_source_choices_.size() ||
      view < PLAINROOT_SETTINGS_VISUALIZER_VIEW_BARS ||
      view > PLAINROOT_SETTINGS_VISUALIZER_VIEW_SPECTRUM_WAVES ||
      enabled > 1 || !std::isfinite(gain) || gain < 0.0 || gain > 10.0 ||
      !std::isfinite(bar_count) || bar_count < 1.0 || bar_count > 1024.0 ||
      accent == nullptr)
    return false;

  const auto& source =
      visualizer_source_choices_[static_cast<std::size_t>(source_index)];
  updated.state.enabled = enabled;
  updated.state.source_kind = source.kind;
  updated.state.view = static_cast<uint32_t>(view);
  updated.state.bar_count = static_cast<uint32_t>(bar_count);
  updated.state.gain = gain;
  updated.output_name =
      visualizer_output_names_[static_cast<std::size_t>(output_index)];
  updated.source_node_name = source.node_name;
  updated.accent_color.assign(accent, accent_length);
  *preferences = std::move(updated);
  return true;
}

bool AppearanceUi::visualizer_preferences_have_unapplied_changes() const {
  if (!visualizer_preferences_.available) return false;
  VisualizerPreferences current{};
  if (!visualizer_preferences_for_save(&current)) return true;
  const auto& saved = visualizer_preferences_;
  return current.state.enabled != saved.state.enabled ||
         current.state.source_kind != saved.state.source_kind ||
         current.state.view != saved.state.view ||
         current.state.bar_count != saved.state.bar_count ||
         std::abs(current.state.gain - saved.state.gain) > 0.000001 ||
         current.output_name != saved.output_name ||
         current.source_node_name != saved.source_node_name ||
         current.accent_color != saved.accent_color;
}

bool AppearanceUi::set_visualizer_preferences(
    const VisualizerPreferences& preferences, bool update_controls,
    std::string* error) {
  if (error != nullptr) error->clear();
  const auto fail = [error](const char* message) {
    if (error != nullptr) *error = message;
    return false;
  };
  if (!preferences.available)
    return fail("visualizer preferences are unavailable");
  if (!update_controls) {
    visualizer_preferences_ = preferences;
    return true;
  }
  if (visualizer_enabled_switch_ == nullptr ||
      visualizer_output_dropdown_ == nullptr ||
      visualizer_source_dropdown_ == nullptr ||
      visualizer_view_dropdown_ == nullptr || visualizer_gain_slider_ == nullptr ||
      visualizer_accent_field_ == nullptr ||
      visualizer_bar_count_stepper_ == nullptr)
    return fail("visualizer controls are unavailable");

  loading_visualizer_state_ = true;
  const auto finish = [this](bool success) {
    loading_visualizer_state_ = false;
    return success;
  };

  auto output = std::find(visualizer_output_names_.begin(),
                          visualizer_output_names_.end(),
                          preferences.output_name);
  if (output == visualizer_output_names_.end()) {
    const auto value = static_cast<int32_t>(visualizer_output_names_.size());
    visualizer_output_names_.push_back(preferences.output_name);
    const auto known_output = std::find_if(
        outputs_.begin(), outputs_.end(), [&preferences](const auto& candidate) {
          return candidate.stable_name == preferences.output_name;
        });
    const auto label = known_output != outputs_.end()
        ? known_output->label
        : format(trf("Unavailable monitor: %s"),
                 preferences.output_name.c_str());
    auto* option = plainroot_ui_list_box_option_create_v1(
        context_, label.c_str(), static_cast<uint32_t>(label.size()), value,
        0.0F);
    if (!append(visualizer_output_dropdown_, option, error))
      return finish(false);
    output = std::prev(visualizer_output_names_.end());
  }
  const auto output_index = static_cast<int32_t>(
      std::distance(visualizer_output_names_.begin(), output));

  auto source = std::find_if(
      visualizer_source_choices_.begin(), visualizer_source_choices_.end(),
      [&preferences](const auto& candidate) {
        return candidate.kind == preferences.state.source_kind &&
               candidate.node_name == preferences.source_node_name;
      });
  if (source == visualizer_source_choices_.end()) {
    const auto value = static_cast<int32_t>(visualizer_source_choices_.size());
    const auto& name = preferences.source_node_name.empty()
                           ? tr("Default output monitor")
                           : preferences.source_node_name;
    const auto label = format(trf("Unavailable audio source: %s"),
                              name.c_str());
    auto* option = plainroot_ui_list_box_option_create_v1(
        context_, label.c_str(), static_cast<uint32_t>(label.size()), value,
        0.0F);
    if (!append(visualizer_source_dropdown_, option, error))
      return finish(false);
    visualizer_source_choices_.push_back(
        {preferences.state.source_kind, preferences.source_node_name, label});
    source = std::prev(visualizer_source_choices_.end());
  }
  const auto source_index = static_cast<int32_t>(
      std::distance(visualizer_source_choices_.begin(), source));

  if (plainroot_ui_switch_set_checked_v1(
          visualizer_enabled_switch_, preferences.state.enabled) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_dropdown_set_value_v1(visualizer_output_dropdown_,
                                         output_index) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_dropdown_set_value_v1(visualizer_source_dropdown_,
                                         source_index) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_dropdown_set_value_v1(
          visualizer_view_dropdown_,
          static_cast<int32_t>(preferences.state.view)) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_slider_set_value_v1(visualizer_gain_slider_,
                                       preferences.state.gain) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_number_stepper_set_value_v1(
          visualizer_bar_count_stepper_, preferences.state.bar_count) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_text_v1(
          visualizer_accent_field_, preferences.accent_color.c_str(),
          static_cast<uint32_t>(preferences.accent_color.size())) !=
          PLAINROOT_UI_RESULT_OK)
    return finish(fail("unable to refresh visualizer controls"));

  visualizer_preferences_ = preferences;
  return finish(true);
}

void AppearanceUi::mark_visualizer_preferences_saved(
    const VisualizerPreferences& preferences, uint64_t revision) {
  visualizer_preferences_ = preferences;
  visualizer_preferences_.state.revision = revision;
  visualizer_preferences_.available = true;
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
  const bool has_preview_palette =
      selection_.source != PaletteSource::wallpaper ||
      selection_.wallpaper_palette_size > 0;
  if (context_ != nullptr && has_preview_palette) {
    const auto theme = make_ui_theme_v5(selection_);
    (void)plainroot_ui_context_set_theme_v5(context_, &theme);
  }

  const auto label = generated_theme_label(selection_);
  if (theme_name_ != nullptr) {
    (void)plainroot_ui_widget_set_text_v1(theme_name_, label.c_str(),
                                        static_cast<uint32_t>(label.size()));
  }
  if (theme_summary_ != nullptr) {
    const char* summary = selection_.source == PaletteSource::wallpaper
        ? tr("Apply changes the wallpaper.")
        : tr("Apply keeps the wallpaper.");
    (void)plainroot_ui_widget_set_text_v1(
        theme_summary_, summary,
        static_cast<uint32_t>(std::char_traits<char>::length(summary)));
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
