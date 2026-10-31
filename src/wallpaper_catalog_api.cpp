#include <plainroot/appearance/operations.h>

#include "wallpaper_catalog_discovery.hpp"

#include <algorithm>
#include <cstring>
#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace {

void set_error(char* buffer, std::size_t capacity, const char* message) {
  if (buffer == nullptr || capacity == 0) return;
  const auto length = std::min(capacity - 1, std::strlen(message));
  if (length > 0) std::memcpy(buffer, message, length);
  buffer[length] = '\0';
}

}  // namespace

struct plainroot_appearance_wallpaper_catalog_v1 {
  std::vector<plainroot::appearance::WallpaperCatalogEntry> entries;
};

extern "C" {

plainroot_appearance_result_v1
plainroot_appearance_wallpaper_catalog_create_v1(
    uint32_t location,
    plainroot_appearance_wallpaper_catalog_v1** catalog,
    char* error_buffer, size_t error_buffer_size) {
  if (error_buffer != nullptr && error_buffer_size > 0) error_buffer[0] = '\0';
  if (catalog == nullptr) return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  *catalog = nullptr;
  if (location > PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_SYSTEM_V1)
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  try {
    auto* result = new plainroot_appearance_wallpaper_catalog_v1;
    result->entries = plainroot::appearance::discover_wallpaper_entries(location);
    *catalog = result;
    return PLAINROOT_APPEARANCE_RESULT_OK;
  } catch (const std::exception& exception) {
    set_error(error_buffer, error_buffer_size, exception.what());
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  } catch (...) {
    set_error(error_buffer, error_buffer_size, "wallpaper discovery failed");
    return PLAINROOT_APPEARANCE_RESULT_INTERNAL_ERROR;
  }
}

size_t plainroot_appearance_wallpaper_catalog_count_v1(
    const plainroot_appearance_wallpaper_catalog_v1* catalog) {
  return catalog == nullptr ? 0 : catalog->entries.size();
}

plainroot_appearance_result_v1 plainroot_appearance_wallpaper_catalog_get_v1(
    const plainroot_appearance_wallpaper_catalog_v1* catalog, size_t index,
    plainroot_appearance_wallpaper_v1* wallpaper) {
  if (catalog == nullptr || wallpaper == nullptr ||
      wallpaper->struct_size < sizeof(*wallpaper) ||
      index >= catalog->entries.size())
    return PLAINROOT_APPEARANCE_RESULT_INVALID_ARGUMENT;
  const auto caller_size = wallpaper->struct_size;
  const auto& entry = catalog->entries[index];
  *wallpaper = {};
  wallpaper->struct_size = caller_size;
  wallpaper->location = entry.location;
  wallpaper->path = entry.path.c_str();
  wallpaper->label = entry.label.c_str();
  return PLAINROOT_APPEARANCE_RESULT_OK;
}

void plainroot_appearance_wallpaper_catalog_destroy_v1(
    plainroot_appearance_wallpaper_catalog_v1* catalog) {
  delete catalog;
}

}  // extern "C"
