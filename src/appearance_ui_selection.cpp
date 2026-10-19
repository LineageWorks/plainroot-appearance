#include "appearance_ui.hpp"
#include "i18n.hpp"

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

void AppearanceUi::choice_changed(void* user_data,
                                  plainroot_ui_widget* widget) {
  auto* binding = static_cast<ChoiceBinding*>(user_data);
  auto& owner = *binding->owner;
  int32_t value = 0;
  uint32_t has_value = 0;
  if (binding->kind == ChoiceKind::source) {
    if (plainroot_ui_dropdown_get_value_v1(widget, &value, &has_value) ==
            PLAINROOT_UI_RESULT_OK && has_value != 0) {
      if (value == 1 || value == 2) {
        owner.selection_.source = static_cast<PaletteSource>(value);
      } else if (value == 3 && !owner.wallpapers_.empty()) {
        owner.selection_.source = PaletteSource::wallpaper;
        owner.selection_.wallpaper_label =
            owner.wallpapers_[owner.selected_wallpaper_].label;
        owner.selected_wallpaper_palette_ready_ = false;
        if (owner.wallpaper_request_)
          owner.wallpaper_request_(owner.selected_wallpaper_);
      }
    }
  } else if (binding->kind == ChoiceKind::profile) {
    if (plainroot_ui_dropdown_get_value_v1(widget, &value, &has_value) ==
            PLAINROOT_UI_RESULT_OK && has_value != 0)
      owner.selection_.profile = static_cast<StyleProfile>(value);
  } else if (binding->kind == ChoiceKind::palette_strategy) {
    if (plainroot_ui_dropdown_get_value_v1(widget, &value, &has_value) ==
            PLAINROOT_UI_RESULT_OK && has_value != 0) {
      owner.selection_.palette_strategy = static_cast<PaletteStrategy>(value);
      if (owner.selection_.source == PaletteSource::wallpaper) {
        owner.selected_wallpaper_palette_ready_ = false;
        owner.selection_.wallpaper_palette_size = 0;
        if (owner.wallpaper_request_)
          owner.wallpaper_request_(owner.selected_wallpaper_);
      }
    }
  } else if (binding->kind == ChoiceKind::output) {
    if (plainroot_ui_dropdown_get_value_v1(widget, &value, &has_value) ==
            PLAINROOT_UI_RESULT_OK && has_value != 0 && value >= 0 &&
        static_cast<std::size_t>(value) < owner.outputs_.size())
      owner.selected_output_ = static_cast<std::size_t>(value);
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
      (void)plainroot_ui_dropdown_set_value_v1(owner.source_dropdown_, 3);
      if (owner.wallpaper_request_)
        owner.wallpaper_request_(owner.selected_wallpaper_);
    }
  } else if (plainroot_ui_radio_group_get_value_v1(widget, &value,
                                                  &has_value) ==
                 PLAINROOT_UI_RESULT_OK && has_value != 0) {
    owner.selection_.variant = static_cast<ColorVariant>(value);
  }
  owner.update_preview();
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
    (void)plainroot_ui_dropdown_set_value_v1(source_dropdown_, 3);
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
    const auto filename = wallpapers_[index].path.filename().string();
    // TRANSLATORS: %1$llu is the sampled color count; %2$s is the image filename.
    const char* pattern = plainroot_i18n_ngettext_v1(
        "plainroot-appearance", "Sampled %1$llu distinct color from %2$s",
        "Sampled %1$llu distinct colors from %2$s", palette.count);
    const auto message = format(pattern,
                                static_cast<unsigned long long>(palette.count),
                                filename.c_str());
    set_wallpaper_status(index, message);
  } else {
    set_wallpaper_status(index,
                         tr("Preview loaded; select it to sample its palette."));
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
    const auto theme = make_ui_theme(selection_);
    (void)plainroot_ui_context_set_theme_v3(context_, &theme);
  }

  const auto label = generated_theme_label(selection_);
  const auto id = format(trf("Theme ID: %s"),
                         generated_theme_id(selection_).c_str());
  if (theme_name_ != nullptr && theme_id_ != nullptr) {
    (void)plainroot_ui_widget_set_text_v1(theme_name_, label.c_str(),
                                        static_cast<uint32_t>(label.size()));
    (void)plainroot_ui_widget_set_text_v1(theme_id_, id.c_str(),
                                        static_cast<uint32_t>(id.size()));
  }
  if (output_summary_ != nullptr && selected_output_ < outputs_.size()) {
    const std::string summary = selection_.source == PaletteSource::wallpaper
        ? tr("Apply changes the wallpaper.")
        : tr("Apply keeps the wallpaper.");
    (void)plainroot_ui_widget_set_text_v1(
        output_summary_, summary.c_str(), static_cast<uint32_t>(summary.size()));
  }
  update_contrast_previews();
}

}  // namespace plainroot::appearance
