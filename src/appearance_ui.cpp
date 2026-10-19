#include "appearance_ui.hpp"
#include "i18n.hpp"

#include <string_view>
#include <utility>

namespace plainroot::appearance {
namespace {

void set_error(std::string* error, std::string_view message) {
  if (error != nullptr) *error = message;
}

uint32_t length(const char* value) {
  return static_cast<uint32_t>(std::string_view(value).size());
}

}  // namespace

AppearanceUi::~AppearanceUi() {
  if (app_bar_ != nullptr) plainroot_toolkit_app_bar_destroy(app_bar_);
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
  for (std::size_t index = 0; index < outputs_.size(); ++index) {
    if (!outputs_[index].is_default) continue;
    selected_output_ = index;
    break;
  }
  const auto theme = make_ui_theme(selection_);
  plainroot_ui_context_options_v1 options_v1{};
  options_v1.struct_size = sizeof(options_v1);
  options_v1.font_data = nullptr;
  options_v1.font_data_size = 0;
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
  context_ = plainroot_toolkit_ui_context_create_with_fonts_v1(fonts,
                                                                &options_v5);
  plainroot_toolkit_font_set_destroy(fonts);
  if (context_ == nullptr) {
    set_error(error, "unable to create the appearance UI context");
    return false;
  }
  return build(error);
}

bool AppearanceUi::append(plainroot_ui_widget* parent, plainroot_ui_widget* child,
                          std::string* error) {
  if (parent != nullptr && child != nullptr &&
      plainroot_ui_widget_add_child_v1(parent, child) == PLAINROOT_UI_RESULT_OK)
    return true;
  set_error(error, "unable to assemble the appearance controls");
  return false;
}

bool AppearanceUi::add_heading(plainroot_ui_widget* parent, const char* title,
                               const char* description, std::string* error) {
  auto* label = plainroot_ui_label_create_v1(
      context_, title, length(title), PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  if (!append(parent, label, error)) return false;
  if (description == nullptr || *description == '\0') return true;
  auto* detail = plainroot_ui_label_create_v1(
      context_, description, length(description),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
  return append(parent, detail, error);
}

bool AppearanceUi::build(std::string* error) {
  bindings_.reserve(6);
  const char* title = tr("PlainrootDE Appearance");
  plainroot_toolkit_app_bar_options_v1 app_bar_options{};
  app_bar_options.struct_size = sizeof(app_bar_options);
  app_bar_options.title_utf8 = title;
  app_bar_options.title_length = length(title);
  if (plainroot_toolkit_app_bar_create_v1(context_, &app_bar_options,
                                           &app_bar_) !=
      PLAINROOT_TOOLKIT_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }
  auto* screen = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* scroll = plainroot_ui_scroll_area_create_v1(context_, 0.0F, 0.0F, 1.0F);
  auto* page = plainroot_ui_padding_create_v1(context_, 24.0F, 22.0F,
                                             24.0F, 28.0F, 1.0F);
  auto* root = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 20.0F, 1.0F);
  if (!append(screen, plainroot_toolkit_app_bar_get_widget_v1(app_bar_), error) ||
      !append(screen, scroll, error) || !append(scroll, page, error) ||
      !append(page, root, error))
    return false;
  const char* introduction =
      tr("Build a desktop theme from a palette, wallpaper, and style.");
  auto* introduction_label = plainroot_ui_label_create_v1(
      context_, introduction, length(introduction),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
  if (!append(root, introduction_label, error)) return false;

  auto* settings = plainroot_ui_grid_create_v1(context_, 2, 16.0F, 14.0F, 0.0F);
  if (!append(root, settings, error)) return false;
  auto make_section = [&](const char* title) -> plainroot_ui_widget* {
    auto* padding = plainroot_ui_padding_create_v1(
        context_, 12.0F, 12.0F, 12.0F, 12.0F, 0.0F);
    auto* content = plainroot_ui_box_create_v1(
        context_, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
    if (!append(settings, padding, error) || !append(padding, content, error) ||
        !add_heading(content, title, nullptr, error))
      return nullptr;
    return content;
  };

  auto* source_section = make_section(tr("Palette source"));
  if (source_section == nullptr) return false;
  bindings_.push_back({this, ChoiceKind::source});
  const char* source_accessible = tr("Choose a palette source");
  source_dropdown_ = plainroot_ui_dropdown_create_v1(
      context_, source_accessible, length(source_accessible), 0.0F, choice_changed,
      &bindings_.back());
  if (!append(source_section, source_dropdown_, error)) return false;
  for (const auto& [source, label] : {
           std::pair{PaletteSource::nord, tr("Nord")},
           std::pair{PaletteSource::solarized, tr("Solarized")}}) {
    auto* option = plainroot_ui_list_box_option_create_v1(
        context_, label, length(label), static_cast<int32_t>(source), 0.0F);
    if (!append(source_dropdown_, option, error)) return false;
  }
  if (!wallpapers_.empty()) {
    auto* option = plainroot_ui_list_box_option_create_v1(
        context_, tr("Wallpaper image"), length(tr("Wallpaper image")), 3,
        0.0F);
    if (!append(source_dropdown_, option, error)) return false;
    if (!has_initial_selection_) {
      selection_.source = PaletteSource::wallpaper;
      selection_.wallpaper_label = wallpapers_.front().label;
    }
  }
  if (plainroot_ui_dropdown_set_value_v1(
          source_dropdown_, static_cast<int32_t>(selection_.source)) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, "unable to select the initial palette source");
    return false;
  }

  bindings_.push_back({this, ChoiceKind::palette_strategy});
  const char* strategy_accessible =
      tr("Choose a palette generation strategy");
  palette_strategy_dropdown_ = plainroot_ui_dropdown_create_v1(
      context_, strategy_accessible, length(strategy_accessible), 0.0F,
      choice_changed, &bindings_.back());
  if (!append(source_section, palette_strategy_dropdown_, error)) return false;
  for (const auto& [strategy, label] : {
           std::pair{PaletteStrategy::balanced, tr("Balanced")},
           std::pair{PaletteStrategy::dominant, tr("Dominant colors")},
           std::pair{PaletteStrategy::vivid, tr("Vivid colors")}}) {
    auto* option = plainroot_ui_list_box_option_create_v1(
        context_, label, length(label), static_cast<int32_t>(strategy), 0.0F);
    if (!append(palette_strategy_dropdown_, option, error)) return false;
  }
  if (plainroot_ui_dropdown_set_value_v1(
          palette_strategy_dropdown_,
          static_cast<int32_t>(selection_.palette_strategy)) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, "unable to select the initial palette strategy");
    return false;
  }
  auto* strategy_help = plainroot_ui_label_create_v1(
      context_,
      tr("Controls how colors are ranked when sampling wallpaper images."),
      length(tr("Controls how colors are ranked when sampling wallpaper images.")),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
  if (!append(source_section, strategy_help, error)) return false;

  auto* profile_section = make_section(tr("Style profile"));
  if (profile_section == nullptr) return false;
  bindings_.push_back({this, ChoiceKind::profile});
  const char* profile_accessible = tr("Choose a style profile");
  profile_dropdown_ = plainroot_ui_dropdown_create_v1(
      context_, profile_accessible, length(profile_accessible), 0.0F, choice_changed,
      &bindings_.back());
  if (!append(profile_section, profile_dropdown_, error)) return false;
  for (const auto& [profile, label] : {
           std::pair{StyleProfile::default_style, tr("Default")},
           std::pair{StyleProfile::retro, tr("Retro")},
           std::pair{StyleProfile::modern, tr("Modern")},
           std::pair{StyleProfile::compact, tr("Compact")}}) {
    auto* option = plainroot_ui_list_box_option_create_v1(
        context_, label, length(label), static_cast<int32_t>(profile), 0.0F);
    if (!append(profile_dropdown_, option, error)) return false;
  }
  if (plainroot_ui_dropdown_set_value_v1(
          profile_dropdown_, static_cast<int32_t>(selection_.profile)) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, "unable to select the initial style profile");
    return false;
  }

  auto* output_section = make_section(tr("Target monitor"));
  if (output_section == nullptr) return false;
  if (!outputs_.empty()) {
    bindings_.push_back({this, ChoiceKind::output});
    const char* output_accessible = tr("Choose a target monitor");
    output_dropdown_ = plainroot_ui_dropdown_create_v1(
        context_, output_accessible, length(output_accessible), 0.0F, choice_changed,
        &bindings_.back());
    if (!append(output_section, output_dropdown_, error)) return false;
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
    default_output_status_ = plainroot_ui_label_create_v1(
        context_, tr("The default monitor is saved for future sessions."),
        length(tr("The default monitor is saved for future sessions.")),
        PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
    if (default_output_button == nullptr || default_output_status_ == nullptr ||
        !append(output_section, default_output_button, error) ||
        !append(output_section, default_output_status_, error))
      return false;
  } else {
    const char* unavailable_text = tr("No monitor information is available.");
    auto* unavailable = plainroot_ui_label_create_v1(
        context_, unavailable_text, length(unavailable_text),
        PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
    if (!append(output_section, unavailable, error)) return false;
  }

  auto* variant_section = make_section(tr("Color variant"));
  if (variant_section == nullptr) return false;
  bindings_.push_back({this, ChoiceKind::variant});
  variants_ = plainroot_ui_radio_group_create_v1(
      context_, 8.0F, 0.0F, choice_changed, &bindings_.back());
  if (!append(variant_section, variants_, error)) return false;
  for (const auto& [variant, label] : {
           std::pair{ColorVariant::light, tr("Light")},
           std::pair{ColorVariant::dark, tr("Dark")}}) {
    auto* option = plainroot_ui_radio_button_create_v1(
        context_, label, length(label), static_cast<int32_t>(variant), 0.0F);
    if (!append(variants_, option, error)) return false;
  }
  if (plainroot_ui_radio_group_set_value_v1(
          variants_, static_cast<int32_t>(selection_.variant)) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, "unable to select the initial color variant");
    return false;
  }

  auto* generated = plainroot_ui_box_create_v1(
      context_, PLAINROOT_UI_AXIS_VERTICAL, 6.0F, 0.0F);
  if (!append(root, generated, error) ||
      !add_heading(generated, tr("Generated theme"),
                   tr("The preview updates as you change these choices."), error))
    return false;
  theme_name_ = plainroot_ui_label_create_v1(
      context_, "", 0, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  theme_id_ = plainroot_ui_label_create_v1(
      context_, "", 0, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
  output_summary_ = plainroot_ui_label_create_v1(
      context_, "", 0, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
  auto* apply_button = plainroot_ui_button_create_v1(
      context_, tr("Apply to desktop"), length(tr("Apply to desktop")), 0.0F,
      apply_clicked, this);
  if (apply_button == nullptr ||
      plainroot_ui_button_set_style_v1(
          apply_button, PLAINROOT_UI_BUTTON_STYLE_RAISED) !=
          PLAINROOT_UI_RESULT_OK) {
    set_error(error, "unable to create the apply-to-desktop button");
    return false;
  }
  apply_status_ = plainroot_ui_label_create_v1(
      context_, tr("Settings are unchanged until you apply."),
      length(tr("Settings are unchanged until you apply.")),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
  if (!append(generated, theme_name_, error) ||
      !append(generated, theme_id_, error) ||
      !append(generated, output_summary_, error))
    return false;
  if (!build_contrast_previews(generated, error)) return false;
  if (!append(generated, apply_button, error) ||
      !append(generated, apply_status_, error))
    return false;

  if (!wallpapers_.empty()) {
    if (!add_heading(root, tr("Wallpaper preview"), nullptr, error)) return false;
    const char* status = tr("Loading wallpaper palette…");
    wallpaper_status_ = plainroot_ui_label_create_v1(
        context_, status, length(status), PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
    wallpaper_preview_ = plainroot_ui_image_create_v1(
        context_, 0, 1, 1, 480.0F, 240.0F, PLAINROOT_UI_IMAGE_FIT_CONTAIN,
        tr("Selected wallpaper preview"),
        length(tr("Selected wallpaper preview")), 0.0F);
    auto* centered_preview = plainroot_ui_alignment_create_v1(
        context_, PLAINROOT_UI_ALIGN_CENTER, PLAINROOT_UI_ALIGN_START, 0.0F);
    if (!append(centered_preview, wallpaper_preview_, error) ||
        !append(root, centered_preview, error) ||
        !append(root, wallpaper_status_, error) ||
        !add_heading(root, tr("Pictures"),
                     tr("Choose an image to sample its palette."),
                     error))
      return false;

    pictures_scroll_ = plainroot_ui_scroll_area_create_v1(
        context_, 0.0F, 210.0F, 0.0F);
    auto* pictures_content = plainroot_ui_box_create_v1(
        context_, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
    bindings_.push_back({this, ChoiceKind::pictures});
    pictures_list_ = plainroot_ui_list_box_create_v1(
        context_, 4.0F, 0.0F, choice_changed, &bindings_.back());
    if (!append(pictures_scroll_, pictures_content, error) ||
        !append(pictures_content, pictures_list_, error))
      return false;
    for (std::size_t index = 0; index < wallpapers_.size(); ++index) {
      const auto& label = wallpapers_[index].label;
      auto* option = plainroot_ui_list_box_option_create_v1(
          context_, label.c_str(), static_cast<uint32_t>(label.size()),
          static_cast<int32_t>(index), 0.0F);
      if (!append(pictures_list_, option, error)) return false;
    }
    const bool initial_wallpaper_is_unknown =
        has_initial_selection_ &&
        selection_.source == PaletteSource::wallpaper;
    if ((!initial_wallpaper_is_unknown &&
         plainroot_ui_list_box_set_value_v1(pictures_list_, 0) !=
             PLAINROOT_UI_RESULT_OK) ||
        !append(root, pictures_scroll_, error)) {
      set_error(error, "unable to create the scrollable wallpaper list");
      return false;
    }
  } else {
    const char* empty_message = tr(
        "No PNG or JPEG wallpapers found in Pictures or /usr/share/backgrounds.");
    auto* empty_label = plainroot_ui_label_create_v1(
        context_, empty_message, length(empty_message),
        PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
    if (!append(root, empty_label, error)) return false;
  }

  if (plainroot_ui_context_set_root_v1(context_, screen) !=
      PLAINROOT_UI_RESULT_OK) {
    set_error(error, "unable to set the appearance screen content");
    return false;
  }
  update_preview();
  return true;
}
}  // namespace plainroot::appearance
