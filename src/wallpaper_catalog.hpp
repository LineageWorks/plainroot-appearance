#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace lattice::appearance {

struct WallpaperSource {
  std::filesystem::path path;
  std::string label;
};

std::vector<WallpaperSource> discover_wallpapers();

}  // namespace lattice::appearance
