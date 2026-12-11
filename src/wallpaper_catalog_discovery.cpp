#include "wallpaper_catalog_discovery.hpp"
#include "wallpaper_image_extensions.hpp"

#include <glib.h>

#include <cstdlib>
#include <set>
#include <utility>

namespace plainroot::appearance {
namespace {

constexpr std::size_t k_max_sources = 128;

using SearchRoot = std::pair<std::filesystem::path, uint32_t>;

bool is_home_directory(const std::filesystem::path& path,
                       const std::filesystem::path& home) {
  std::error_code error;
  return std::filesystem::equivalent(path, home, error);
}

void append_pictures_root(std::vector<SearchRoot>& roots,
                          const std::filesystem::path& home) {
  const char* config = g_get_user_config_dir();
  const char* configured = config != nullptr && g_path_is_absolute(config)
      ? g_get_user_special_dir(G_USER_DIRECTORY_PICTURES)
      : nullptr;
  if (configured == nullptr || *configured == '\0') {
    if (!home.empty())
      roots.emplace_back(home / "Pictures",
                         PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1);
    return;
  }
  // xdg-user-dirs uses the home directory to disable a special directory.
  if (g_path_is_absolute(configured) && !is_home_directory(configured, home))
    roots.emplace_back(configured,
                       PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1);
}

std::vector<SearchRoot> search_roots(uint32_t location) {
  std::vector<SearchRoot> roots;
  if (location == PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_ALL_V1 ||
      location == PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1) {
    const char* home_directory = g_get_home_dir();
    const std::filesystem::path home(home_directory != nullptr ? home_directory : "");
    append_pictures_root(roots, home);
    if (const char* pictures = std::getenv("XDG_PICTURES_DIR");
        pictures != nullptr && *pictures != '\0' &&
        !is_home_directory(pictures, home))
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
                 detail::supported_wallpaper_image(entry.path())) {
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
