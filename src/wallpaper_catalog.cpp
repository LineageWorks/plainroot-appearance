#include "wallpaper_catalog.hpp"
#include "i18n.hpp"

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

std::vector<std::filesystem::path> search_roots() {
  std::vector<std::filesystem::path> roots;
  if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0')
    roots.emplace_back(std::filesystem::path(home) / "Pictures");
  if (const char* pictures = std::getenv("XDG_PICTURES_DIR");
      pictures != nullptr && *pictures != '\0')
    roots.emplace_back(pictures);
  if (const char* custom = std::getenv("PLAINROOT_APPEARANCE_WALLPAPER_DIR");
      custom != nullptr && *custom != '\0')
    roots.emplace_back(custom);
  roots.emplace_back("/usr/share/backgrounds");
  return roots;
}

std::string display_label(const std::filesystem::path& path) {
  const auto parent = path.parent_path().filename().string();
  if (parent.empty()) return path.filename().string();
  return path.filename().string() + "  ·  " + parent;
}

}  // namespace

std::vector<WallpaperSource> discover_wallpapers() {
  std::set<std::filesystem::path> unique_paths;
  for (const auto& root : search_roots()) {
    std::error_code error;
    if (!std::filesystem::is_directory(root, error)) continue;
    std::filesystem::recursive_directory_iterator current(
        root, std::filesystem::directory_options::skip_permission_denied,
        error);
    const std::filesystem::recursive_directory_iterator end;
    while (!error && current != end && unique_paths.size() < k_max_sources) {
      const auto& entry = *current;
      if (entry.is_directory(error) && current.depth() >= 2)
        current.disable_recursion_pending();
      else if (!error && entry.is_regular_file(error) &&
               supported_image(entry.path()))
        unique_paths.insert(entry.path().lexically_normal());
      current.increment(error);
      if (error) error.clear();
    }
  }

  std::vector<WallpaperSource> sources;
  sources.reserve(unique_paths.size());
  for (const auto& path : unique_paths)
    sources.push_back({path, display_label(path)});
  std::sort(sources.begin(), sources.end(), [](const auto& first,
                                                const auto& second) {
    return first.label < second.label;
  });
  return sources;
}

bool include_assigned_wallpaper(std::vector<WallpaperSource>* wallpapers,
                                std::string_view assigned_path,
                                bool primary) {
  if (wallpapers == nullptr || assigned_path.empty()) return false;
  const std::filesystem::path path(assigned_path);
  if (!supported_image(path)) return false;
  std::error_code error;
  if (!std::filesystem::is_regular_file(path, error) || error) return false;

  const auto normalized = path.lexically_normal();
  const auto found = std::find_if(
      wallpapers->begin(), wallpapers->end(), [&](const WallpaperSource& item) {
        return item.path.lexically_normal() == normalized;
      });
  if (found != wallpapers->end()) {
    if (!found->assigned) {
      found->label = format(trf("Assigned monitor wallpaper · %s"),
                            found->label.c_str());
      found->assigned = true;
    }
    if (!primary) return true;
    WallpaperSource source = *found;
    wallpapers->erase(found);
    wallpapers->insert(wallpapers->begin(), std::move(source));
    return true;
  }
  WallpaperSource source{
      normalized,
      format(trf("Assigned monitor wallpaper · %s"),
             display_label(normalized).c_str()),
      true};
  if (primary)
    wallpapers->insert(wallpapers->begin(), std::move(source));
  else
    wallpapers->push_back(std::move(source));
  return true;
}

}  // namespace plainroot::appearance
