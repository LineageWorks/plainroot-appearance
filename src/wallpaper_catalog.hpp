#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace plainroot::appearance {

struct WallpaperSource {
  std::filesystem::path path;
  std::string label;
  bool assigned = false;
};

std::vector<WallpaperSource> discover_wallpapers();
bool include_assigned_wallpaper(std::vector<WallpaperSource>* wallpapers,
                               std::string_view path, bool primary);

}  // namespace plainroot::appearance
