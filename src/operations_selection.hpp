#pragma once

#include "theme_model.hpp"

#include <plainroot/appearance/operations.h>

#include <array>

namespace plainroot::appearance {

struct OperationsSelection {
  explicit OperationsSelection(const ThemeSelection& source) {
    for (std::size_t index = 0; index < source.wallpaper_palette_size &&
                                index < wallpaper_palette_limit;
         ++index) {
      palette[index].rgb[0] = source.wallpaper_palette[index].rgb[0];
      palette[index].rgb[1] = source.wallpaper_palette[index].rgb[1];
      palette[index].rgb[2] = source.wallpaper_palette[index].rgb[2];
      palette[index].weight = source.wallpaper_palette[index].weight;
    }
    value.struct_size = sizeof(value);
    value.source = static_cast<uint32_t>(source.source);
    value.profile = static_cast<uint32_t>(source.profile);
    value.variant = static_cast<uint32_t>(source.variant);
    value.palette_strategy = static_cast<uint32_t>(source.palette_strategy);
    value.wallpaper_content_id = source.wallpaper_content_id.c_str();
    value.wallpaper_label = source.wallpaper_label.c_str();
    value.wallpaper_palette = palette.data();
    value.wallpaper_palette_count = source.wallpaper_palette_size;
  }

  plainroot_appearance_selection_v1 value{};

 private:
  std::array<plainroot_appearance_palette_color_v1,
             wallpaper_palette_limit> palette{};
};

}  // namespace plainroot::appearance
