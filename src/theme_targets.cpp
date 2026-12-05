#include "theme_targets.hpp"

#include "generated_file.hpp"

#include <jansson.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <stdexcept>

namespace plainroot::appearance {
namespace {

namespace fs = std::filesystem;
using Json = std::unique_ptr<json_t, decltype(&json_decref)>;

constexpr size_t max_targets = 32;
constexpr size_t max_files = 8;
constexpr size_t max_template_size = 64 * 1024;
constexpr size_t max_bundle_size = 1024 * 1024;
constexpr std::array variants{"ui_theme", "ui_theme_light", "ui_theme_dark"};

bool safe_name(std::string_view value) {
  return !value.empty() && value.size() <= 128 && value.front() != '.' &&
         std::ranges::all_of(value, [](char c) {
           return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
         });
}

std::string_view string_value(const json_t* value) {
  const char* text = json_string_value(value);
  return text ? std::string_view(text, json_string_length(value)) : std::string_view{};
}

std::string read_text(const fs::path& path, size_t max_bytes) {
  plainroot::core::filesystem::Buffer buffer;
  const auto result = plainroot::core::filesystem::read_utf8(
      path.native(), buffer, {max_bytes});
  if (result != PLAINROOT_CORE_FS_OK)
    throw std::runtime_error("unable to read " + path.string() + ": " +
                             detail::filesystem_error_text(result, 0));
  return std::string(buffer.text());
}

std::map<std::string, fs::path> discover(const fs::path& data_home) {
  std::map<std::string, fs::path> result;
  const auto scan = [&](const fs::path& base) {
    if (!base.is_absolute()) return;
    const auto directory = base / "plainroot/appearance/generators";
    if (!fs::exists(directory)) return;
    for (const auto& entry : fs::directory_iterator(directory)) {
      const auto id = entry.path().filename().string();
      const auto manifest = entry.path() / "generator.json";
      if (!safe_name(id) || !fs::is_regular_file(manifest)) continue;
      result.try_emplace(id, manifest);
      if (result.size() > max_targets)
        throw std::runtime_error("too many theme generators");
    }
  };
  scan(data_home);
  const auto* env = std::getenv("XDG_DATA_DIRS");
  std::string_view paths = env && *env ? env : "/usr/local/share:/usr/share";
  while (!paths.empty()) {
    const auto end = paths.find(':');
    scan(paths.substr(0, end));
    if (end == std::string_view::npos) break;
    paths.remove_prefix(end + 1);
  }
  return result;
}

unsigned role_index(ThemeRoleNames roles, std::string_view name) {
  const auto role = std::ranges::find_if(roles, [name](const auto& entry) { return entry.first == name; });
  if (role == roles.end())
    throw std::runtime_error("unknown color role " + std::string(name));
  return role->second;
}

std::string color_hex(const json_t* components) {
  constexpr char hex[] = "0123456789ABCDEF";
  std::string color = "#";
  for (size_t channel = 0; channel < 3; ++channel) {
    const auto byte = std::lround(json_number_value(json_array_get(components, channel)) * 255.0);
    color += hex[byte >> 4];
    color += hex[byte & 15];
  }
  return color;
}

std::string render(std::string_view text, const json_t* bundle, ThemeRoleNames roles) {
  std::string result;
  while (!text.empty()) {
    const auto start = text.find("{{");
    result.append(text.substr(0, start));
    if (start == std::string_view::npos) break;
    text.remove_prefix(start + 2);
    const auto end = text.find("}}");
    if (end == std::string_view::npos)
      throw std::runtime_error("unclosed template expression");
    auto key = text.substr(0, end);
    text.remove_prefix(end + 2);
    if (key == "variant") {
      result += string_value(json_object_get(bundle, "variant"));
      continue;
    }
    size_t variant = 0;
    if (key.starts_with("light.")) {
      variant = 1;
      key.remove_prefix(6);
    } else if (key.starts_with("dark.")) {
      variant = 2;
      key.remove_prefix(5);
    }
    const auto* colors = json_object_get(json_object_get(bundle, variants[variant]), "colors");
    result += color_hex(json_array_get(colors, role_index(roles, key)));
    if (result.size() > max_template_size)
      throw std::runtime_error("generated file exceeds the size limit");
  }
  if (result.size() > max_template_size)
    throw std::runtime_error("generated file exceeds the size limit");
  return result;
}

void add_native_theme(json_t* targets, const std::string& id, const json_t* bundle,
                      json_t* mapping, ThemeRoleNames roles) {
  Json target(json_object(), json_decref);
  if (!target) throw std::bad_alloc();
  for (const auto* variant : variants) {
    const auto* base = json_object_get(bundle, variant);
    Json snapshot(json_deep_copy(base), json_decref);
    if (!snapshot) throw std::bad_alloc();
    const auto* base_colors = json_object_get(base, "colors");
    auto* colors = json_object_get(snapshot.get(), "colors");
    const char* name;
    json_t* replacement;
    json_object_foreach(mapping, name, replacement) {
      const auto to = role_index(roles, name);
      const auto from = role_index(roles, string_value(replacement));
      if (json_array_set(colors, to, json_array_get(base_colors, from)) != 0)
        throw std::bad_alloc();
    }
    if (json_object_set(target.get(), variant, snapshot.get()) != 0)
      throw std::bad_alloc();
  }
  if (json_object_set(targets, id.c_str(), target.get()) != 0)
    throw std::bad_alloc();
}

void generate_target(const fs::path& manifest, const std::string& id, json_t* bundle,
                     json_t* targets, ThemeRoleNames roles, std::vector<ThemeTargetFile>& files) {
  const auto text = read_text(manifest, max_template_size);
  json_error_t problem{};
  Json spec(json_loadb(text.data(), text.size(), JSON_REJECT_DUPLICATES, &problem), json_decref);
  if (!spec) throw std::runtime_error(problem.text);
  if (json_integer_value(json_object_get(spec.get(), "schema_version")) != 1)
    throw std::runtime_error("unsupported generator schema version");
  auto* mapping = json_object_get(spec.get(), "ui_colors");
  auto* outputs = json_object_get(spec.get(), "outputs");
  if ((mapping && (!json_is_object(mapping) || json_object_size(mapping) == 0)) ||
      (outputs && (!json_is_object(outputs) || json_object_size(outputs) == 0 ||
                   json_object_size(outputs) > max_files)) || (!mapping && !outputs))
    throw std::runtime_error("expected ui_colors or up to eight outputs");
  if (mapping) add_native_theme(targets, id, bundle, mapping, roles);

  const char* name;
  json_t* value;
  json_object_foreach(outputs, name, value) {
    const auto input = string_value(value);
    if (!safe_name(name) || !safe_name(input))
      throw std::runtime_error("output and template names must be simple file names");
    const auto source = manifest.parent_path() / input;
    files.push_back({fs::path(id) / name, render(read_text(source, max_template_size), bundle, roles)});
  }
}

}  // namespace

bool generate_theme_targets(const fs::path& data_home, ThemeRoleNames roles,
                            std::string& bundle, std::vector<ThemeTargetFile>& files,
                            std::string* error) {
  try {
    const auto manifests = discover(data_home);
    if (manifests.empty()) return true;
    Json document(json_loadb(bundle.data(), bundle.size(), JSON_REJECT_DUPLICATES, nullptr), json_decref);
    Json targets(json_object(), json_decref);
    if (!document || !targets) throw std::bad_alloc();
    for (const auto& [id, manifest] : manifests) {
      try {
        generate_target(manifest, id, document.get(), targets.get(), roles, files);
      } catch (const std::runtime_error& failure) {
        throw std::runtime_error(manifest.string() + ": " + failure.what());
      }
    }
    if (json_object_size(targets.get()) > 0 &&
        json_object_set(document.get(), "ui_targets", targets.get()) != 0)
      throw std::bad_alloc();
    std::unique_ptr<char, decltype(&std::free)> serialized(
        json_dumps(document.get(), JSON_INDENT(2)), std::free);
    if (!serialized) throw std::bad_alloc();
    bundle = serialized.get();
    bundle += '\n';
    if (bundle.size() > max_bundle_size)
      throw std::runtime_error("the generated theme bundle exceeds the size limit");
    return true;
  } catch (const std::exception& failure) {
    if (error) *error = "unable to generate attached themes: " + std::string(failure.what());
    return false;
  }
}

bool write_theme_targets(const fs::path& data_home,
                         const std::vector<ThemeTargetFile>& files, std::string* error) {
  const auto root = data_home / "plainroot/appearance/targets";
  for (const auto& file : files) {
    const auto path = root / file.relative_path;
    if (!detail::create_generated_directories(path.parent_path(), "unable to create theme target directory", error) ||
        !detail::write_generated_file(path, file.contents, error))
      return false;
  }
  return true;
}

}  // namespace plainroot::appearance
