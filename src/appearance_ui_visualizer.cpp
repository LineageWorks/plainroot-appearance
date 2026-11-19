#include "appearance_ui.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include "i18n.hpp"

namespace plainroot::appearance {
namespace {

uint32_t length(const char* value) {
  return static_cast<uint32_t>(std::string_view(value).size());
}

void set_error(std::string* error, std::string_view message) {
  if (error != nullptr) *error = message;
}

plainroot_ui_widget* make_label(plainroot_ui_context* context,
                                const char* text, uint32_t color_role,
                                uint32_t typography) {
  auto* label = plainroot_ui_label_create_v1(context, text, length(text),
                                             color_role, 0.0F);
  if (label != nullptr)
    (void)plainroot_ui_label_set_typography_v1(label, typography);
  return label;
}

}  // namespace

bool AppearanceUi::build_visualizer_page(std::string* error) {
  auto* page = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 0.0F);
  auto* scroll = plainroot_ui_scroll_area_create_v1(context_, 0.0F, 0.0F,
                                                    1.0F);
  auto* content = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 0.0F);
  auto* card = plainroot_ui_card_create_v1(
      context_, PLAINROOT_UI_CARD_FILLED, 0.0F);
  auto* card_content = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  if (page == nullptr || scroll == nullptr || content == nullptr ||
      card == nullptr || card_content == nullptr ||
      !append(page, scroll, error) || !append(scroll, content, error) ||
      !add_heading(content, tr("Audio visualizer"),
                   tr("Save preferences for the separately managed visualizer overlay."),
                   error, PLAINROOT_UI_LABEL_HEADLINE_SMALL) ||
      !append(content, card, error) || !append(card, card_content, error) ||
      !add_heading(card_content, tr("Visualizer preferences"),
                   tr("The overlay is a separate roadmap step; saving preferences does not start it."),
                   error))
    return false;

  visualizer_enabled_switch_ = plainroot_ui_switch_create_v1(
      context_, tr("Enable visualizer"), length(tr("Enable visualizer")),
      visualizer_preferences_.state.enabled, 0.0F,
      visualizer_state_edited, this);
  visualizer_output_dropdown_ = plainroot_ui_dropdown_create_v1(
      context_, tr("Visualizer output"), length(tr("Visualizer output")),
      0.0F, visualizer_state_edited, this);
  visualizer_source_dropdown_ = plainroot_ui_dropdown_create_v1(
      context_, tr("Audio source"), length(tr("Audio source")), 0.0F,
      visualizer_state_edited, this);
  visualizer_view_dropdown_ = plainroot_ui_dropdown_create_v1(
      context_, tr("Visualizer style"), length(tr("Visualizer style")),
      0.0F, visualizer_state_edited, this);
  visualizer_gain_slider_ = plainroot_ui_slider_create_v1(
      context_, tr("Visualizer gain"), length(tr("Visualizer gain")),
      0.0, 10.0, 0.1, visualizer_preferences_.state.gain, 1.0F,
      visualizer_state_edited, this);
  visualizer_accent_field_ = plainroot_ui_text_field_create_v1(
      context_, visualizer_preferences_.accent_color.c_str(),
      static_cast<uint32_t>(visualizer_preferences_.accent_color.size()),
      tr("Accent color (blank uses the theme)"),
      length(tr("Accent color (blank uses the theme)")), 32, 0.0F,
      visualizer_state_edited, this);
  visualizer_bar_count_stepper_ = plainroot_ui_number_stepper_create_v1(
      context_, tr("Bar count"), length(tr("Bar count")), 1.0, 1024.0,
      1.0, visualizer_preferences_.state.bar_count, 0.0F,
      visualizer_state_edited, this);
  if (visualizer_enabled_switch_ == nullptr ||
      visualizer_output_dropdown_ == nullptr ||
      visualizer_source_dropdown_ == nullptr ||
      visualizer_view_dropdown_ == nullptr ||
      visualizer_gain_slider_ == nullptr || visualizer_accent_field_ == nullptr ||
      visualizer_bar_count_stepper_ == nullptr) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

  visualizer_output_names_.clear();
  visualizer_output_names_.emplace_back();
  const auto add_dropdown_option = [&](plainroot_ui_widget* dropdown,
                                      int32_t value,
                                      const std::string& label) {
    auto* option = plainroot_ui_list_box_option_create_v1(
        context_, label.c_str(), length(label.c_str()), value, 0.0F);
    return append(dropdown, option, error);
  };
  int32_t selected_output = 0;
  if (!add_dropdown_option(visualizer_output_dropdown_, 0,
                           tr("Follow the default monitor")))
    return false;
  for (const auto& output : outputs_) {
    if (output.stable_name.empty() ||
        std::find(visualizer_output_names_.begin(),
                  visualizer_output_names_.end(), output.stable_name) !=
            visualizer_output_names_.end())
      continue;
    const auto value = static_cast<int32_t>(visualizer_output_names_.size());
    visualizer_output_names_.push_back(output.stable_name);
    if (output.stable_name == visualizer_preferences_.output_name)
      selected_output = value;
    if (!add_dropdown_option(visualizer_output_dropdown_, value, output.label))
      return false;
  }
  if (!visualizer_preferences_.output_name.empty() &&
      std::find(visualizer_output_names_.begin(),
                visualizer_output_names_.end(),
                visualizer_preferences_.output_name) ==
          visualizer_output_names_.end()) {
    const auto value = static_cast<int32_t>(visualizer_output_names_.size());
    visualizer_output_names_.push_back(visualizer_preferences_.output_name);
    const auto label = format(trf("Unavailable monitor: %s"),
                              visualizer_preferences_.output_name.c_str());
    if (!add_dropdown_option(visualizer_output_dropdown_, value, label))
      return false;
    selected_output = value;
  }
  if (plainroot_ui_dropdown_set_value_v1(visualizer_output_dropdown_,
                                         selected_output) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

  int32_t selected_source = 0;
  for (std::size_t index = 0; index < visualizer_source_choices_.size(); ++index) {
    const auto& source = visualizer_source_choices_[index];
    const auto value = static_cast<int32_t>(index);
    if (source.kind == visualizer_preferences_.state.source_kind &&
        source.node_name == visualizer_preferences_.source_node_name)
      selected_source = value;
    if (!add_dropdown_option(visualizer_source_dropdown_, value, source.label))
      return false;
  }
  if (plainroot_ui_dropdown_set_value_v1(visualizer_source_dropdown_,
                                         selected_source) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

  const std::array<std::pair<uint32_t, const char*>, 4> views{{
      {PLAINROOT_SETTINGS_VISUALIZER_VIEW_BARS, tr("Bars")},
      {PLAINROOT_SETTINGS_VISUALIZER_VIEW_WAVE, tr("Wave")},
      {PLAINROOT_SETTINGS_VISUALIZER_VIEW_WAVE_LINE, tr("Wave line")},
      {PLAINROOT_SETTINGS_VISUALIZER_VIEW_SPECTRUM_WAVES,
       tr("Spectrum waves")},
  }};
  for (const auto& [value, label] : views) {
    if (!add_dropdown_option(visualizer_view_dropdown_,
                             static_cast<int32_t>(value), label))
      return false;
  }
  const auto selected_view = std::min<uint32_t>(
      visualizer_preferences_.state.view,
      PLAINROOT_SETTINGS_VISUALIZER_VIEW_SPECTRUM_WAVES);
  if (plainroot_ui_dropdown_set_value_v1(visualizer_view_dropdown_,
                                         static_cast<int32_t>(selected_view)) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

  auto* save_button = plainroot_ui_button_create_v1(
      context_, tr("Save visualizer preferences"),
      length(tr("Save visualizer preferences")), 0.0F,
      save_visualizer_state_clicked, this);
  visualizer_state_status_ = make_label(
      context_, visualizer_preferences_.available
                    ? tr("Visualizer preferences loaded.")
                    : tr("Visualizer preferences are unavailable."),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
      PLAINROOT_UI_LABEL_BODY_SMALL);
  if (save_button != nullptr)
    (void)plainroot_ui_button_set_style_v1(
        save_button, PLAINROOT_UI_BUTTON_STYLE_FILLED);
  if (save_button == nullptr || visualizer_state_status_ == nullptr ||
      !append(card_content, visualizer_enabled_switch_, error) ||
      !append(card_content, visualizer_output_dropdown_, error) ||
      !append(card_content, visualizer_source_dropdown_, error) ||
      !append(card_content, visualizer_view_dropdown_, error) ||
      !append(card_content, visualizer_gain_slider_, error) ||
      !append(card_content, visualizer_accent_field_, error) ||
      !append(card_content, visualizer_bar_count_stepper_, error) ||
      !append(card_content, visualizer_state_status_, error) ||
      !append(card_content, save_button, error) ||
      !add_page(page, 3, tr("Visualizer"), PLAINROOT_UI_ICON_SETTINGS, error))
    return false;
  return true;
}

}  // namespace plainroot::appearance
