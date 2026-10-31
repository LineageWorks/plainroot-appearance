#pragma once

#include <plainroot/appearance/operations.h>

#include <filesystem>
#include <string>
#include <vector>

namespace plainroot::appearance {

struct WallpaperCatalogEntry {
  std::filesystem::path path;
  std::string label;
  uint32_t location = PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1;
};

std::vector<WallpaperCatalogEntry> discover_wallpaper_entries(
    uint32_t location);

}  // namespace plainroot::appearance
