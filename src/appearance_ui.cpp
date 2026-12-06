#include "appearance_ui.hpp"

#include <plainroot/ui/content.h>
#include <plainroot/ui/style.h>

#include <string_view>
#include <utility>

#include "i18n.hpp"

namespace plainroot::appearance {
namespace {

void set_error(std::string* error, std::string_view message) {
  if (error != nullptr) *error = message;
}

uint32_t length(const char* value) {
  return static_cast<uint32_t>(std::string_view(value).size());
}

plainroot_ui_widget* make_label(plainroot_ui_context* context, const char* text,
                                uint32_t color_role,
                                uint32_t typography = PLAINROOT_UI_LABEL_BODY) {
  auto* label = plainroot_ui_label_create_v1(context, text, length(text),
                                             color_role, 0.0F);
  if (label != nullptr)
    (void)plainroot_ui_label_set_typography_v1(label, typography);
  return label;
}

plainroot_ui_widget* make_card(plainroot_ui_context* context,
                               uint32_t variant) {
  return plainroot_ui_card_create_v1(context, variant, 0.0F);
}

plainroot_ui_widget* make_card_content(plainroot_ui_context* context) {
  return plainroot_ui_box_create_v1(context, PLAINROOT_UI_AXIS_VERTICAL, 8.0F,
                                    0.0F);
}

}  // namespace

AppearanceUi::~AppearanceUi() {
  if (navigation_host_ != nullptr)
    plainroot_toolkit_navigation_host_destroy(navigation_host_);
  if (context_ != nullptr) plainroot_ui_context_destroy(context_);
}

bool AppearanceUi::initialize(const std::string& font_path,
                              const char* language_tag,
                              std::vector<WallpaperSource> wallpapers,
                              std::vector<DisplayTarget> outputs,
                              const ThemeSelection* initial_selection,
                              std::string* error) {
  wallpapers_ = std::move(wallpapers);
  outputs_ = std::move(outputs);
  if (initial_selection != nullptr &&
      (initial_selection->source != PaletteSource::wallpaper ||
       !wallpapers_.empty())) {
    selection_ = *initial_selection;
    has_initial_selection_ = true;
  }
  if (!has_initial_selection_ && !wallpapers_.empty()) {
    selection_.source = PaletteSource::wallpaper;
    selection_.wallpaper_label = wallpapers_.front().label;
  }
  for (std::size_t index = 0; index < outputs_.size(); ++index) {
    if (!outputs_[index].is_default) continue;
    selected_output_ = index;
    break;
  }
  const auto theme = make_ui_theme(selection_);
  plainroot_ui_context_options_v1 options_v1{};
  options_v1.struct_size = sizeof(options_v1);
  rtl_ = plainroot_i18n_get_layout_direction_for_tag_v1(language_tag) ==
         PLAINROOT_I18N_LAYOUT_DIRECTION_RTL;
  options_v1.text_direction = rtl_ ? PLAINROOT_UI_TEXT_RTL : PLAINROOT_UI_TEXT_LTR;
  options_v1.language = language_tag;
  plainroot_ui_context_options_v2 options_v2{};
  options_v2.struct_size = sizeof(options_v2);
  options_v2.base = options_v1;
  plainroot_ui_context_options_v3 options_v3{};
  options_v3.struct_size = sizeof(options_v3);
  options_v3.base = options_v2;
  options_v3.theme = &theme.base;
  plainroot_ui_context_options_v4 options_v4{};
  options_v4.struct_size = sizeof(options_v4);
  options_v4.base = options_v3;
  options_v4.theme = &theme;
  plainroot_toolkit_font_resolver_options_v1 font_options{};
  font_options.struct_size = sizeof(font_options);
  font_options.language = language_tag;
  font_options.font_file_utf8 = font_path.empty() ? nullptr : font_path.c_str();
  auto* fonts = plainroot_toolkit_font_set_create_v1(&font_options);
  if (fonts == nullptr) {
    set_error(error, "unable to resolve system fonts for the active language");
    return false;
  }
  plainroot_ui_context_options_v5 options_v5{};
  options_v5.struct_size = sizeof(options_v5);
  options_v5.base = options_v4;
  context_ =
      plainroot_toolkit_ui_context_create_with_fonts_v1(fonts, &options_v5);
  plainroot_toolkit_font_set_destroy(fonts);
  if (context_ == nullptr) {
    set_error(error, "unable to create the appearance UI context");
    return false;
  }
  const auto extended_theme = make_ui_theme_v5(selection_);
  if (plainroot_ui_context_set_theme_v5(context_, &extended_theme) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, "unable to apply the appearance status color palette");
    return false;
  }
  return build(error);
}

