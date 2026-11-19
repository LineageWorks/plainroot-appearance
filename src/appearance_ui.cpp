#include "appearance_ui.hpp"

#include <algorithm>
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
                              VisualizerPreferences visualizer_preferences,
                              std::vector<AudioSourceChoice> audio_sources,
                              std::string* error) {
  wallpapers_ = std::move(wallpapers);
  outputs_ = std::move(outputs);
  visualizer_preferences_ = std::move(visualizer_preferences);
  visualizer_source_choices_.push_back(
      {PLAINROOT_SETTINGS_VISUALIZER_SOURCE_DEFAULT_OUTPUT_MONITOR, {},
       tr("Default output monitor")});
  for (auto& source : audio_sources) {
    const bool duplicate = std::any_of(
        visualizer_source_choices_.begin(), visualizer_source_choices_.end(),
        [&](const AudioSourceChoice& existing) {
          return existing.kind == source.kind &&
                 existing.node_name == source.node_name;
        });
    if (!duplicate) visualizer_source_choices_.push_back(std::move(source));
  }
  if (visualizer_preferences_.state.source_kind !=
          PLAINROOT_SETTINGS_VISUALIZER_SOURCE_DEFAULT_OUTPUT_MONITOR &&
      std::none_of(visualizer_source_choices_.begin(),
                   visualizer_source_choices_.end(), [&](const auto& source) {
                     return source.kind ==
                                visualizer_preferences_.state.source_kind &&
                            source.node_name ==
                                visualizer_preferences_.source_node_name;
                   })) {
    const auto label = format(
        trf("Unavailable audio source: %s"),
        visualizer_preferences_.source_node_name.c_str());
    visualizer_source_choices_.push_back(
        {visualizer_preferences_.state.source_kind,
         visualizer_preferences_.source_node_name, label});
  }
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
  options_v1.text_direction =
      plainroot_i18n_get_layout_direction_for_tag_v1(language_tag) ==
              PLAINROOT_I18N_LAYOUT_DIRECTION_RTL
          ? PLAINROOT_UI_TEXT_RTL
          : PLAINROOT_UI_TEXT_LTR;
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

bool AppearanceUi::add_heading(plainroot_ui_widget* parent, const char* title,
                               const char* description, std::string* error,
                               uint32_t typography) {
  auto* label =
      make_label(context_, title, PLAINROOT_UI_COLOR_ON_SURFACE_V3, typography);
  if (!append(parent, label, error)) return false;
  if (description == nullptr || *description == '\0') return true;
  auto* detail = make_label(context_, description,
                            PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
                            PLAINROOT_UI_LABEL_BODY_MEDIUM);
  return append(parent, detail, error);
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

bool AppearanceUi::build_menus(std::string* error) {
  menu_bindings_.reserve(16);
  theme_menu_ = plainroot_ui_menu_create_v1(context_, nullptr, 0.0F);
  desktop_menu_ = plainroot_ui_menu_create_v1(context_, nullptr, 0.0F);
  source_menu_ = plainroot_ui_menu_create_v1(context_, nullptr, 0.0F);
  palette_strategy_menu_ = plainroot_ui_menu_create_v1(context_, nullptr, 0.0F);
  profile_menu_ = plainroot_ui_menu_create_v1(context_, nullptr, 0.0F);
  if (theme_menu_ == nullptr || desktop_menu_ == nullptr ||
      source_menu_ == nullptr || palette_strategy_menu_ == nullptr ||
      profile_menu_ == nullptr ||
      !append_menu_choice(theme_menu_, ChoiceKind::variant,
                          static_cast<int32_t>(ColorVariant::light),
                          tr("Light"),
                          selection_.variant == ColorVariant::light, error) ||
      !append_menu_choice(theme_menu_, ChoiceKind::variant,
                          static_cast<int32_t>(ColorVariant::dark),
                          tr("Dark"),
                          selection_.variant == ColorVariant::dark, error) ||
      !append_menu_choice(source_menu_, ChoiceKind::source,
                          static_cast<int32_t>(PaletteSource::nord),
                          tr("Nord"),
                          selection_.source == PaletteSource::nord, error) ||
      !append_menu_choice(source_menu_, ChoiceKind::source,
                          static_cast<int32_t>(PaletteSource::solarized),
                          tr("Solarized"),
                          selection_.source == PaletteSource::solarized, error))
    return false;
  if (!wallpapers_.empty() &&
      !append_menu_choice(source_menu_, ChoiceKind::source,
                          static_cast<int32_t>(PaletteSource::wallpaper),
                          tr("Wallpaper image"),
                          selection_.source == PaletteSource::wallpaper,
                          error))
    return false;
  for (const auto& [strategy, label] :
       {std::pair{PaletteStrategy::balanced, tr("Balanced")},
        std::pair{PaletteStrategy::dominant, tr("Dominant colors")},
        std::pair{PaletteStrategy::vivid, tr("Vivid colors")}}) {
    if (!append_menu_choice(palette_strategy_menu_,
                            ChoiceKind::palette_strategy,
                            static_cast<int32_t>(strategy), label,
                            selection_.palette_strategy == strategy, error))
      return false;
  }
  for (const auto& [profile, label] :
       {std::pair{StyleProfile::default_style, tr("Default")},
        std::pair{StyleProfile::retro, tr("Retro")},
        std::pair{StyleProfile::modern, tr("Modern")},
        std::pair{StyleProfile::compact, tr("Compact")}}) {
    if (!append_menu_choice(profile_menu_, ChoiceKind::profile,
                            static_cast<int32_t>(profile), label,
                            selection_.profile == profile, error))
      return false;
  }

  const auto add_submenu = [&](const char* label,
                               plainroot_ui_widget* submenu) {
    auto* item = plainroot_ui_menu_item_create_v1(
        context_, label, length(label), 0.0F, nullptr, nullptr);
    return append(desktop_menu_, item, error) &&
        plainroot_ui_menu_item_set_submenu_v1(item, submenu) ==
            PLAINROOT_UI_RESULT_OK;
  };
  if (!add_submenu(tr("Palette source"), source_menu_) ||
      !add_submenu(tr("Color strategy"), palette_strategy_menu_) ||
      !add_submenu(tr("Style profile"), profile_menu_))
    return false;

  const plainroot_toolkit_app_bar_action_v2 theme_action{
      sizeof(plainroot_toolkit_app_bar_action_v2), 1,
      PLAINROOT_UI_ICON_SETTINGS, tr("Theme options"),
      length(tr("Theme options")), 1, theme_menu_clicked, this};
  if (plainroot_toolkit_navigation_host_set_global_action_v2(
          navigation_host_, &theme_action) != PLAINROOT_TOOLKIT_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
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
  if (!build_menus(error)) return false;

  auto* desktop_page = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 0.0F);
  auto* desktop_scroll =
      plainroot_ui_scroll_area_create_v1(context_, 0.0F, 0.0F, 1.0F);
  auto* desktop_content = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 0.0F);
  auto* display_page = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 0.0F);
  auto* display_scroll =
      plainroot_ui_scroll_area_create_v1(context_, 0.0F, 0.0F, 1.0F);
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

  if (!wallpapers_.empty()) {
    const char* status = tr("Loading wallpaper palette…");
    wallpaper_status_ =
        make_label(context_, status, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
                   PLAINROOT_UI_LABEL_BODY_SMALL);
    const char* preview_accessible = tr("Selected wallpaper preview");
    wallpaper_preview_ = plainroot_ui_image_create_v1(
        context_, 0, 1, 1, 640.0F, 360.0F, PLAINROOT_UI_IMAGE_FIT_CONTAIN,
        preview_accessible, length(preview_accessible), 2.0F);
  }
  auto* preview_card = make_card(context_, PLAINROOT_UI_CARD_ELEVATED);
  auto* preview_content = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 16.0F, 0.0F);
  auto* desktop_split = plainroot_ui_split_pane_create_v1(
      context_, PLAINROOT_UI_AXIS_HORIZONTAL, 0.67F, 620.0F, 340.0F,
      1.0F, 1.0F);
  auto* preview_column = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 1.0F);
  auto* wallpaper_column = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 16.0F, 1.0F);
  auto* wallpaper_image_alignment = plainroot_ui_alignment_create_v1(
      context_, PLAINROOT_UI_ALIGN_CENTER, PLAINROOT_UI_ALIGN_CENTER, 0.0F);
  auto* preview_details = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  theme_name_ = make_label(context_, "", PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                           PLAINROOT_UI_LABEL_HEADLINE_SMALL);
  theme_summary_ = make_label(
      context_, tr("The preview updates as you change these choices."),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, PLAINROOT_UI_LABEL_BODY_MEDIUM);
  auto* apply_button = plainroot_ui_button_create_v1(
      context_, tr("Apply to desktop"), length(tr("Apply to desktop")), 0.0F,
      apply_clicked, this);
  apply_status_ = make_label(
      context_, tr("Settings are unchanged until you apply."),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, PLAINROOT_UI_LABEL_BODY_SMALL);
  if (apply_button != nullptr)
    (void)plainroot_ui_button_set_style_v1(apply_button,
                                           PLAINROOT_UI_BUTTON_STYLE_FILLED);
  if (preview_card == nullptr || preview_content == nullptr ||
      desktop_split == nullptr || preview_column == nullptr ||
      wallpaper_column == nullptr || wallpaper_image_alignment == nullptr ||
      preview_details == nullptr ||
      theme_name_ == nullptr || theme_summary_ == nullptr ||
      apply_button == nullptr || apply_status_ == nullptr ||
      !append(desktop_content, desktop_split, error) ||
      !append(desktop_split, preview_column, error) ||
      !append(desktop_split, wallpaper_column, error) ||
      !append(preview_column, preview_card, error) ||
      !append(preview_card, preview_content, error))
    return false;
  if (wallpaper_preview_ != nullptr) {
    if (!append(preview_content, wallpaper_image_alignment, error) ||
        !append(wallpaper_image_alignment, wallpaper_preview_, error) ||
        !append(preview_content, wallpaper_status_, error))
      return false;
  } else if (!append(preview_content,
                     make_label(context_, tr("No wallpapers found."),
                                PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3),
                     error)) {
    return false;
  }
  if (!append(preview_content, preview_details, error) ||
      !append(preview_details, theme_name_, error) ||
      !append(preview_details, theme_summary_, error))
    return false;

  auto* wallpaper_card = make_card(context_, PLAINROOT_UI_CARD_FILLED);
  auto* wallpaper_content = make_card_content(context_);
  if (wallpaper_card == nullptr || wallpaper_content == nullptr ||
      !append(wallpaper_column, wallpaper_card, error) ||
      !append(wallpaper_card, wallpaper_content, error) ||
      !add_heading(wallpaper_content, tr("Wallpaper"),
                   tr("Choose an image to sample its palette."), error))
    return false;
  if (!wallpapers_.empty()) {
    pictures_scroll_ =
        plainroot_ui_scroll_area_create_v1(context_, 0.0F, 480.0F, 1.0F);
    auto* pictures_content_box = plainroot_ui_box_create_v1(
        context_, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
    bindings_.push_back({this, ChoiceKind::pictures});
    pictures_list_ = plainroot_ui_list_box_create_v1(
        context_, 4.0F, 0.0F, choice_changed, &bindings_.back());
    if (!append(pictures_scroll_, pictures_content_box, error) ||
        !append(pictures_content_box, pictures_list_, error))
      return false;
    for (std::size_t index = 0; index < wallpapers_.size(); ++index) {
      const auto& label = wallpapers_[index].label;
      auto* option = plainroot_ui_list_box_option_create_v1(
          context_, label.c_str(), static_cast<uint32_t>(label.size()),
          static_cast<int32_t>(index), 0.0F);
      if (!append(pictures_list_, option, error)) return false;
    }
    const bool initial_wallpaper_is_unknown =
        has_initial_selection_ && selection_.source == PaletteSource::wallpaper;
    if ((!initial_wallpaper_is_unknown &&
         plainroot_ui_list_box_set_value_v1(pictures_list_, 0) !=
             PLAINROOT_UI_RESULT_OK) ||
        !append(wallpaper_content, pictures_scroll_, error)) {
      set_error(error, "unable to create the scrollable wallpaper list");
      return false;
    }
  }

  auto* colors_card = make_card(context_, PLAINROOT_UI_CARD_FILLED);
  auto* colors_content = make_card_content(context_);
  if (colors_card == nullptr || colors_content == nullptr ||
      !append(preview_column, colors_card, error) ||
      !append(colors_card, colors_content, error) ||
      !add_heading(colors_content, tr("Palette preview"),
                   tr("Compare light and dark color palettes."), error) ||
      !build_color_previews(colors_content, error))
    return false;

  auto* action_alignment = plainroot_ui_alignment_create_v1(
      context_, PLAINROOT_UI_ALIGN_END, PLAINROOT_UI_ALIGN_CENTER, 0.0F);
  auto* action_row = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_HORIZONTAL, 12.0F, 0.0F);
  if (action_alignment == nullptr || action_row == nullptr ||
      !append(desktop_page, action_alignment, error) ||
      !append(action_alignment, action_row, error) ||
      !append(action_row, apply_status_, error) ||
      !append(action_row, apply_button, error))
    return false;

  if (!add_heading(display_page_content, tr("Target monitor"),
                   tr("Choose the monitor for wallpaper and theme changes."),
                   error, PLAINROOT_UI_LABEL_HEADLINE_SMALL))
    return false;
  auto* display_card = make_card(context_, PLAINROOT_UI_CARD_FILLED);
  auto* display_content = make_card_content(context_);
  if (display_card == nullptr || display_content == nullptr ||
      !append(display_page_content, display_card, error) ||
      !append(display_card, display_content, error) ||
      !add_heading(display_content, tr("Target monitor"), nullptr, error))
    return false;
  if (!outputs_.empty()) {
    bindings_.push_back({this, ChoiceKind::output});
    const char* output_accessible = tr("Choose a target monitor");
    output_dropdown_ = plainroot_ui_dropdown_create_v1(
        context_, output_accessible, length(output_accessible), 0.0F,
        choice_changed, &bindings_.back());
    if (!append(display_content, output_dropdown_, error)) return false;
    for (std::size_t index = 0; index < outputs_.size(); ++index) {
      const auto& label = outputs_[index].label;
      auto* option = plainroot_ui_list_box_option_create_v1(
          context_, label.c_str(), static_cast<uint32_t>(label.size()),
          static_cast<int32_t>(index), 0.0F);
      if (!append(output_dropdown_, option, error)) return false;
    }
    if (plainroot_ui_dropdown_set_value_v1(
            output_dropdown_, static_cast<int32_t>(selected_output_)) !=
        PLAINROOT_UI_RESULT_OK) {
      set_error(error, "unable to select the default target monitor");
      return false;
    }
    auto* default_output_button = plainroot_ui_button_create_v1(
        context_, tr("Set selected monitor as default"),
        length(tr("Set selected monitor as default")), 0.0F,
        default_output_clicked, this);
    default_output_status_ = make_label(
        context_, tr("The default monitor is saved for future sessions."),
        PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
        PLAINROOT_UI_LABEL_BODY_SMALL);
    if (default_output_button == nullptr || default_output_status_ == nullptr ||
        !append(display_content, default_output_button, error) ||
        !append(display_content, default_output_status_, error))
      return false;
  } else if (!append(display_content,
                     make_label(context_,
                                tr("No monitor information is available."),
                                PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3),
                     error)) {
    return false;
  }

  if (!build_wallpaper_assignment_controls(display_page_content, error))
    return false;

  if (!outputs_.empty()) {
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
    auto* save_wallpaper_state = plainroot_ui_button_create_v1(
        context_, tr("Save wallpaper effects"),
        length(tr("Save wallpaper effects")), 0.0F,
        save_wallpaper_state_clicked, this);
    wallpaper_state_status_ = make_label(
        context_, tr("Wallpaper settings loaded for this monitor."),
        PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
        PLAINROOT_UI_LABEL_BODY_SMALL);
    auto* effects_actions = plainroot_ui_box_create_v1(
        context_, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
    if (save_wallpaper_state != nullptr)
      (void)plainroot_ui_button_set_style_v1(
          save_wallpaper_state, PLAINROOT_UI_BUTTON_STYLE_FILLED);
    if (effects_card == nullptr || effects_content == nullptr ||
        wallpaper_reactive_switch_ == nullptr ||
        wallpaper_gain_slider_ == nullptr || save_wallpaper_state == nullptr ||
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
        !append(effects_actions, save_wallpaper_state, error))
      return false;
  }

  if (!build_visualizer_page(error)) return false;

  if (!add_page(desktop_page, 1, tr("Desktop"), PLAINROOT_UI_ICON_HOME,
                error) ||
      !add_page(display_page, 2, tr("Display"), PLAINROOT_UI_ICON_INFO, error))
    return false;
  const plainroot_toolkit_app_bar_action_v2 desktop_action{
      sizeof(plainroot_toolkit_app_bar_action_v2), 2,
      PLAINROOT_UI_ICON_MORE, tr("Desktop options"),
      length(tr("Desktop options")), 1, desktop_menu_clicked, this};
  if (plainroot_toolkit_navigation_host_set_destination_actions_v2(
          navigation_host_, 1, &desktop_action, 1) !=
      PLAINROOT_TOOLKIT_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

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
