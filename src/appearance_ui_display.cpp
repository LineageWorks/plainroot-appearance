#include "appearance_ui.hpp"
#include "i18n.hpp"

#include <plainroot/ui/style.h>

#include <plainroot/render/canvas.hpp>

#include <algorithm>
#include <limits>

namespace plainroot::appearance {
namespace {

constexpr std::size_t no_monitor = std::numeric_limits<std::size_t>::max();

}  // namespace

bool AppearanceUi::build_output_selector(std::string* error) {
  auto* content = plainroot_ui_box_create_v1(context_, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  const auto abandon = [&] {
    if (content != nullptr)
      (void)plainroot_ui_widget_destroy_subtree_v1(content);
    return false;
  };
  plainroot_ui_widget* dropdown = nullptr;
  std::vector<MonitorTile> tiles(outputs_.size());
  if (content == nullptr) return abandon();

  if (outputs_.empty()) {
    const std::string_view missing = tr("No monitor information is available.");
    auto* label = plainroot_ui_label_create_v1(context_, missing.data(), missing.size(),
        PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
    if (!append(content, label, error)) return abandon();
  } else {
    const bool geometry_known = std::ranges::all_of(outputs_, [](const DisplayTarget& target) {
      return target.width > 0 && target.height > 0;
    });
    auto* grid = geometry_known
        ? plainroot_ui_adaptive_grid_create_v1(context_, 148.0F, 6, 8.0F, 8.0F, 0.0F)
        : nullptr;
    if (geometry_known && !append(content, grid, error)) return abandon();

    const std::string_view label = tr("Choose a target monitor");
    dropdown = plainroot_ui_dropdown_create_v1(context_, label.data(), label.size(), 0.0F,
                                               choice_changed, &output_binding_);
    if (!append(content, dropdown, error) ||
        plainroot_ui_widget_set_accessible_name_v1(dropdown, label.data(), label.size()) !=
            PLAINROOT_UI_RESULT_OK)
      return abandon();
    for (std::size_t index = 0; index < outputs_.size(); ++index) {
      const auto& target = outputs_[index];
      auto* option = plainroot_ui_list_box_option_create_v1(
          context_, target.label.data(), target.label.size(), static_cast<int32_t>(index), 0.0F);
      if (!append(dropdown, option, error)) return abandon();
      if (!geometry_known) continue;
      auto& tile = tiles[index];
      tile = {this, index, plainroot_ui_selection_tile_create_v1(
          context_, PLAINROOT_UI_ICON_DEVICES, target.label.data(), target.label.size(), 1,
          0, 0.0F, monitor_tile_clicked, &tile)};
      if (!append(grid, tile.widget, error) ||
          plainroot_ui_widget_set_tooltip_v1(tile.widget, target.label.data(), target.label.size()) !=
              PLAINROOT_UI_RESULT_OK ||
          plainroot_ui_widget_set_render_callback_v1(tile.widget, render_monitor_tile, &tile) !=
              PLAINROOT_UI_RESULT_OK)
        return abandon();
    }
  }

  if (!append(output_selector_host_, content, error)) return abandon();
  if (output_selector_ != nullptr)
    (void)plainroot_ui_widget_destroy_subtree_v1(output_selector_);
  output_selector_ = content;
  output_dropdown_ = dropdown;
  monitor_tiles_ = std::move(tiles);
  sync_monitor_selection();
  return true;
}

int AppearanceUi::render_monitor_tile(void* user_data,
                                       const plainroot_ui_rect_v1* bounds,
                                       const plainroot_ui_theme_v1*,
                                       plainroot_render_command_list_v2* commands) {
  const auto& tile = *static_cast<const MonitorTile*>(user_data);
  const auto& target = tile.owner->outputs_[tile.index];
  const float slot_width = std::min(88.0F, bounds->width - 16.0F);
  if (slot_width < 18.0F) return 1;
  const float scale = std::min(slot_width / target.width, 52.0F / target.height);
  const float width = target.width * scale;
  const float height = target.height * scale;
  const float center_x = bounds->x + bounds->width * 0.5F;
  const float top = bounds->y + (bounds->height - 96.0F) * 0.5F;
  const float center_y = top + 29.0F;
  const auto theme_color = [&](uint32_t role) {
    std::array<float, 4> rgba{};
    (void)plainroot_ui_context_theme_color_v5(tile.owner->context_, role, rgba.data());
    return plainroot::render::Color{rgba[0], rgba[1], rgba[2], rgba[3]};
  };
  const bool selected = tile.index == tile.owner->selected_output_;
  const auto face = theme_color(selected ? PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3 :
                                          PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3);
  const auto screen = theme_color(selected ? PLAINROOT_UI_COLOR_PRIMARY_V3 :
                                            PLAINROOT_UI_COLOR_OUTLINE_V3);
  plainroot::render::Canvas2D canvas(
      commands, {bounds->x, bounds->y, bounds->width, bounds->height});
  return canvas.fill_rect({center_x - slot_width / 2, top + 3, slot_width, 55}, face, 4) &&
      canvas.fill_rect({center_x - width / 2, center_y - height / 2, width, height}, screen, 4) &&
      canvas.finish();
}

void AppearanceUi::monitor_tile_clicked(void* user_data, plainroot_ui_widget*) {
  const auto& tile = *static_cast<MonitorTile*>(user_data);
  tile.owner->select_monitor(tile.index);
}

void AppearanceUi::sync_monitor_selection() {
  syncing_monitor_selection_ = true;
  if (output_dropdown_ != nullptr && selected_output() != nullptr)
    (void)plainroot_ui_dropdown_set_value_v1(output_dropdown_, static_cast<int32_t>(selected_output_));
  syncing_monitor_selection_ = false;
  const std::string_view badge = tr("Default");
  const std::string_view description = tr("Default monitor");
  for (const auto& tile : monitor_tiles_) {
    if (tile.widget == nullptr) continue;
    (void)plainroot_ui_selection_tile_set_selected_v1(tile.widget, tile.index == selected_output_);
    if (outputs_[tile.index].is_default)
      (void)plainroot_ui_widget_set_badge_v1(tile.widget, PLAINROOT_UI_BADGE_LABEL,
          badge.data(), badge.size(), description.data(), description.size());
    else
      (void)plainroot_ui_widget_clear_badge_v1(tile.widget);
  }
}

void AppearanceUi::select_monitor(std::size_t index) {
  if (index >= outputs_.size()) return;
  monitor_selection_required_ = false;
  selected_output_ = index;
  sync_monitor_selection();
  set_default_output_status(tr("The default monitor is saved for future sessions."));
  set_wallpaper_state_unavailable(tr("Unable to load wallpaper settings for this monitor."));
  const auto& output = outputs_[index];
  if (wallpaper_state_request_ && !output.stable_name.empty())
    wallpaper_state_request_(output.stable_name);
  update_preview();
}

void AppearanceUi::update_display_actions() {
  const auto* output = selected_output();
  const bool named = output != nullptr && !output->stable_name.empty();
  const bool ready = named && wallpaper_state_ready_;
  (void)plainroot_ui_widget_set_enabled_v1(default_output_button_, named && !output->is_default);
  (void)plainroot_ui_widget_set_enabled_v1(wallpaper_assignment_dropdown_, ready);
  (void)plainroot_ui_widget_set_enabled_v1(wallpaper_assignment_color_field_, ready);
  (void)plainroot_ui_widget_set_enabled_v1(wallpaper_assignment_apply_button_, ready);
  (void)plainroot_ui_widget_set_enabled_v1(wallpaper_reactive_switch_, ready);
  (void)plainroot_ui_widget_set_enabled_v1(wallpaper_gain_slider_, ready);
  (void)plainroot_ui_widget_set_enabled_v1(save_wallpaper_effects_button_, ready);
}

bool AppearanceUi::replace_outputs(std::vector<DisplayTarget> outputs, std::string* error) {
  if (outputs == outputs_) return true;
  const auto old_index = selected_output_;
  const auto old_id = selected_output() != nullptr ? selected_output()->output_id : 0;
  const auto current = std::ranges::find(outputs, old_id, &DisplayTarget::output_id);
  const bool retained = current != outputs.end() && old_id != 0 &&
      current->stable_name == selected_output()->stable_name;
  const auto selected = retained ? current : std::ranges::find(outputs, true, &DisplayTarget::is_default);
  // Removal disarms transfers. Use the dropdown or a tile to select a new target explicitly.
  if (old_id != 0 && !retained) monitor_selection_required_ = true;
  selected_output_ = retained || !monitor_selection_required_
      ? (selected == outputs.end() ? no_monitor : selected - outputs.begin())
      : no_monitor;
  outputs_.swap(outputs);
  if (!build_output_selector(error)) {
    outputs_.swap(outputs);
    selected_output_ = old_index;
    if (!retained) {
      selected_output_ = no_monitor;
      (void)plainroot_ui_widget_set_enabled_v1(output_selector_, 0);
      set_wallpaper_state_unavailable(tr("Select a connected monitor to continue."));
      update_preview();
    }
    return false;
  }
  if (!retained && selected_output() != nullptr) {
    select_monitor(selected_output_);
  } else {
    if (!retained) {
      set_wallpaper_state_unavailable(monitor_selection_required_
          ? tr("The selected monitor disconnected. Select a connected monitor to continue.")
          : tr("No monitor information is available."));
      set_default_output_status(tr("Select a connected monitor to continue."));
    }
    update_display_actions();
    update_preview();
  }
  return true;
}

}  // namespace plainroot::appearance