bool AppearanceUi::append(plainroot_ui_widget* parent,
                          plainroot_ui_widget* child, std::string* error) {
  if (parent != nullptr && child != nullptr &&
      plainroot_ui_widget_add_child_v1(parent, child) == PLAINROOT_UI_RESULT_OK)
    return true;
  set_error(error, tr("Unable to assemble the appearance controls."));
  return false;
}

bool AppearanceUi::append_end_action(plainroot_ui_widget* parent,
                                     plainroot_ui_widget* action,
                                     std::string* error) {
  auto* alignment = plainroot_ui_alignment_create_v1(
      context_, PLAINROOT_UI_ALIGN_END, PLAINROOT_UI_ALIGN_CENTER, 0.0F);
  return append(parent, alignment, error) && append(alignment, action, error);
}

void AppearanceUi::set_paragraph(plainroot_ui_widget* widget,
                                 std::string_view text) {
  if (widget == nullptr) return;
  (void)plainroot_ui_rich_text_clear_v1(widget);
  (void)plainroot_ui_widget_set_visible_v1(widget, !text.empty());
  if (!text.empty())
    (void)plainroot_ui_rich_text_append_v1(
        widget, text.data(), static_cast<uint32_t>(text.size()),
        PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0, nullptr, 0, nullptr, nullptr);
}

bool AppearanceUi::add_heading(plainroot_ui_widget* parent, const char* title,
                               const char* description, std::string* error,
                               uint32_t typography) {
  auto* label =
      make_label(context_, title, PLAINROOT_UI_COLOR_ON_SURFACE_V3, typography);
  if (!append(parent, label, error)) return false;
  if (description == nullptr || *description == '\0') return true;
  auto* detail = plainroot_ui_rich_text_create_v1(context_, 0.0F, 0.0F);
  if (!append(parent, detail, error)) return false;
  set_paragraph(detail, description);
  return true;
}

bool AppearanceUi::add_page(plainroot_ui_widget* page, uint32_t id,
                            const char* label, uint32_t icon,
                            std::string* error) {
  if (page != nullptr && plainroot_toolkit_navigation_host_add_destination_v2(
                             navigation_host_, id, label, length(label), icon,
                             page) == PLAINROOT_TOOLKIT_RESULT_OK)
    return true;
  set_error(error, tr("Unable to assemble the appearance controls."));
  return false;
}

