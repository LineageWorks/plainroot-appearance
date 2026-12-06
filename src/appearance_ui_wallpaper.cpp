#include "appearance_ui.hpp"

#include <plainroot/render/canvas.hpp>
#include <plainroot/ui/content.h>
#include <plainroot/ui/style.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <string_view>

#include "i18n.hpp"

namespace plainroot::appearance {

void AppearanceUi::accept_thumbnail(std::size_t index,
                                    plainroot_render_image_id image,
                                    uint32_t width, uint32_t height) {
  auto& thumbnail = thumbnails_.at(index);
  thumbnail.image = image;
  thumbnail.width = width;
  thumbnail.height = height;
}

void AppearanceUi::reset_window_images() {
  if (wallpaper_preview_ != nullptr)
    (void)plainroot_ui_image_set_resource_v1(wallpaper_preview_, 0, 1, 1);
  for (auto& thumbnail : thumbnails_) {
    thumbnail.image = 0;
    thumbnail.requested = false;
  }
}

int AppearanceUi::render_thumbnail(void* user_data,
                                   const plainroot_ui_rect_v1* bounds,
                                   const plainroot_ui_theme_v1*,
                                   plainroot_render_command_list_v2* commands) {
  auto& thumbnail = *static_cast<Thumbnail*>(user_data);
  auto& owner = *thumbnail.owner;
  if (!thumbnail.requested && owner.thumbnail_request_) {
    thumbnail.requested = true;
    owner.thumbnail_request_(thumbnail.index);
  }
  if (thumbnail.image == 0) return 1;

  if (thumbnail.width == 0 || thumbnail.height == 0) return 1;
  constexpr float inset = 6.0F;
  const float width = std::min(bounds->width - 2.0F * inset, 110.0F);
  const float height = width * (9.0F / 16.0F);
  if (width <= 0.0F || height > bounds->height - 30.0F) return 1;
  const float aspect = static_cast<float>(thumbnail.width) / thumbnail.height;
  constexpr float tile_aspect = 16.0F / 9.0F;
  const float u = std::min(1.0F, tile_aspect / aspect);
  const float v = std::min(1.0F, aspect / tile_aspect);
  plainroot::render::Canvas2D canvas(
      commands, {bounds->x, bounds->y, bounds->width, bounds->height});
  return canvas.draw_image(thumbnail.image,
                           {bounds->x + (bounds->width - width) * 0.5F,
                            bounds->y + inset, width, height},
                           {1, 1, 1, 1},
                           {(1 - u) * 0.5F, (1 - v) * 0.5F,
                            (1 + u) * 0.5F, (1 + v) * 0.5F}) && canvas.finish();

}

namespace {

enum class AssignmentChoice : int32_t {
  keep = 0,
  selected_image = 1,
  solid_color = 2,
  clear = 3,
};

uint32_t length(const char* value) {
  return static_cast<uint32_t>(std::string_view(value).size());
}

void set_error(std::string* error, const char* message) {
  if (error != nullptr) *error = message;
}

bool valid_solid_color(std::string_view value) {
  if (value.size() != 7 || value.front() != '#') return false;
  for (const unsigned char character : value.substr(1))
    if (!std::isxdigit(character)) return false;
  return true;
}

}  // namespace

bool AppearanceUi::build_wallpaper_assignment_controls(
    plainroot_ui_widget* parent, std::string* error) {
  auto* card =
      plainroot_ui_card_create_v1(context_, PLAINROOT_UI_CARD_FILLED, 0.0F);
  auto* content =
      plainroot_ui_box_create_v1(context_, PLAINROOT_UI_AXIS_VERTICAL, 8.0F,
                                 0.0F);
  if (card == nullptr || content == nullptr ||
      !append(parent, card, error) || !append(card, content, error) ||
      !add_heading(
          content, tr("Wallpaper assignment"),
          tr("Change the wallpaper for this monitor."),
          error))
    return false;

  wallpaper_assignment_dropdown_ = plainroot_ui_dropdown_create_v1(
      context_, tr("Wallpaper assignment"),
      length(tr("Wallpaper assignment")), 0.0F,
      wallpaper_assignment_edited, this);
  wallpaper_assignment_color_field_ = plainroot_ui_text_field_create_v1(
      context_, wallpaper_state_solid_color_.c_str(),
      static_cast<uint32_t>(wallpaper_state_solid_color_.size()),
      tr("Solid color (#RRGGBB)"), length(tr("Solid color (#RRGGBB)")), 7,
      0.0F, wallpaper_assignment_edited, this);
  wallpaper_assignment_status_ = plainroot_ui_rich_text_create_v1(
      context_, 0.0F, 0.0F);
  wallpaper_assignment_apply_button_ = plainroot_ui_button_create_v1(
      context_, tr("Apply wallpaper assignment"),
      length(tr("Apply wallpaper assignment")), 0.0F,
      apply_wallpaper_assignment_clicked, this);
  if (wallpaper_assignment_dropdown_ == nullptr ||
      wallpaper_assignment_color_field_ == nullptr ||
      wallpaper_assignment_status_ == nullptr ||
      wallpaper_assignment_apply_button_ == nullptr) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }

