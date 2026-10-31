#include <plainroot/appearance/operations.h>

#include "appearance_operations_internal.hpp"
#include "operations_selection.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace {

using plainroot::appearance::ColorVariant;
using plainroot::appearance::PaletteColor;
using plainroot::appearance::PaletteSource;
using plainroot::appearance::PaletteStrategy;
using plainroot::appearance::StyleProfile;
using plainroot::appearance::ThemeSelection;
using plainroot::appearance::WallpaperPalette;

bool has_size(uint32_t actual, std::size_t required) {
  return actual >= required;
}

void set_error(char* buffer, std::size_t capacity, std::string_view message) {
  if (buffer == nullptr || capacity == 0) return;
  const auto count = std::min(capacity - 1, message.size());
  if (count > 0) std::memcpy(buffer, message.data(), count);
  buffer[count] = '\0';
}

bool valid_source(uint32_t value) {
  return value >= PLAINROOT_APPEARANCE_PALETTE_NORD_V1 &&
         value <= PLAINROOT_APPEARANCE_PALETTE_WALLPAPER_V1;
}

bool valid_profile(uint32_t value) {
  return value >= PLAINROOT_APPEARANCE_PROFILE_DEFAULT_V1 &&
         value <= PLAINROOT_APPEARANCE_PROFILE_COMPACT_V1;
}

bool valid_variant(uint32_t value) {
  return value == PLAINROOT_APPEARANCE_VARIANT_LIGHT_V1 ||
         value == PLAINROOT_APPEARANCE_VARIANT_DARK_V1;
}

bool valid_strategy(uint32_t value) {
  return value >= PLAINROOT_APPEARANCE_STRATEGY_BALANCED_V1 &&
         value <= PLAINROOT_APPEARANCE_STRATEGY_VIVID_V1;
}

bool valid_content_id(std::string_view value) {
  if (value.size() != 64) return false;
  return std::all_of(value.begin(), value.end(), [](unsigned char byte) {
    return (byte >= '0' && byte <= '9') ||
           (byte >= 'a' && byte <= 'f') ||
           (byte >= 'A' && byte <= 'F');
  });
}

bool selection_from_api(const plainroot_appearance_selection_v1* input,
                        ThemeSelection* output, std::string* error) {
  if (input == nullptr || output == nullptr ||
      !has_size(input->struct_size, sizeof(*input))) {
    if (error != nullptr) *error = "selection is missing required fields";
    return false;
  }
  if (!valid_source(input->source) || !valid_profile(input->profile) ||
      !valid_variant(input->variant) ||
      !valid_strategy(input->palette_strategy) ||
      input->wallpaper_palette_count > PLAINROOT_APPEARANCE_PALETTE_COLOR_LIMIT_V1 ||
      (input->wallpaper_palette_count > 0 && input->wallpaper_palette == nullptr)) {
    if (error != nullptr) *error = "selection contains an unsupported value";
    return false;
  }

  ThemeSelection selection{};
  selection.source = static_cast<PaletteSource>(input->source);
  selection.profile = static_cast<StyleProfile>(input->profile);
  selection.variant = static_cast<ColorVariant>(input->variant);
  selection.palette_strategy =
      static_cast<PaletteStrategy>(input->palette_strategy);
  if (input->wallpaper_content_id != nullptr)
    selection.wallpaper_content_id = input->wallpaper_content_id;
  if (input->wallpaper_label != nullptr)
    selection.wallpaper_label = input->wallpaper_label;
  if (selection.source == PaletteSource::wallpaper &&
      !selection.wallpaper_content_id.empty() &&
      !valid_content_id(selection.wallpaper_content_id)) {
    if (error != nullptr) *error = "wallpaper content ID must be a SHA-256 hex string";
    return false;
  }
  selection.wallpaper_palette_size = input->wallpaper_palette_count;
  for (std::size_t index = 0; index < selection.wallpaper_palette_size;
       ++index) {
    const auto& source = input->wallpaper_palette[index];
    if (!std::isfinite(source.rgb[0]) || !std::isfinite(source.rgb[1]) ||
        !std::isfinite(source.rgb[2]) || !std::isfinite(source.weight) ||
        source.rgb[0] < 0.0F || source.rgb[0] > 1.0F ||
        source.rgb[1] < 0.0F || source.rgb[1] > 1.0F ||
        source.rgb[2] < 0.0F || source.rgb[2] > 1.0F ||
        source.weight < 0.0F || source.weight > 1.0F) {
      if (error != nullptr) *error = "wallpaper palette values must be finite and normalized";
      return false;
    }
    auto& color = selection.wallpaper_palette[index];
    std::copy(std::begin(source.rgb), std::end(source.rgb), color.rgb.begin());
    color.weight = source.weight;
  }
  *output = std::move(selection);
  return true;
}

