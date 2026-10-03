#include "appearance_ui.hpp"

#include <fstream>
#include <iterator>
#include <string_view>
#include <utility>

namespace lattice::appearance {
namespace {

void set_error(std::string* error, std::string_view message) {
  if (error != nullptr) *error = message;
}

uint32_t length(const char* value) {
  return static_cast<uint32_t>(std::string_view(value).size());
}

}  // namespace

AppearanceUi::~AppearanceUi() {
  if (context_ != nullptr) lattice_ui_context_destroy(context_);
}

bool AppearanceUi::initialize(const std::string& font_path,
                              std::string* error) {
  std::ifstream font(font_path, std::ios::binary);
  if (!font) {
    if (error != nullptr) *error = "unable to open the UI font: " + font_path;
    return false;
  }
  font_data_.assign(std::istreambuf_iterator<char>(font),
                    std::istreambuf_iterator<char>());
  if (font_data_.empty()) {
    set_error(error, "the UI font file is empty");
    return false;
  }

  auto theme = make_ui_theme(selection_);
  lattice_ui_context_options_v1 options{};
  options.struct_size = sizeof(options);
  options.theme = &theme;
  options.font_data = font_data_.data();
  options.font_data_size = font_data_.size();
  options.text_direction = LATTICE_UI_TEXT_LTR;
  options.language = "en-US";
  context_ = lattice_ui_context_create_v1(&options);
  if (context_ == nullptr) {
    set_error(error, "unable to create the appearance UI context");
    return false;
  }
  return build(error);
}

bool AppearanceUi::append(lattice_ui_widget* parent, lattice_ui_widget* child,
                          std::string* error) {
  if (parent != nullptr && child != nullptr &&
      lattice_ui_widget_add_child_v1(parent, child) == LATTICE_UI_RESULT_OK)
    return true;
  set_error(error, "unable to assemble the appearance controls");
  return false;
}

bool AppearanceUi::add_heading(lattice_ui_widget* parent, const char* title,
                               const char* description, std::string* error) {
  auto* label = lattice_ui_label_create_v1(
      context_, title, length(title), LATTICE_UI_COLOR_TEXT_PRIMARY, 0.0F);
  if (!append(parent, label, error)) return false;
  if (description == nullptr || *description == '\0') return true;
  auto* detail = lattice_ui_label_create_v1(
      context_, description, length(description),
      LATTICE_UI_COLOR_TEXT_SECONDARY, 0.0F);
  return append(parent, detail, error);
}

bool AppearanceUi::build(std::string* error) {
  bindings_.reserve(3);
  auto* scroll = lattice_ui_scroll_area_create_v1(context_, 0.0F, 0.0F, 1.0F);
  auto* root = lattice_ui_box_create_v1(
      context_, LATTICE_UI_AXIS_VERTICAL, 16.0F, 1.0F);
  if (!append(scroll, root, error) ||
      !add_heading(root, "Lattice Appearance",
                   "Generate a theme from a palette and a style profile. "
                   "Choose a variant to preview it live.", error))
    return false;

  if (!add_heading(root, "Palette source", nullptr, error)) return false;
  bindings_.push_back({this, ChoiceKind::source});
  sources_ = lattice_ui_list_box_create_v1(
      context_, 6.0F, 0.0F, choice_changed, &bindings_.back());
  if (!append(root, sources_, error)) return false;
  for (const auto& [source, label] : {
           std::pair{PaletteSource::nord, "Nord"},
           std::pair{PaletteSource::solarized, "Solarized"}}) {
    auto* option = lattice_ui_list_box_option_create_v1(
        context_, label, length(label), static_cast<int32_t>(source), 0.0F);
    if (!append(sources_, option, error)) return false;
  }
  if (lattice_ui_list_box_set_value_v1(
          sources_, static_cast<int32_t>(selection_.source)) !=
      LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to select the initial palette");
    return false;
  }

  if (!add_heading(root, "Style profile", nullptr, error)) return false;
  bindings_.push_back({this, ChoiceKind::profile});
  profiles_ = lattice_ui_list_box_create_v1(
      context_, 6.0F, 0.0F, choice_changed, &bindings_.back());
  if (!append(root, profiles_, error)) return false;
  for (const auto& [profile, label] : {
           std::pair{StyleProfile::default_style, "Default"},
           std::pair{StyleProfile::retro, "Retro"},
           std::pair{StyleProfile::modern, "Modern"},
           std::pair{StyleProfile::compact, "Compact"}}) {
    auto* option = lattice_ui_list_box_option_create_v1(
        context_, label, length(label), static_cast<int32_t>(profile), 0.0F);
    if (!append(profiles_, option, error)) return false;
  }
  if (lattice_ui_list_box_set_value_v1(
          profiles_, static_cast<int32_t>(selection_.profile)) !=
      LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to select the initial style profile");
    return false;
  }

  if (!add_heading(root, "Color variant", nullptr, error)) return false;
  bindings_.push_back({this, ChoiceKind::variant});
  variants_ = lattice_ui_radio_group_create_v1(
      context_, 8.0F, 0.0F, choice_changed, &bindings_.back());
  if (!append(root, variants_, error)) return false;
  for (const auto& [variant, label] : {
           std::pair{ColorVariant::light, "Light"},
           std::pair{ColorVariant::dark, "Dark"}}) {
    auto* option = lattice_ui_radio_button_create_v1(
        context_, label, length(label), static_cast<int32_t>(variant), 0.0F);
    if (!append(variants_, option, error)) return false;
  }
  if (lattice_ui_radio_group_set_value_v1(
          variants_, static_cast<int32_t>(selection_.variant)) !=
      LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to select the initial color variant");
    return false;
  }

  if (!add_heading(root, "Generated theme preview",
                   "The semantic UI colors update with your selection.",
                   error))
    return false;
  theme_name_ = lattice_ui_label_create_v1(
      context_, "", 0, LATTICE_UI_COLOR_TEXT_PRIMARY, 0.0F);
  theme_id_ = lattice_ui_label_create_v1(
      context_, "", 0, LATTICE_UI_COLOR_TEXT_SECONDARY, 0.0F);
  if (!append(root, theme_name_, error) || !append(root, theme_id_, error) ||
      lattice_ui_context_set_root_v1(context_, scroll) !=
          LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to set the appearance screen content");
    return false;
  }
  update_preview();
  return true;
}

void AppearanceUi::choice_changed(void* user_data,
                                  lattice_ui_widget* widget) {
  auto* binding = static_cast<ChoiceBinding*>(user_data);
  auto& owner = *binding->owner;
  int32_t value = 0;
  uint32_t has_value = 0;
  if (binding->kind == ChoiceKind::source) {
    if (lattice_ui_list_box_get_value_v1(widget, &value, &has_value) ==
            LATTICE_UI_RESULT_OK && has_value != 0)
      owner.selection_.source = static_cast<PaletteSource>(value);
  } else if (binding->kind == ChoiceKind::profile) {
    if (lattice_ui_list_box_get_value_v1(widget, &value, &has_value) ==
            LATTICE_UI_RESULT_OK && has_value != 0)
      owner.selection_.profile = static_cast<StyleProfile>(value);
  } else if (lattice_ui_radio_group_get_value_v1(widget, &value,
                                                  &has_value) ==
                 LATTICE_UI_RESULT_OK && has_value != 0) {
    owner.selection_.variant = static_cast<ColorVariant>(value);
  }
  owner.update_preview();
}

void AppearanceUi::update_preview() {
  const auto theme = make_ui_theme(selection_);
  (void)lattice_ui_context_set_theme_v1(context_, &theme);
  const auto label = generated_theme_label(selection_);
  const auto id = "Theme ID: " + generated_theme_id(selection_);
  (void)lattice_ui_widget_set_text_v1(theme_name_, label.c_str(),
                                      static_cast<uint32_t>(label.size()));
  (void)lattice_ui_widget_set_text_v1(theme_id_, id.c_str(),
                                      static_cast<uint32_t>(id.size()));
}

}  // namespace lattice::appearance