bool AppearanceUi::build_theme_settings(plainroot_ui_widget* parent,
                                        std::string* error) {
  auto* card = make_card(context_, PLAINROOT_UI_CARD_FILLED);
  auto* content = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 12.0F, 0.0F);
  if (!append(parent, card, error) || !append(card, content, error) ||
      !add_heading(content, tr("Theme settings"), nullptr, error))
    return false;
  using Option = std::pair<int32_t, const char*>;
  const auto add_setting = [&](std::size_t slot, ChoiceKind kind, const char* label,
                               std::initializer_list<Option> options) {
    auto* field = plainroot_ui_form_field_create_v1(
        context_, label, length(label), nullptr, 0, 4.0F, 0.0F);
    bindings_.push_back({this, kind});
    auto* menu = plainroot_ui_dropdown_create_v1(
        context_, label, length(label), 0.0F, choice_changed, &bindings_.back());
    if (!append(content, field, error) || !append(field, menu, error) ||
        plainroot_ui_widget_set_accessible_name_v1(menu, label, length(label)) !=
            PLAINROOT_UI_RESULT_OK)
      return false;
    for (const auto& [value, name] : options) {
      if (kind == ChoiceKind::source &&
          value == static_cast<int32_t>(PaletteSource::wallpaper) && wallpapers_.empty())
        continue;
      if (!append(menu, plainroot_ui_list_box_option_create_v1(
                      context_, name, length(name), value, 0.0F), error))
        return false;
    }
    theme_settings_[slot] = menu;
    return true;
  };
  return add_setting(0, ChoiceKind::source, tr("Palette source"),
                 {{static_cast<int32_t>(PaletteSource::wallpaper), tr("Wallpaper image")},
                  {static_cast<int32_t>(PaletteSource::nord), tr("Nord")},
                  {static_cast<int32_t>(PaletteSource::solarized), tr("Solarized")}}) &&
         add_setting(1, ChoiceKind::palette_strategy, tr("Color strategy"),
                 {{static_cast<int32_t>(PaletteStrategy::balanced), tr("Balanced")},
                  {static_cast<int32_t>(PaletteStrategy::dominant), tr("Dominant colors")},
                  {static_cast<int32_t>(PaletteStrategy::vivid), tr("Vivid colors")}}) &&
         add_setting(2, ChoiceKind::variant, tr("Color mode"),
                 {{static_cast<int32_t>(ColorVariant::light), tr("Light")},
                  {static_cast<int32_t>(ColorVariant::dark), tr("Dark")}}) &&
         add_setting(3, ChoiceKind::profile, tr("Style profile"),
                 {{static_cast<int32_t>(StyleProfile::default_style), tr("Default")},
                  {static_cast<int32_t>(StyleProfile::retro), tr("Retro")},
                  {static_cast<int32_t>(StyleProfile::modern), tr("Modern")},
                  {static_cast<int32_t>(StyleProfile::compact), tr("Compact")}});
}

bool AppearanceUi::build_wallpaper_preview(plainroot_ui_widget* parent,
                                           std::string* error) {
  auto* card = make_card(context_, PLAINROOT_UI_CARD_FILLED);
  auto* content = make_card_content(context_);
  theme_name_ = make_label(context_, "", PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                           PLAINROOT_UI_LABEL_TITLE_SMALL);
  if (!append(parent, card, error) || !append(card, content, error) ||
      !append(content, theme_name_, error))
    return false;
  if (wallpapers_.empty())
    return append(content, make_label(context_, tr("No wallpapers found."),
                                     PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3), error);

  auto* overlay = plainroot_ui_overlay_create_v1(context_, 0.0F);
  const char* preview_name = tr("Selected wallpaper preview");
  wallpaper_preview_ = plainroot_ui_image_create_v1(
      context_, 0, 1, 1, 280.0F, 252.0F, PLAINROOT_UI_IMAGE_FIT_CONTAIN,
      preview_name, length(preview_name), 0.0F);
  const char* show_sample = tr("Show sample interface");
  auto* sample_switch = plainroot_ui_switch_create_v1(
      context_, show_sample, length(show_sample), 1, 0.0F, preview_sample_changed, this);
  preview_sample_ = plainroot_ui_alignment_create_v1(
      context_, PLAINROOT_UI_ALIGN_CENTER, PLAINROOT_UI_ALIGN_CENTER, 0.0F);
  auto* sample_card = make_card(context_, PLAINROOT_UI_CARD_ELEVATED);
  auto* sample = make_card_content(context_);
  auto* sample_controls = plainroot_ui_wrap_create_v1(context_, 8.0F, 4.0F, 0.0F);
  wallpaper_status_ = make_label(context_, tr("Loading wallpaper palette…"),
                                PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
                                PLAINROOT_UI_LABEL_BODY_SMALL);
  const auto sample_label = [&](plainroot_ui_widget* container, const char* value,
                                uint32_t background, uint32_t foreground) {
    auto* panel = plainroot_ui_padding_create_v1(context_, 10.0F, 5.0F, 10.0F, 5.0F, 0.0F);
    return append(container, panel, error) &&
        plainroot_ui_widget_set_surface_color_role_v1(panel, background) == PLAINROOT_UI_RESULT_OK &&
        append(panel, make_label(context_, value, foreground, PLAINROOT_UI_LABEL_BODY_SMALL), error);
  };
  return append(content, overlay, error) && append(overlay, wallpaper_preview_, error) &&
      append(overlay, preview_sample_, error) && append(preview_sample_, sample_card, error) &&
      append(sample_card, sample, error) && add_heading(sample, tr("Theme preview"), nullptr, error) &&
      sample_label(sample, tr("Sample input field"), PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
                   PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3) &&
      append(sample, sample_controls, error) &&
      sample_label(sample_controls, tr("Primary"), PLAINROOT_UI_COLOR_PRIMARY_V3,
                   PLAINROOT_UI_COLOR_ON_PRIMARY_V3) &&
      sample_label(sample_controls, tr("Secondary"), PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3,
                   PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3) &&
      append(content, sample_switch, error) && append(content, wallpaper_status_, error);
}

