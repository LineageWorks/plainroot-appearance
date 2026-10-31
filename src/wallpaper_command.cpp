#include "i18n.hpp"
#include "wallpaper_command.hpp"

#include <plainroot/appearance/operations.h>

#include <json-glib/json-glib.h>

#include <cstdio>
#include <cstring>

namespace {

using plainroot::appearance::tr;
using plainroot::appearance::trf;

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
  JsonBuilder* builder = json_builder_new();
  json_builder_begin_object(builder);
  json_builder_set_member_name(builder, "schema_version");
  json_builder_add_int_value(builder, 1);
  json_builder_set_member_name(builder, "operation");
  json_builder_add_string_value(builder, "appearance.wallpapers");
  json_builder_set_member_name(builder, "location");
  json_builder_add_string_value(builder, location_id(requested_location));
  json_builder_set_member_name(builder, "wallpapers");
  json_builder_begin_array(builder);
  for (size_t index = 0; index < count; ++index) {
    plainroot_appearance_wallpaper_v1 wallpaper{};
    wallpaper.struct_size = sizeof(wallpaper);
    if (plainroot_appearance_wallpaper_catalog_get_v1(
            catalog, index, &wallpaper) != PLAINROOT_APPEARANCE_RESULT_OK)
      continue;
    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "path");
    json_builder_add_string_value(builder, wallpaper.path);
    json_builder_set_member_name(builder, "label");
    json_builder_add_string_value(builder, wallpaper.label);
    json_builder_set_member_name(builder, "location");
    json_builder_add_string_value(builder, location_id(wallpaper.location));
    json_builder_end_object(builder);
  }
  json_builder_end_array(builder);
  json_builder_end_object(builder);

  JsonNode* root = json_builder_get_root(builder);
  JsonGenerator* generator = json_generator_new();
  json_generator_set_root(generator, root);
  gchar* output = json_generator_to_data(generator, nullptr);
  std::puts(output == nullptr ? "{}" : output);
  g_free(output);
  json_node_free(root);
  g_object_unref(generator);
  g_object_unref(builder);
}

void print_error(bool json, const char* error_code, const char* message) {
  if (!json) {
    std::fprintf(stderr, "%s\n", message);
    return;
  }
  JsonBuilder* builder = json_builder_new();
  json_builder_begin_object(builder);
  json_builder_set_member_name(builder, "schema_version");
  json_builder_add_int_value(builder, 1);
  json_builder_set_member_name(builder, "error");
  json_builder_begin_object(builder);
  json_builder_set_member_name(builder, "code");
  json_builder_add_string_value(builder, error_code);
  json_builder_set_member_name(builder, "message");
  json_builder_add_string_value(builder, message);
  json_builder_end_object(builder);
  json_builder_end_object(builder);
  JsonNode* root = json_builder_get_root(builder);
  JsonGenerator* generator = json_generator_new();
  json_generator_set_root(generator, root);
  gchar* output = json_generator_to_data(generator, nullptr);
  std::fprintf(stderr, "%s\n", output == nullptr ? "{}" : output);
  g_free(output);
  json_node_free(root);
  g_object_unref(generator);
  g_object_unref(builder);
}

void print_usage(bool json) {
  const char* usage = tr("Usage: plainroot-appearance wallpapers "
                        "[--location all|system|home] [--json]");
  if (json) {
    JsonBuilder* builder = json_builder_new();
    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "schema_version");
    json_builder_add_int_value(builder, 1);
    json_builder_set_member_name(builder, "usage");
    json_builder_add_string_value(builder, usage);
    json_builder_end_object(builder);
    JsonNode* root = json_builder_get_root(builder);
    JsonGenerator* generator = json_generator_new();
    json_generator_set_root(generator, root);
    gchar* output = json_generator_to_data(generator, nullptr);
    std::puts(output == nullptr ? "{}" : output);
    g_free(output);
    json_node_free(root);
    g_object_unref(generator);
    g_object_unref(builder);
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