void copy_theme_snapshot(const plainroot_ui_theme_v5& generated,
                         plainroot_appearance_theme_snapshot_v1* output) {
  output->struct_size = sizeof(*output);
  for (std::size_t role = 0;
       role < PLAINROOT_APPEARANCE_COLOR_ROLE_COUNT_V1; ++role) {
    const auto* color = generated.base.base.colors[
        PLAINROOT_UI_COLOR_ROLE_COUNT + role];
    std::copy(color, color + 4, output->colors[role]);
  }
  for (std::size_t role = 0;
       role < PLAINROOT_APPEARANCE_STATUS_COLOR_ROLE_COUNT_V1; ++role)
    std::copy(generated.status_colors[role],
              generated.status_colors[role] + 4, output->status_colors[role]);
  const auto& metrics = generated.base.base.base.base;
  output->font_size = metrics.font_size;
  output->line_height = metrics.line_height;
  output->spacing = metrics.spacing;
  output->control_radius = metrics.control_radius;
  output->focus_width = metrics.focus_width;
  output->motion_scale = metrics.motion_scale;
  std::copy(generated.base.base.base.spacing,
            generated.base.base.base.spacing + PLAINROOT_UI_SPACING_COUNT_V2,
            output->spacing_scale);
  output->motion_scheme = generated.base.motion_scheme;
  output->reduced_motion = metrics.reduced_motion;
}

}  // namespace

struct plainroot_appearance_plan {
  ThemeSelection selection;
  std::string output_name;
  std::string wallpaper_path;
  bool attempted = false;
};

extern "C" {

uint32_t plainroot_appearance_operations_abi_version(void) {
  return PLAINROOT_APPEARANCE_OPERATIONS_ABI_VERSION;
}

const char* plainroot_appearance_palette_source_id_v1(uint32_t source) {
  if (!valid_source(source)) return nullptr;
  return plainroot::appearance::source_id(static_cast<PaletteSource>(source)).data();
}

const char* plainroot_appearance_style_profile_id_v1(uint32_t profile) {
  if (!valid_profile(profile)) return nullptr;
  return plainroot::appearance::profile_id(static_cast<StyleProfile>(profile)).data();
}

const char* plainroot_appearance_palette_strategy_id_v1(uint32_t strategy) {
  if (!valid_strategy(strategy)) return nullptr;
  return plainroot::appearance::palette_strategy_id(
             static_cast<PaletteStrategy>(strategy)).data();
}

plainroot_appearance_result_v1 plainroot_appearance_theme_id_v1(
    const plainroot_appearance_selection_v1* selection, char* output,
    size_t output_capacity) {
  if (output != nullptr && output_capacity > 0) output[0] = '\0';
  if (output == nullptr || output_capacity == 0)
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  try {
    ThemeSelection converted{};
    std::string message;
    if (!selection_from_api(selection, &converted, &message))
      return PLAINROOT_APPEARANCE_RESULT_INVALID_SELECTION;
    if (converted.source == PaletteSource::wallpaper &&
        !valid_content_id(converted.wallpaper_content_id))
      return PLAINROOT_APPEARANCE_RESULT_INVALID_SELECTION;
    const auto id = plainroot::appearance::generated_theme_id(converted);
    if (id.size() + 1 > output_capacity)
      return PLAINROOT_APPEARANCE_RESULT_INSUFFICIENT_SPACE;
    std::memcpy(output, id.c_str(), id.size() + 1);
    return PLAINROOT_APPEARANCE_RESULT_OK;
  } catch (...) {
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  }
}

plainroot_appearance_result_v1 plainroot_appearance_parse_theme_identity_v1(
    const char* theme_id, const char* color_scheme,
    plainroot_appearance_theme_identity_v1* identity) {
  if (theme_id == nullptr || identity == nullptr ||
      !has_size(identity->struct_size, sizeof(*identity)))
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  try {
    ThemeSelection parsed{};
    if (!plainroot::appearance::parse_generated_theme_id(
            theme_id,
            color_scheme == nullptr ? std::string_view{} : color_scheme,
            &parsed))
      return PLAINROOT_APPEARANCE_RESULT_INVALID_SELECTION;
    const auto size = identity->struct_size;
    *identity = {};
    identity->struct_size = size;
    identity->source = static_cast<uint32_t>(parsed.source);
    identity->profile = static_cast<uint32_t>(parsed.profile);
    identity->variant = static_cast<uint32_t>(parsed.variant);
    identity->palette_strategy =
        static_cast<uint32_t>(parsed.palette_strategy);
    if (!parsed.wallpaper_content_id.empty())
      std::memcpy(identity->wallpaper_content_id,
                  parsed.wallpaper_content_id.c_str(),
                  std::min(parsed.wallpaper_content_id.size(),
                           sizeof(identity->wallpaper_content_id) - 1));
    return PLAINROOT_APPEARANCE_RESULT_OK;
  } catch (...) {
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  }
}

plainroot_appearance_result_v1 plainroot_appearance_generate_theme_v1(
    const plainroot_appearance_selection_v1* selection,
    plainroot_appearance_theme_snapshot_v1* theme, char* error_buffer,
    size_t error_buffer_size) {
  if (error_buffer != nullptr && error_buffer_size > 0) error_buffer[0] = '\0';
  if (theme == nullptr || !has_size(theme->struct_size, sizeof(*theme)))
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  try {
    ThemeSelection converted{};
    std::string error;
    if (!selection_from_api(selection, &converted, &error)) {
      set_error(error_buffer, error_buffer_size, error);
      return PLAINROOT_APPEARANCE_RESULT_INVALID_SELECTION;
    }
    const auto generated = plainroot::appearance::make_ui_theme_v5(converted);
    const auto caller_size = theme->struct_size;
    *theme = {};
    copy_theme_snapshot(generated, theme);
    theme->struct_size = caller_size;
    return PLAINROOT_APPEARANCE_RESULT_OK;
  } catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what());
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  } catch (...) {
    set_error(error_buffer, error_buffer_size, "theme generation failed");
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  }
}