bool AppearanceUi::build_wallpaper_collection(plainroot_ui_widget* parent,
                                              std::string* error) {
  if (wallpapers_.empty()) return true;
  auto* viewport = plainroot_ui_vertical_scroll_area_create_v1(context_, 1.0F, 202.0F, 0.0F);
  auto* grid = plainroot_ui_adaptive_grid_create_v1(context_, 108.0F, 6, 8.0F, 6.0F, 0.0F);
  if (!add_heading(parent, tr("Wallpaper collection"), nullptr, error) ||
      !append(parent, viewport, error) || !append(viewport, grid, error))
    return false;
  thumbnails_.resize(wallpapers_.size());
  for (std::size_t index = 0; index < wallpapers_.size(); ++index) {
    const auto& label = wallpapers_[index].label;
    auto& thumbnail = thumbnails_[index];
    thumbnail.owner = this;
    thumbnail.index = index;
    thumbnail.tile = plainroot_ui_selection_tile_create_v1(
        context_, PLAINROOT_UI_ICON_IMAGE, label.data(), label.size(), 1,
        index == selected_wallpaper_, 0.0F, wallpaper_tile_clicked, &thumbnail);
    if (!append(grid, thumbnail.tile, error) ||
        plainroot_ui_widget_set_tooltip_v1(thumbnail.tile, label.data(), label.size()) !=
            PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_widget_set_render_callback_v1(
            thumbnail.tile, render_thumbnail, &thumbnail) != PLAINROOT_UI_RESULT_OK)
      return false;
  }
  return true;
}

