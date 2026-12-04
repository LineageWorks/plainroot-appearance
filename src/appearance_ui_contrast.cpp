#include "appearance_ui.hpp"
#include "i18n.hpp"

#include "theme_contrast.hpp"

#include <plainroot/core/log.hpp>
#include <plainroot/ui/style.h>

#include <algorithm>
#include <string>

namespace plainroot::appearance {
namespace {

constexpr uint32_t kPairs[][2] = {
    {PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3,
     PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3},
    {PLAINROOT_UI_COLOR_PRIMARY_V3, PLAINROOT_UI_COLOR_ON_PRIMARY_V3},
    {PLAINROOT_UI_COLOR_SECONDARY_V3, PLAINROOT_UI_COLOR_ON_SECONDARY_V3},
    {PLAINROOT_UI_COLOR_TERTIARY_V3, PLAINROOT_UI_COLOR_ON_TERTIARY_V3},
    {PLAINROOT_UI_COLOR_ERROR_V3, PLAINROOT_UI_COLOR_ON_ERROR_V3},
    {PLAINROOT_UI_COLOR_SURFACE_V3, PLAINROOT_UI_COLOR_ON_SURFACE_V3},
    {PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
     PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3},
    {PLAINROOT_UI_COLOR_SUCCESS_V5, PLAINROOT_UI_COLOR_ON_SUCCESS_V5},
    {PLAINROOT_UI_COLOR_SUCCESS_CONTAINER_V5,
     PLAINROOT_UI_COLOR_ON_SUCCESS_CONTAINER_V5},
    {PLAINROOT_UI_COLOR_WARNING_V5, PLAINROOT_UI_COLOR_ON_WARNING_V5},
    {PLAINROOT_UI_COLOR_WARNING_CONTAINER_V5,
     PLAINROOT_UI_COLOR_ON_WARNING_CONTAINER_V5},
    {PLAINROOT_UI_COLOR_INFO_V5, PLAINROOT_UI_COLOR_ON_INFO_V5},
    {PLAINROOT_UI_COLOR_INFO_CONTAINER_V5,
     PLAINROOT_UI_COLOR_ON_INFO_CONTAINER_V5},
};

const char* pair_name(std::size_t index) {
  switch (index) {
    case 0: return tr("Primary container");
    case 1: return tr("Primary");
    case 2: return tr("Secondary");
    case 3: return tr("Tertiary");
    case 4: return tr("Error");
    case 5: return tr("Surface");
    case 6: return tr("Surface variant");
    case 7: return tr("Success");
    case 8: return tr("Success container");
    case 9: return tr("Warning");
    case 10: return tr("Warning container");
    case 11: return tr("Info");
    case 12: return tr("Info container");
    default: return tr("Color role");
  }
}

const char* pair_key(std::size_t index) {
  constexpr const char* keys[] = {
      "primary_container", "primary", "secondary", "tertiary", "error",
      "surface", "surface_variant", "success", "success_container",
      "warning", "warning_container", "info", "info_container"};
  return index < std::size(keys) ? keys[index] : "unknown";
}

void copy_color(const plainroot_ui_theme_v5& theme, uint32_t role,
                std::array<float, 4>* output) {
  (void)plainroot_ui_theme_color_v5(&theme, role, output->data());
}

bool emit_rectangle(plainroot_render_command_list_v2* commands,
                    const plainroot_ui_rect_v1& bounds,
                    const std::array<float, 4>& color) {
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_RECTANGLE;
  std::copy(color.begin(), color.end(), command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  command.base.corner_radius = 3.0F;
  command.base.has_clip = 1;
  command.base.clip_x = bounds.x;
  command.base.clip_y = bounds.y;
  command.base.clip_width = bounds.width;
  command.base.clip_height = bounds.height;
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_sample(plainroot_render_command_list_v2* commands, float x, float y,
                 float width, float height,
                 const std::array<float, 4>& background,
                 const std::array<float, 4>& foreground,
                 const plainroot_ui_rect_v1& bounds) {
  plainroot_ui_rect_v1 tile{sizeof(tile), x, y, width, height};
  const float mark_width = std::min(12.0F, width - 6.0F);
  const float mark_height = std::min(3.0F, height - 6.0F);
  plainroot_ui_rect_v1 mark{sizeof(mark), x + (width - mark_width) * 0.5F,
                          y + (height - mark_height) * 0.5F,
                          mark_width, mark_height};
  const float left = std::max(tile.x, bounds.x);
  const float top = std::max(tile.y, bounds.y);
  const float right = std::min(tile.x + tile.width,
                               bounds.x + bounds.width);
  const float bottom = std::min(tile.y + tile.height,
                                bounds.y + bounds.height);
  if (right <= left || bottom <= top) return true;
  tile = {sizeof(tile), left, top, right - left, bottom - top};
  return emit_rectangle(commands, tile, background) &&
      (mark.x < right && mark.y < bottom && mark.x + mark.width > left &&
       mark.y + mark.height > top
           ? emit_rectangle(commands, mark, foreground) : true);
}

}  // namespace

bool AppearanceUi::build_color_previews(plainroot_ui_widget* parent,
                                        std::string* error) {
  for (std::size_t index = 0; index < color_previews_.size(); ++index) {
    auto& preview = color_previews_[index];
    preview.background_role = kPairs[index][0];
    preview.foreground_role = kPairs[index][1];
    if (index < 1 || index > 3) continue;

    auto* row = plainroot_ui_box_create_v1(
        context_, PLAINROOT_UI_AXIS_HORIZONTAL, 8.0F, 0.0F);
    const std::string_view name = pair_name(index);
    auto* label = plainroot_ui_label_create_v1(
        context_, name.data(), static_cast<uint32_t>(name.size()),
        PLAINROOT_UI_COLOR_ON_SURFACE_V3, 1.0F);
    auto* swatches = plainroot_ui_label_create_v1(
        context_, "", 0, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
    if (!append(parent, row, error) || !append(row, label, error) ||
        !append(row, swatches, error) ||
        plainroot_ui_widget_set_minimum_size_v1(swatches, 64.0F, 24.0F) !=
            PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_widget_set_render_callback_v1(
            swatches, render_contrast_preview, &preview) !=
            PLAINROOT_UI_RESULT_OK)
      return false;
  }
  return true;
}

void AppearanceUi::update_color_previews() {
  auto light_selection = selection_;
  light_selection.variant = ColorVariant::light;
  auto dark_selection = selection_;
  dark_selection.variant = ColorVariant::dark;
  const auto light = make_ui_theme_v5(light_selection);
  const auto dark = make_ui_theme_v5(dark_selection);

  for (std::size_t index = 0; index < color_previews_.size(); ++index) {
    auto& preview = color_previews_[index];
    copy_color(light, preview.background_role, &preview.light_background);
    copy_color(light, preview.foreground_role, &preview.light_foreground);
    copy_color(dark, preview.background_role, &preview.dark_background);
    copy_color(dark, preview.foreground_role, &preview.dark_foreground);
    const double light_ratio = wcag_contrast_ratio(
        preview.light_foreground.data(), preview.light_background.data());
    const double dark_ratio = wcag_contrast_ratio(
        preview.dark_foreground.data(), preview.dark_background.data());
    const auto debug_message =
        std::string("contrast role=") + pair_key(index) +
        " light=" + std::to_string(light_ratio) +
        " dark=" + std::to_string(dark_ratio);
    (void)plainroot::core::logging::write(PLAINROOT_LOG_LEVEL_DEBUG, "theme",
                                          debug_message);
  }
}

int AppearanceUi::render_contrast_preview(
    void* user_data, const plainroot_ui_rect_v1* bounds,
    const plainroot_ui_theme_v1*, plainroot_render_command_list_v2* commands) {
  if (user_data == nullptr || bounds == nullptr || commands == nullptr)
    return 0;
  const auto& preview = *static_cast<const ContrastPreview*>(user_data);
  constexpr float tile_width = 30.0F;
  constexpr float tile_height = 18.0F;
  constexpr float gap = 4.0F;
  const float start_x = bounds->x;
  const float y = bounds->y + std::max(0.0F, (bounds->height - tile_height) * 0.5F);
  const plainroot_ui_rect_v1 clip{sizeof(clip), bounds->x, bounds->y,
                                bounds->width, bounds->height};
  return emit_sample(commands, start_x, y, tile_width, tile_height,
                     preview.light_background, preview.light_foreground, clip) &&
      emit_sample(commands, start_x + tile_width + gap, y, tile_width,
                  tile_height, preview.dark_background,
                  preview.dark_foreground, clip);
}

}  // namespace plainroot::appearance