  if (plainroot_ui_button_set_style_v1(
          wallpaper_assignment_apply_button_,
          PLAINROOT_UI_BUTTON_STYLE_FILLED) != PLAINROOT_UI_RESULT_OK) {
    set_error(error, tr("Unable to assemble the appearance controls."));
    return false;
  }
  const auto add_option = [&](AssignmentChoice value, const char* label) {
    auto* option = plainroot_ui_list_box_option_create_v1(
        context_, label, length(label), static_cast<int32_t>(value), 0.0F);
    return append(wallpaper_assignment_dropdown_, option, error);
  };
  if (!add_option(AssignmentChoice::keep, tr("Keep current assignment")) ||
      !add_option(AssignmentChoice::selected_image, tr("Use the selected image")) ||
      !add_option(AssignmentChoice::solid_color, tr("Use a solid color")) ||
      !add_option(AssignmentChoice::clear, tr("Clear to black")) ||
      plainroot_ui_dropdown_set_value_v1(
          wallpaper_assignment_dropdown_,
          static_cast<int32_t>(AssignmentChoice::keep)) !=
          PLAINROOT_UI_RESULT_OK ||
      !append(content, wallpaper_assignment_dropdown_, error) ||
      !append(content, wallpaper_assignment_color_field_, error) ||
      !append(content, wallpaper_assignment_status_, error) ||
      !append_end_action(content, wallpaper_assignment_apply_button_, error))
    return false;
  (void)plainroot_ui_widget_set_visible_v1(wallpaper_assignment_color_field_, 0);
  return true;
}

void AppearanceUi::wallpaper_assignment_edited(void* user_data,
                                                plainroot_ui_widget*) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner == nullptr || owner->loading_wallpaper_state_) return;

  int32_t choice = 0;
  uint32_t has_choice = 0;
  if (owner->wallpaper_assignment_dropdown_ == nullptr ||
      plainroot_ui_dropdown_get_value_v1(
          owner->wallpaper_assignment_dropdown_, &choice, &has_choice) !=
          PLAINROOT_UI_RESULT_OK ||
      has_choice == 0) {
    owner->set_wallpaper_assignment_status(
        tr("Choose an assignment preview; the saved wallpaper stays unchanged until you apply it."));
    return;
  }

  (void)plainroot_ui_widget_set_visible_v1(
      owner->wallpaper_assignment_color_field_,
      choice == static_cast<int32_t>(AssignmentChoice::solid_color));
  switch (static_cast<AssignmentChoice>(choice)) {
    case AssignmentChoice::selected_image:
      owner->set_wallpaper_assignment_status(
          tr("The selected image will be assigned when you apply it."));
      break;
    case AssignmentChoice::solid_color: {
      const char* color = nullptr;
      uint32_t color_length = 0;
      if (owner->wallpaper_assignment_color_field_ != nullptr &&
          plainroot_ui_text_field_get_text_v1(
              owner->wallpaper_assignment_color_field_, &color,
              &color_length) == PLAINROOT_UI_RESULT_OK &&
          color != nullptr && color_length > 0) {
        const std::string value(color, color_length);
        const auto status = format(
            trf("Solid color preview: %s. Apply to save it."), value.c_str());
        owner->set_wallpaper_assignment_status(status);
      } else {
        owner->set_wallpaper_assignment_status(
            tr("Enter a solid color in #RRGGBB format."));
      }
      break;
    }
    case AssignmentChoice::clear:
      owner->set_wallpaper_assignment_status(
          tr("This monitor will show black after you apply the assignment."));
      break;
    case AssignmentChoice::keep:
    default:
      owner->set_wallpaper_assignment_status(
          tr("The current wallpaper assignment will be kept."));
      break;
  }
}

void AppearanceUi::apply_wallpaper_assignment_clicked(
    void* user_data, plainroot_ui_widget*) {
  auto* owner = static_cast<AppearanceUi*>(user_data);
  if (owner != nullptr && owner->wallpaper_assignment_apply_request_)
    owner->wallpaper_assignment_apply_request_();
}

