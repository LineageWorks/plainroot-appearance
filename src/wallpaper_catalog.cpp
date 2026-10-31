#include "wallpaper_catalog.hpp"
#include "i18n.hpp"

#include <plainroot/appearance/operations.h>

#include <algorithm>
#include <cctype>
#include <memory>
#include <stdexcept>
#include <utility>

namespace plainroot::appearance {
namespace {

struct CatalogDeleter {
  void operator()(
      plainroot_appearance_wallpaper_catalog_v1* catalog) const noexcept {
    plainroot_appearance_wallpaper_catalog_destroy_v1(catalog);
  }
};

bool supported_image(const std::filesystem::path& path) {
  auto extension = path.extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char ch) {
                   return static_cast<char>(std::tolower(ch));
                 });
  return extension == ".png" || extension == ".jpg" || extension == ".jpeg";
}

std::string display_label(const std::filesystem::path& path) {
  const auto parent = path.parent_path().filename().string();
  if (parent.empty()) return path.filename().string();
  return path.filename().string() + "  ·  " + parent;
}

}  // namespace

std::vector<WallpaperSource> discover_wallpapers() {
  plainroot_appearance_wallpaper_catalog_v1* raw_catalog = nullptr;
  char error[512] = {};
  const auto result = plainroot_appearance_wallpaper_catalog_create_v1(
      PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_ALL_V1, &raw_catalog, error,
      sizeof(error));
  if (result != PLAINROOT_APPEARANCE_RESULT_OK)
    throw std::runtime_error(error[0] == '\0' ? "wallpaper discovery failed"
                                              : error);
  std::unique_ptr<plainroot_appearance_wallpaper_catalog_v1, CatalogDeleter>
      catalog(raw_catalog);

  std::vector<WallpaperSource> sources;
  const auto count = plainroot_appearance_wallpaper_catalog_count_v1(
      catalog.get());
  sources.reserve(count);
  for (std::size_t index = 0; index < count; ++index) {
    plainroot_appearance_wallpaper_v1 item = {};
    item.struct_size = sizeof(item);
    if (plainroot_appearance_wallpaper_catalog_get_v1(
            catalog.get(), index, &item) != PLAINROOT_APPEARANCE_RESULT_OK ||
        item.path == nullptr || item.label == nullptr)
      throw std::runtime_error("wallpaper discovery returned an invalid entry");
    sources.push_back({item.path, item.label});
  }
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
