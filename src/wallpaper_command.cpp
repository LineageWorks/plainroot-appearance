#include "i18n.hpp"
#include "wallpaper_command.hpp"

#include <plainroot/appearance/operations.h>

#include <jansson.h>

#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {

using plainroot::appearance::tr;
using plainroot::appearance::trf;

struct JsonDeleter {
  void operator()(json_t* value) const noexcept { json_decref(value); }
};

using JsonOwner = std::unique_ptr<json_t, JsonDeleter>;

bool set_string(json_t* object, const char* key, const char* value) {
  JsonOwner item(json_string(value == nullptr ? "" : value));
  return item != nullptr && json_object_set(object, key, item.get()) == 0;
}

bool set_integer(json_t* object, const char* key, json_int_t value) {
  JsonOwner item(json_integer(value));
  return item != nullptr && json_object_set(object, key, item.get()) == 0;
}

void print_json(json_t* value, FILE* stream) {
  if (value == nullptr) {
    std::fputs("{}\n", stream);
    return;
  }
  char* output = json_dumps(value, JSON_COMPACT);
  if (output == nullptr) {
    std::fputs("{}\n", stream);
    return;
  }
  std::fprintf(stream, "%s\n", output);
  std::free(output);
}

const char* location_id(uint32_t location) {
  switch (location) {
    case PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1: return "home";
    case PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_SYSTEM_V1: return "system";
    default: return "all";
  }
}

const char* location_label(uint32_t location) {
  switch (location) {
    case PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1:
      return tr("Home");
    case PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_SYSTEM_V1:
      return tr("System");
    default: return tr("Unknown");
  }
}

void print_json(uint32_t requested_location,
                plainroot_appearance_wallpaper_catalog_v1* catalog,
                size_t count) {
  JsonOwner root(json_object());
  JsonOwner wallpapers(json_array());
  if (!root || !wallpapers ||
      !set_integer(root.get(), "schema_version", 1) ||
      !set_string(root.get(), "operation", "appearance.wallpapers") ||
      !set_string(root.get(), "location", location_id(requested_location))) {
    print_json(nullptr, stdout);
    return;
  }
  for (size_t index = 0; index < count; ++index) {
    plainroot_appearance_wallpaper_v1 wallpaper{};
    wallpaper.struct_size = sizeof(wallpaper);
    if (plainroot_appearance_wallpaper_catalog_get_v1(
            catalog, index, &wallpaper) != PLAINROOT_APPEARANCE_RESULT_OK)
      continue;
    JsonOwner item(json_object());
    if (!item || !set_string(item.get(), "path", wallpaper.path) ||
        !set_string(item.get(), "label", wallpaper.label) ||
        !set_string(item.get(), "location", location_id(wallpaper.location)) ||
        json_array_append(wallpapers.get(), item.get()) < 0) {
      print_json(nullptr, stdout);
      return;
    }
  }
  if (json_object_set(root.get(), "wallpapers", wallpapers.get()) < 0) {
    print_json(nullptr, stdout);
    return;
  }
  print_json(root.get(), stdout);
}

void print_error(bool json, const char* error_code, const char* message) {
  if (!json) {
    std::fprintf(stderr, "%s\n", message);
    return;
  }
  JsonOwner root(json_object());
  JsonOwner error_object(json_object());
  if (!root || !error_object ||
      !set_integer(root.get(), "schema_version", 1) ||
      !set_string(error_object.get(), "code", error_code) ||
      !set_string(error_object.get(), "message", message) ||
      json_object_set(root.get(), "error", error_object.get()) < 0) {
    print_json(nullptr, stderr);
    return;
  }
  print_json(root.get(), stderr);
}

void print_usage(bool json) {
  const char* usage = tr("Usage: plainroot-appearance wallpapers "
                        "[--location all|system|home] [--json]");
  if (json) {
    JsonOwner root(json_object());
    if (!root || !set_integer(root.get(), "schema_version", 1) ||
        !set_string(root.get(), "usage", usage)) {
      print_json(nullptr, stdout);
      return;
    }
    print_json(root.get(), stdout);
    return;
  }
  std::puts(tr(usage));
}

}  // namespace

int run_wallpaper_command(int argc, char** argv) {
  uint32_t location = PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_ALL_V1;
  bool location_seen = false;
  bool json = false;
  bool help = false;
  for (int index = 1; index < argc; ++index) {
    json = json || std::strcmp(argv[index], "--json") == 0;
    help = help || std::strcmp(argv[index], "--help") == 0 ||
           std::strcmp(argv[index], "-h") == 0;
  }
  if (help) {
    print_usage(json);
    return 0;
  }
  for (int index = 1; index < argc; ++index) {
    if (std::strcmp(argv[index], "wallpapers") == 0 ||
        std::strcmp(argv[index], "--debug") == 0)
      continue;
    if (std::strcmp(argv[index], "--json") == 0) {
      json = true;
    } else if (std::strcmp(argv[index], "--location") == 0 &&
               !location_seen && index + 1 < argc) {
      location_seen = true;
      const char* value = argv[++index];
      if (std::strcmp(value, "all") == 0) {
        location = PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_ALL_V1;
      } else if (std::strcmp(value, "home") == 0) {
        location = PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1;
      } else if (std::strcmp(value, "system") == 0) {
        location = PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_SYSTEM_V1;
      } else {
        print_error(json, "invalid_argument",
                    tr("Invalid location. Choose all, system, or home."));
        return 2;
      }
    } else {
      print_error(json, "invalid_argument",
                  tr("Invalid arguments. Use --help for command usage."));
      return 2;
    }
  }

  plainroot_appearance_wallpaper_catalog_v1* catalog = nullptr;
  char error[512] = {};
  if (plainroot_appearance_wallpaper_catalog_create_v1(
          location, &catalog, error, sizeof(error)) !=
      PLAINROOT_APPEARANCE_RESULT_OK) {
    print_error(json, "wallpaper_catalog_failed",
                tr("Could not list available wallpapers."));
    return 1;
  }

  const size_t count = plainroot_appearance_wallpaper_catalog_count_v1(catalog);
  if (json) {
    print_json(location, catalog, count);
  } else if (count == 0) {
    std::puts(tr("No wallpapers found."));
  } else {
    std::printf(trf("Available wallpapers: %zu\n"), count);
    for (size_t index = 0; index < count; ++index) {
      plainroot_appearance_wallpaper_v1 wallpaper{};
      wallpaper.struct_size = sizeof(wallpaper);
      if (plainroot_appearance_wallpaper_catalog_get_v1(
              catalog, index, &wallpaper) != PLAINROOT_APPEARANCE_RESULT_OK)
        continue;
      std::printf("%s: %s\n  %s\n", location_label(wallpaper.location),
                  wallpaper.label, wallpaper.path);
    }
  }
  plainroot_appearance_wallpaper_catalog_destroy_v1(catalog);
  return 0;
}