plainroot_appearance_result_v1 plainroot_appearance_extract_wallpaper_palette_v1(
    uint32_t width, uint32_t height, size_t row_stride, const uint8_t* rgba,
    size_t rgba_size, uint32_t strategy,
    plainroot_appearance_wallpaper_palette_v1* palette, char* error_buffer,
    size_t error_buffer_size) {
  if (error_buffer != nullptr && error_buffer_size > 0) error_buffer[0] = '\0';
  if (palette == nullptr || !has_size(palette->struct_size, sizeof(*palette)) ||
      rgba == nullptr || width == 0 || height == 0 ||
      !valid_strategy(strategy) ||
      static_cast<std::size_t>(width) >
          std::numeric_limits<std::size_t>::max() / 4) {
    set_error(error_buffer, error_buffer_size, "invalid image palette request");
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  }
  const auto row_bytes = static_cast<std::size_t>(width) * 4;
  if (row_stride < row_bytes ||
      static_cast<std::size_t>(height - 1) >
          (std::numeric_limits<std::size_t>::max() - row_bytes) / row_stride ||
      static_cast<std::size_t>(height - 1) * row_stride + row_bytes > rgba_size) {
    set_error(error_buffer, error_buffer_size, "RGBA image buffer is too small");
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  }
  try {
    const auto extracted = plainroot::appearance::extract_wallpaper_palette(
        width, height, row_stride, std::span<const uint8_t>(rgba, rgba_size),
        static_cast<PaletteStrategy>(strategy));
    const auto caller_size = palette->struct_size;
    *palette = {};
    palette->struct_size = caller_size;
    palette->strategy = strategy;
    if (extracted.content_id.empty()) {
      set_error(error_buffer, error_buffer_size,
                "unable to identify the wallpaper image content");
      return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
    }
    std::copy(extracted.content_id.begin(), extracted.content_id.end(),
              palette->content_id);
    palette->content_id[sizeof(palette->content_id) - 1] = '\0';
    palette->color_count = extracted.count;
    for (std::size_t index = 0; index < extracted.count; ++index) {
      std::copy(extracted.colors[index].rgb.begin(),
                extracted.colors[index].rgb.end(),
                palette->colors[index].rgb);
      palette->colors[index].weight = extracted.colors[index].weight;
    }
    return PLAINROOT_APPEARANCE_RESULT_OK;
  } catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what());
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  } catch (...) {
    set_error(error_buffer, error_buffer_size,
              "wallpaper palette extraction failed");
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  }
}