bool AppearanceUi::wallpaper_assignment_for_apply(
    WallpaperAssignmentPreview* preview, std::string* error) const {
  if (preview == nullptr || !wallpaper_state_ready_ ||
      wallpaper_assignment_dropdown_ == nullptr ||
      wallpaper_assignment_color_field_ == nullptr) {
    set_error(error, tr("Wallpaper settings are unavailable for this monitor."));
    return false;
  }

  int32_t choice = 0;
  uint32_t has_choice = 0;
  if (plainroot_ui_dropdown_get_value_v1(wallpaper_assignment_dropdown_,
                                         &choice, &has_choice) !=
          PLAINROOT_UI_RESULT_OK ||
      has_choice == 0) {
    set_error(error, tr("Choose a wallpaper assignment."));
    return false;
  }

  WallpaperAssignmentPreview updated{};
  updated.assignment_kind = wallpaper_state_.assignment_kind;
  updated.image_path = wallpaper_state_image_path_;
  updated.solid_color = wallpaper_state_solid_color_;
  switch (static_cast<AssignmentChoice>(choice)) {
    case AssignmentChoice::keep:
      updated.changed = false;
      break;
    case AssignmentChoice::selected_image: {
      const auto* source = wallpaper(selected_wallpaper_);
      if (source == nullptr || source->path.empty() ||
          !source->path.is_absolute()) {
        set_error(error, tr("Select a wallpaper image on the Desktop page first."));
        return false;
      }
      updated.changed = true;
      updated.assignment_kind = PLAINROOT_SETTINGS_WALLPAPER_IMAGE;
      updated.image_path = source->path.string();
      updated.solid_color.clear();
      break;
    }
    case AssignmentChoice::solid_color: {
      const char* color = nullptr;
      uint32_t color_length = 0;
      if (plainroot_ui_text_field_get_text_v1(wallpaper_assignment_color_field_,
                                              &color, &color_length) !=
              PLAINROOT_UI_RESULT_OK ||
          color == nullptr) {
        set_error(error, tr("Enter a valid #RRGGBB color."));
        return false;
      }
      updated.solid_color.assign(color, color_length);
      if (!valid_solid_color(updated.solid_color)) {
        set_error(error, tr("Enter a valid #RRGGBB color."));
        return false;
      }
      updated.changed = true;
      updated.assignment_kind = PLAINROOT_SETTINGS_WALLPAPER_SOLID;
      updated.image_path.clear();
      break;
    }
    case AssignmentChoice::clear:
      updated.changed = true;
      updated.assignment_kind = PLAINROOT_SETTINGS_WALLPAPER_NONE;
      updated.image_path.clear();
      updated.solid_color.clear();
      break;
    default:
      set_error(error, tr("Choose a wallpaper assignment."));
      return false;
  }
  *preview = std::move(updated);
  return true;
}

void AppearanceUi::mark_wallpaper_assignment_saved(
    const plainroot_settings_wallpaper_state_v1& state,
    std::string image_path, std::string solid_color) {
  loading_wallpaper_state_ = true;
  wallpaper_state_ = state;
  wallpaper_state_image_path_ = std::move(image_path);
  wallpaper_state_solid_color_ = std::move(solid_color);
  wallpaper_state_ready_ = true;
  if (wallpaper_assignment_dropdown_ != nullptr)
    (void)plainroot_ui_dropdown_set_value_v1(
        wallpaper_assignment_dropdown_,
        static_cast<int32_t>(AssignmentChoice::keep));
  if (wallpaper_assignment_color_field_ != nullptr) {
    const std::string color =
        state.assignment_kind == PLAINROOT_SETTINGS_WALLPAPER_SOLID
            ? wallpaper_state_solid_color_
            : std::string{};
    (void)plainroot_ui_widget_set_text_v1(
        wallpaper_assignment_color_field_, color.c_str(),
        static_cast<uint32_t>(color.size()));
  }
  loading_wallpaper_state_ = false;
  (void)plainroot_ui_widget_set_visible_v1(wallpaper_assignment_color_field_, 0);
  set_wallpaper_assignment_status(tr("Wallpaper assignment saved."));
}

void AppearanceUi::set_wallpaper_assignment_status(
    const std::string& message) {
  set_paragraph(wallpaper_assignment_status_, message);
}

bool AppearanceUi::wallpaper_preferences_have_unapplied_changes() const {
  if (!wallpaper_state_ready_) return false;
  const auto current = wallpaper_state_for_save();
  if (current.audio_reactive_enabled != wallpaper_state_.audio_reactive_enabled ||
      std::abs(current.audio_gain - wallpaper_state_.audio_gain) > 0.000001)
    return true;

  if (wallpaper_assignment_dropdown_ != nullptr) {
    int32_t choice = 0;
    uint32_t has_choice = 0;
    if (plainroot_ui_dropdown_get_value_v1(wallpaper_assignment_dropdown_,
                                           &choice, &has_choice) ==
            PLAINROOT_UI_RESULT_OK &&
        has_choice != 0 && choice != 0)
      return true;
  }
  if (wallpaper_assignment_color_field_ != nullptr) {
    const char* color = nullptr;
    uint32_t color_length = 0;
    if (plainroot_ui_text_field_get_text_v1(wallpaper_assignment_color_field_,
                                            &color, &color_length) ==
            PLAINROOT_UI_RESULT_OK &&
        color != nullptr &&
        std::string_view(color, color_length) != wallpaper_state_solid_color_)
      return true;
  }
  return false;
}

}  // namespace plainroot::appearance