bool AppearanceUi::build(std::string* error) {
  bindings_.reserve(4);
  const char* app_title = tr("PlainrootDE Appearance");
  plainroot_toolkit_navigation_host_options_v1 host_options{};
  host_options.struct_size = sizeof(host_options);
  host_options.application_title_utf8 = app_title;
  host_options.application_title_length = length(app_title);
  if (plainroot_toolkit_navigation_host_create_v1(context_, &host_options,
                                                  &navigation_host_) !=
      PLAINROOT_TOOLKIT_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

  const char* open_navigation = tr("Open navigation");
  const char* close_navigation = tr("Close navigation");
  const plainroot_toolkit_navigation_adaptive_options_v1 adaptive{
      sizeof(adaptive), open_navigation, length(open_navigation),
      close_navigation, length(close_navigation)};
  const plainroot_ui_transition_options_v1 transition{
      sizeof(plainroot_ui_transition_options_v1),
      PLAINROOT_UI_TRANSITION_FADE_THROUGH,
      PLAINROOT_UI_TRANSITION_AXIS_NONE,
      PLAINROOT_UI_TRANSITION_FORWARD,
      1U,
      PLAINROOT_UI_TRANSITION_EASING_STANDARD,
      0.0F};
  if (plainroot_toolkit_navigation_host_set_adaptive_v1(
          navigation_host_, &adaptive) != PLAINROOT_TOOLKIT_RESULT_OK ||
      plainroot_toolkit_navigation_host_set_transition_v1(
          navigation_host_, &transition) != PLAINROOT_TOOLKIT_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

  float section_gap = 16.0F;
  (void)plainroot_ui_context_spacing_v2(context_, PLAINROOT_UI_SPACE_4,
                                        &section_gap);
  auto* desktop_page = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, section_gap, 0.0F);
  // The navigation host supplies the outer page viewport. Keep this inner
  // viewport's preferred height small so the footer still fits at short heights.
  auto* desktop_scroll =
      plainroot_ui_vertical_scroll_area_create_v1(context_, 1.0F, 48.0F, 1.0F);
  auto* desktop_content = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, section_gap, 0.0F);
  auto* preview_row = plainroot_ui_adaptive_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, PLAINROOT_UI_AXIS_HORIZONTAL,
      720.0F, section_gap, 0.0F);
  auto* preview_column = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, section_gap, 2.0F);
  auto* settings_column = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, section_gap, 1.0F);
  auto* display_page = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 0.0F);
  auto* display_scroll =
      plainroot_ui_vertical_scroll_area_create_v1(context_, 1.0F, 48.0F, 1.0F);
  auto* display_page_content = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 0.0F);
  if (desktop_page == nullptr || desktop_scroll == nullptr ||
      desktop_content == nullptr || display_page == nullptr ||
      display_scroll == nullptr || display_page_content == nullptr ||
      !append(desktop_page, desktop_scroll, error) ||
      !append(desktop_scroll, desktop_content, error) ||
      !append(display_page, display_scroll, error) ||
      !append(display_scroll, display_page_content, error)) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

  apply_scope_ = plainroot_ui_rich_text_create_v1(context_, 0.0F, 0.0F);
  apply_button_ = plainroot_ui_button_create_v1(
      context_, tr("Apply to desktop"), length(tr("Apply to desktop")), 0.0F,
      apply_clicked, this);
  apply_status_ = plainroot_ui_rich_text_create_v1(context_, 0.0F, 0.0F);
  if (!append(desktop_content, preview_row, error) ||
      !append(preview_row, preview_column, error) ||
      !append(preview_row, settings_column, error) ||
      !build_wallpaper_preview(preview_column, error) ||
      !build_theme_settings(settings_column, error) ||
      !build_wallpaper_collection(preview_column, error) ||
      plainroot_ui_button_set_style_v1(apply_button_, PLAINROOT_UI_BUTTON_STYLE_FILLED) !=
          PLAINROOT_UI_RESULT_OK)
    return false;

  auto* colors_card = make_card(context_, PLAINROOT_UI_CARD_FILLED);
  auto* colors_content = make_card_content(context_);
  if (colors_card == nullptr || colors_content == nullptr ||
      !append(desktop_content, colors_card, error) ||
      !append(colors_card, colors_content, error) ||
      !add_heading(colors_content, tr("Palette preview"),
                   tr("Compare light and dark color palettes."), error) ||
      !build_color_previews(colors_content, error))
    return false;

  auto* footer = plainroot_ui_adaptive_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, PLAINROOT_UI_AXIS_HORIZONTAL,
      700.0F, 8.0F, 0.0F);
  auto* footer_text = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 4.0F, 1.0F);
  if (!append(desktop_page, footer, error) ||
      !append(footer, footer_text, error) ||
      !append(footer_text, apply_scope_, error) ||
      !append(footer_text, apply_status_, error) ||
      !append_end_action(footer, apply_button_, error))
    return false;

  auto* display_card = make_card(context_, PLAINROOT_UI_CARD_FILLED);
  auto* display_content = make_card_content(context_);
  if (display_card == nullptr || display_content == nullptr ||
      !append(display_page_content, display_card, error) ||
      !append(display_card, display_content, error) ||
      !add_heading(display_content, tr("Target monitor"), nullptr, error))
    return false;
  output_selector_host_ = make_card_content(context_);
  default_output_button_ = plainroot_ui_button_create_v1(
      context_, tr("Set selected monitor as default"),
      length(tr("Set selected monitor as default")), 0.0F,
      default_output_clicked, this);
  default_output_status_ = make_label(
      context_, tr("The default monitor is saved for future sessions."),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, PLAINROOT_UI_LABEL_BODY_SMALL);
  if (!append(display_content, output_selector_host_, error) ||
      !build_output_selector(error) ||
      !append_end_action(display_content, default_output_button_, error) ||
      !append(display_content, default_output_status_, error))
    return false;

  if (!build_wallpaper_assignment_controls(display_page_content, error))
    return false;

  {
    auto* effects_card = make_card(context_, PLAINROOT_UI_CARD_FILLED);
    auto* effects_content = make_card_content(context_);
    wallpaper_reactive_switch_ = plainroot_ui_switch_create_v1(
        context_, tr("React to audio"), length(tr("React to audio")),
        wallpaper_state_.audio_reactive_enabled, 0.0F,
        wallpaper_state_edited, this);
    wallpaper_gain_slider_ = plainroot_ui_slider_create_v1(
        context_, tr("Reaction strength"), length(tr("Reaction strength")),
        0.0, 10.0, 0.1, wallpaper_state_.audio_gain, 1.0F,
        wallpaper_state_edited, this);
    save_wallpaper_effects_button_ = plainroot_ui_button_create_v1(
        context_, tr("Save wallpaper effects"),
        length(tr("Save wallpaper effects")), 0.0F,
        save_wallpaper_state_clicked, this);
    wallpaper_state_status_ = make_label(
        context_, tr("Wallpaper settings loaded for this monitor."),
        PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
        PLAINROOT_UI_LABEL_BODY_SMALL);
    auto* effects_actions = plainroot_ui_box_create_v1(
        context_, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
    if (save_wallpaper_effects_button_ != nullptr)
      (void)plainroot_ui_button_set_style_v1(
          save_wallpaper_effects_button_, PLAINROOT_UI_BUTTON_STYLE_FILLED);
    if (effects_card == nullptr || effects_content == nullptr ||
        wallpaper_reactive_switch_ == nullptr ||
        wallpaper_gain_slider_ == nullptr || save_wallpaper_effects_button_ == nullptr ||
        wallpaper_state_status_ == nullptr || effects_actions == nullptr ||
        !append(display_page_content, effects_card, error) ||
        !append(effects_card, effects_content, error) ||
        !add_heading(effects_content, tr("Wallpaper effects"),
                     tr("Audio can gently change the brightness of this background."),
                     error) ||
        !append(effects_content, wallpaper_reactive_switch_, error) ||
        !append(effects_content, wallpaper_gain_slider_, error) ||
        !append(effects_content, effects_actions, error) ||
        !append(effects_actions, wallpaper_state_status_, error) ||
        !append_end_action(effects_actions, save_wallpaper_effects_button_, error))
      return false;
  }

  auto* display_scope = plainroot_ui_rich_text_create_v1(context_, 0.0F, 0.0F);
  if (!append(display_page, display_scope, error)) return false;
  set_paragraph(display_scope, tr("Changes affect the selected monitor only."));
  update_display_actions();

  if (!add_page(desktop_page, 1, tr("Desktop"), PLAINROOT_UI_ICON_HOME,
                error) ||
      !add_page(display_page, 2, tr("Display"), PLAINROOT_UI_ICON_INFO, error))
    return false;
  if (plainroot_ui_context_set_root_v1(
          context_, plainroot_toolkit_navigation_host_get_widget_v1(
                        navigation_host_)) != PLAINROOT_UI_RESULT_OK) {
    set_error(error, "unable to set the appearance screen content");
    return false;
  }
  update_preview();
  return true;
}

}  // namespace plainroot::appearance