plainroot_appearance_result_v1 plainroot_appearance_prepare_v1(
    const plainroot_appearance_selection_v1* selection,
    const char* output_name, const char* wallpaper_path,
    plainroot_appearance_plan** plan, char* error_buffer,
    size_t error_buffer_size) {
  if (error_buffer != nullptr && error_buffer_size > 0) error_buffer[0] = '\0';
  if (plan == nullptr) {
    set_error(error_buffer, error_buffer_size,
              "plan output pointer is required");
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  }
  *plan = nullptr;
  try {
    ThemeSelection converted{};
    std::string error;
    if (!selection_from_api(selection, &converted, &error)) {
      set_error(error_buffer, error_buffer_size, error);
      return PLAINROOT_APPEARANCE_RESULT_INVALID_SELECTION;
    }
    auto prepared = std::make_unique<plainroot_appearance_plan>();
    prepared->selection = std::move(converted);
    if (prepared->selection.source == PaletteSource::wallpaper) {
      if (prepared->selection.wallpaper_content_id.empty()) {
        set_error(error_buffer, error_buffer_size,
                  "wait for the wallpaper palette to finish loading");
        return PLAINROOT_APPEARANCE_RESULT_PALETTE_NOT_READY;
      }
      if (output_name == nullptr || *output_name == '\0') {
        set_error(error_buffer, error_buffer_size,
                  "a stable output name is required for wallpaper apply");
        return PLAINROOT_APPEARANCE_RESULT_OUTPUT_REQUIRED;
      }
      if (wallpaper_path == nullptr || *wallpaper_path != '/') {
        set_error(error_buffer, error_buffer_size,
                  "wallpaper path must be absolute");
        return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
      }
      prepared->output_name = output_name;
      prepared->wallpaper_path = wallpaper_path;
    }
    *plan = prepared.release();
    return PLAINROOT_APPEARANCE_RESULT_OK;
  } catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what());
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  } catch (...) {
    set_error(error_buffer, error_buffer_size, "unable to prepare appearance");
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  }
}

plainroot_appearance_result_v1 plainroot_appearance_apply_v1(
    plainroot_appearance_plan* plan, char* error_buffer,
    size_t error_buffer_size) {
  return plainroot_appearance_apply_with_report_v1(
      plan, nullptr, error_buffer, error_buffer_size);
}

plainroot_appearance_result_v1 plainroot_appearance_apply_with_report_v1(
    plainroot_appearance_plan* plan,
    plainroot_appearance_apply_report_v1* report, char* error_buffer,
    size_t error_buffer_size) {
  if (error_buffer != nullptr && error_buffer_size > 0) error_buffer[0] = '\0';
  if (report != nullptr) {
    if (!has_size(report->struct_size, sizeof(*report)))
      return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
    const uint32_t caller_size = report->struct_size;
    *report = {};
    report->struct_size = caller_size;
    report->outcome_count = PLAINROOT_APPEARANCE_APPLY_OUTCOME_COUNT_V1;
    static constexpr uint32_t targets[] = {
        PLAINROOT_APPEARANCE_APPLY_TARGET_THEME_BUNDLE,
        PLAINROOT_APPEARANCE_APPLY_TARGET_GTK_THEME,
        PLAINROOT_APPEARANCE_APPLY_TARGET_TERMINAL_THEMES,
        PLAINROOT_APPEARANCE_APPLY_TARGET_WEZTERM_THEME,
        PLAINROOT_APPEARANCE_APPLY_TARGET_SETTINGS,
        PLAINROOT_APPEARANCE_APPLY_TARGET_WALLPAPER};
    for (std::size_t index = 0; index < std::size(targets); ++index)
      report->outcomes[index].target = targets[index];
  }
  if (plan == nullptr) {
    set_error(error_buffer, error_buffer_size, "appearance plan is null");
    if (report != nullptr)
      report->result = PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  }
  if (report != nullptr && plan->selection.source != PaletteSource::wallpaper)
    report->outcomes[5].status = PLAINROOT_APPEARANCE_APPLY_NOT_REQUESTED;
  if (plan->attempted) {
    set_error(error_buffer, error_buffer_size,
              "appearance plan has already been applied");
    if (report != nullptr)
      report->result = PLAINROOT_APPEARANCE_RESULT_INVALID_STATE;
    return PLAINROOT_APPEARANCE_RESULT_INVALID_STATE;
  }
  plan->attempted = true;
  try {
    std::string message;
    const auto result = plainroot::appearance::apply_prepared_appearance(
        plan->selection, plan->output_name, plan->wallpaper_path, report,
        &message);
    if (result != PLAINROOT_APPEARANCE_RESULT_OK)
      set_error(error_buffer, error_buffer_size, message);
    if (report != nullptr) report->result = result;
    return result;
  } catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what());
    if (report != nullptr)
      report->result = PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  } catch (...) {
    set_error(error_buffer, error_buffer_size, "appearance apply failed");
    if (report != nullptr)
      report->result = PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  }
}

void plainroot_appearance_plan_destroy_v1(plainroot_appearance_plan* plan) {
  delete plan;
}

}  // extern "C"
