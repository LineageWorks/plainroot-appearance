#include "wallpaper_catalog_discovery.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <utility>

namespace plainroot::appearance {
namespace {

constexpr std::size_t k_max_sources = 128;

bool supported_image(const std::filesystem::path& path) {
  auto extension = path.extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char ch) {
                   return static_cast<char>(std::tolower(ch));
                 });
  return extension == ".png" || extension == ".jpg" || extension == ".jpeg";
}

using SearchRoot = std::pair<std::filesystem::path, uint32_t>;

std::vector<SearchRoot> search_roots(uint32_t location) {
  std::vector<SearchRoot> roots;
  if (location == PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_ALL_V1 ||
      location == PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1) {
    if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0')
      roots.emplace_back(std::filesystem::path(home) / "Pictures",
                         PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1);
    if (const char* pictures = std::getenv("XDG_PICTURES_DIR");
        pictures != nullptr && *pictures != '\0')
      roots.emplace_back(pictures,
                         PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1);
    if (const char* custom =
            std::getenv("PLAINROOT_APPEARANCE_WALLPAPER_DIR");
        custom != nullptr && *custom != '\0')
      roots.emplace_back(custom,
                         PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1);
  }
  if (location == PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_ALL_V1 ||
      location == PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_SYSTEM_V1)
    roots.emplace_back("/usr/share/backgrounds",
                       PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_SYSTEM_V1);
  return roots;
}

std::string display_label(const std::filesystem::path& path) {
  const auto parent = path.parent_path().filename().string();
  if (parent.empty()) return path.filename().string();
  return path.filename().string() + "  ·  " + parent;
}

}  // namespace

std::vector<WallpaperCatalogEntry> discover_wallpaper_entries(
    uint32_t location) {
  std::set<std::filesystem::path> seen_paths;
  std::vector<WallpaperCatalogEntry> entries;
  for (const auto& [root, root_location] : search_roots(location)) {
    std::error_code error;
    if (!std::filesystem::is_directory(root, error) || error) continue;
    std::filesystem::recursive_directory_iterator current(
        root, std::filesystem::directory_options::skip_permission_denied,
        error);
    const std::filesystem::recursive_directory_iterator end;
    while (!error && current != end && entries.size() < k_max_sources) {
      const auto& entry = *current;
      if (entry.is_directory(error) && current.depth() >= 2) {
        current.disable_recursion_pending();
      } else if (!error && entry.is_regular_file(error) &&
                 supported_image(entry.path())) {
        const auto path = entry.path().lexically_normal();
        if (seen_paths.insert(path).second)
          entries.push_back({path, display_label(path), root_location});
      }
      current.increment(error);
      if (error) error.clear();
    }
  }

  std::sort(entries.begin(), entries.end(), [](const auto& first,
                                                const auto& second) {
    if (first.label != second.label) return first.label < second.label;
    return first.path < second.path;
  });
  return entries;
}

}  // namespace plainroot::appearance
