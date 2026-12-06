#include "cursor_theme_exporter.hpp"
#include "generated_file.hpp"

#include <X11/Xcursor/Xcursor.h>
#include <archive.h>
#include <archive_entry.h>
#include <cairo.h>
#include <fcntl.h>
#include <jansson.h>
#include <librsvg/rsvg.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>

namespace plainroot::appearance {
namespace {

namespace fs = std::filesystem;
constexpr std::string_view theme_name = "Plainroot-Oreo";
constexpr std::string_view hypr_manifest =
    "name = Plainroot-Oreo\ndescription = Oreo cursors recolored by Plainroot\n"
    "version = 1\ncursors_directory = hyprcursors\n";
constexpr std::array sizes{16, 24, 32, 48, 64, 96};
constexpr int artwork_size = 32;
constexpr auto asset_name = "plainroot-art/cursors/oreo";

struct Frame {
  std::string svg;
  int x, y, delay;
};

std::string load_text(const fs::path& path) {
  plainroot::core::filesystem::Buffer text;
  if (plainroot::core::filesystem::read_utf8(path.native(), text, {256 * 1024}) != PLAINROOT_CORE_FS_OK)
    throw std::runtime_error("unable to read " + path.string());
  return std::string(text.text());
}

class PendingTheme {
 public:
  explicit PendingTheme(const fs::path& parent) {
    fs::create_directories(parent);
    auto pattern = (parent / ".plainroot-oreo-XXXXXX").string();
    const auto* directory = mkdtemp(pattern.data());
    if (!directory) throw std::system_error(errno, std::generic_category(), parent.string());
    path_ = directory;
  }

  PendingTheme(const PendingTheme&) = delete;
  PendingTheme& operator=(const PendingTheme&) = delete;

  ~PendingTheme() {
    std::error_code ignored;
    fs::remove_all(path_, ignored);
  }

  const fs::path& path() const { return path_; }

  void publish(const fs::path& destination) {
    const auto type = fs::symlink_status(destination).type();
    if (type == fs::file_type::not_found) {
      fs::rename(path_, destination);
      return;
    }
    if (type != fs::file_type::directory || !fs::is_regular_file(destination / "manifest.hl") ||
        load_text(destination / "manifest.hl") != hypr_manifest)
      throw std::runtime_error("cursor destination already exists: " + destination.string());
    // Both formats and their aliases become visible together.
    if (renameat2(AT_FDCWD, path_.c_str(), AT_FDCWD, destination.c_str(), RENAME_EXCHANGE) != 0)
      throw std::system_error(errno, std::generic_category(), destination.string());
  }

 private:
  fs::path path_;
};

bool valid_name(std::string_view name) {
  return !name.empty() && name.size() < 80 && std::ranges::all_of(name, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '-' || c == '_';
  });
}

fs::path locate_sources(const fs::path& home) {
  if (home.is_absolute() && fs::is_regular_file(home / asset_name / "cursors.json"))
    return home / asset_name;
  const auto* xdg = std::getenv("XDG_DATA_DIRS");
  std::string_view paths = xdg && *xdg ? xdg : "/usr/local/share:/usr/share";
  while (!paths.empty()) {
    const auto separator = paths.find(':');
    const fs::path base(paths.substr(0, separator));
    if (base.is_absolute() && fs::is_regular_file(base / asset_name / "cursors.json"))
      return base / asset_name;
    if (separator == std::string_view::npos) break;
    paths.remove_prefix(separator + 1);
  }
  return {};
}

std::string render_svg(std::string svg, const plainroot_ui_theme_v3& theme) {
  const auto color = [&](plainroot_ui_color_role_v3 role) {
    const auto& value = theme.colors[role];
    return std::format("#{:02X}{:02X}{:02X}", std::lround(value[0] * 255),
                       std::lround(value[1] * 255), std::lround(value[2] * 255));
  };
  const std::pair<std::string_view, std::string> replacements[]{
      {"{{ background }}", color(PLAINROOT_UI_COLOR_PRIMARY_V3)},
      {"{{ label }}", color(PLAINROOT_UI_COLOR_ON_PRIMARY_V3)},
      {"{{ shadow }}", color(PLAINROOT_UI_COLOR_SHADOW_V3)},
      {"{{ shadowopacity }}", "0.42"}, {"{{ opacity }}", "1"},
  };
  for (const auto& [placeholder, value] : replacements) {
    for (size_t at = svg.find(placeholder); at != std::string::npos;
         at = svg.find(placeholder, at + value.size()))
      svg.replace(at, placeholder.size(), value);
  }
  if (svg.contains("{{")) throw std::runtime_error("unrecognized Oreo SVG token");
  return svg;
}

std::vector<Frame> load_frames(const fs::path& source, const json_t* frames,
                               const plainroot_ui_theme_v3& theme) {
  if (!json_is_array(frames) || json_array_size(frames) == 0 || json_array_size(frames) > 60)
    throw std::runtime_error("invalid Oreo frame list");
  std::vector<Frame> result;
  size_t index;
  json_t* row;
  json_array_foreach(frames, index, row) {
    const auto* name = json_string_value(json_array_get(row, 0));
    const auto* x = json_array_get(row, 1);
    const auto* y = json_array_get(row, 2);
    const auto* delay = json_array_get(row, 3);
    const auto hotspot = [](const json_t* value) {
      return json_is_integer(value) && json_integer_value(value) >= 0 &&
             json_integer_value(value) < artwork_size;
    };
    if (json_array_size(row) != 4 || !name || !valid_name(name) || !hotspot(x) || !hotspot(y) ||
        !json_is_integer(delay) || json_integer_value(delay) < 0 || json_integer_value(delay) > 2000 ||
        (json_array_size(frames) > 1 && json_integer_value(delay) == 0))
      throw std::runtime_error("invalid Oreo frame name, hotspot, or delay");
    result.push_back({render_svg(load_text(source / "svg" / (std::string(name) + ".svg")), theme),
                      static_cast<int>(json_integer_value(x)), static_cast<int>(json_integer_value(y)),
                      static_cast<int>(json_integer_value(delay))});
  }
  if (std::ranges::any_of(result, [&](const auto& frame) {
        return frame.x != result.front().x || frame.y != result.front().y;
      }))
    throw std::runtime_error("Oreo animation frames must share a hotspot");
  return result;
}

void add_images(XcursorImages* images, const Frame& frame) {
  const auto* bytes = reinterpret_cast<const guint8*>(frame.svg.data());
  std::unique_ptr<RsvgHandle, decltype(&g_object_unref)> svg(
      rsvg_handle_new_from_data(bytes, frame.svg.size(), nullptr), g_object_unref);
  if (!svg) throw std::runtime_error("unable to decode the Oreo SVG");
  for (int size : sizes) {
    auto* image = XcursorImageCreate(size, size);
    if (!image) throw std::bad_alloc();
    images->images[images->nimage++] = image;
    image->size = size;
    image->xhot = std::min(size - 1, (frame.x * size + artwork_size / 2) / artwork_size);
    image->yhot = std::min(size - 1, (frame.y * size + artwork_size / 2) / artwork_size);
    image->delay = frame.delay;
    std::fill_n(image->pixels, size * size, 0);
    std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)> surface(
        cairo_image_surface_create_for_data(reinterpret_cast<unsigned char*>(image->pixels),
            CAIRO_FORMAT_ARGB32, size, size, size * sizeof(XcursorPixel)), cairo_surface_destroy);
    std::unique_ptr<cairo_t, decltype(&cairo_destroy)> context(cairo_create(surface.get()), cairo_destroy);
    const RsvgRectangle rect{0, 0, static_cast<double>(size), static_cast<double>(size)};
    if (!rsvg_handle_render_document(svg.get(), context.get(), &rect, nullptr) ||
        cairo_status(context.get()) != CAIRO_STATUS_SUCCESS)
      throw std::runtime_error("unable to render the Oreo SVG");
    cairo_surface_flush(surface.get());
  }
}

void write_bytes(const fs::path& path, std::span<const std::byte> contents) {
  int32_t error = 0;
  const auto result = plainroot::core::filesystem::write_bytes(
      path.native(), contents, {PLAINROOT_CORE_FS_WRITE_PRESERVE_PERMISSIONS}, &error);
  if (result != PLAINROOT_CORE_FS_OK)
    throw std::runtime_error(path.string() + ": " + detail::filesystem_error_text(result, error));
}

void write_xcursor(const fs::path& path, const std::vector<Frame>& frames) {
  std::unique_ptr<XcursorImages, decltype(&XcursorImagesDestroy)> images(
      XcursorImagesCreate(static_cast<int>(frames.size() * sizes.size())), XcursorImagesDestroy);
  if (!images) throw std::bad_alloc();
  // XcursorImagesCreate allocates slots but leaves nimage at zero.
  for (const auto& frame : frames) add_images(images.get(), frame);
  char* buffer = nullptr;
  size_t count = 0;
  auto* file = open_memstream(&buffer, &count);
  if (!file) throw std::runtime_error("unable to encode the Xcursor file");
  const bool saved = XcursorFileSaveImages(file, images.get());
  const int closed = fclose(file);
  std::unique_ptr<char, decltype(&std::free)> bytes(buffer, std::free);
  if (!saved || closed != 0) throw std::runtime_error("unable to encode the Xcursor file");
  write_bytes(path, std::as_bytes(std::span(buffer, count)));
}

void add_archive_entry(archive* zip, const std::string& name, std::string_view contents) {
  std::unique_ptr<struct archive_entry, decltype(&archive_entry_free)> entry(
      archive_entry_new(), archive_entry_free);
  if (!entry) throw std::bad_alloc();
  archive_entry_set_pathname(entry.get(), name.c_str());
  archive_entry_set_size(entry.get(), contents.size());
  archive_entry_set_filetype(entry.get(), AE_IFREG);
  archive_entry_set_perm(entry.get(), 0644);
  if (archive_write_header(zip, entry.get()) != ARCHIVE_OK ||
      archive_write_data(zip, contents.data(), contents.size()) != static_cast<la_ssize_t>(contents.size()))
    throw std::runtime_error("unable to encode Hyprcursor shape");
}

void write_hyprcursor(const fs::path& path, const std::vector<Frame>& frames,
                      const std::vector<std::string>& aliases) {
  std::string meta = std::format("hotspot_x = {:.6f}\nhotspot_y = {:.6f}\nresize_algorithm = none\n",
      frames.front().x / static_cast<double>(artwork_size), frames.front().y / static_cast<double>(artwork_size));
  size_t capacity = 64 * 1024;
  for (const auto& frame : frames) capacity += frame.svg.size() + 256;
  std::vector<std::byte> buffer(capacity);
  size_t used = 0;
  std::unique_ptr<archive, decltype(&archive_write_free)> zip(archive_write_new(), archive_write_free);
  if (!zip) throw std::bad_alloc();
  if (archive_write_set_format_zip(zip.get()) != ARCHIVE_OK ||
      archive_write_set_bytes_per_block(zip.get(), 1) != ARCHIVE_OK ||
      archive_write_open_memory(zip.get(), buffer.data(), buffer.size(), &used) != ARCHIVE_OK)
    throw std::runtime_error("unable to prepare the Hyprcursor archive");
  for (size_t index = 0; index < frames.size(); ++index) {
    const auto filename = std::format("frame-{}.svg", index);
    meta += std::format("define_size = 0, {}, {}\n", filename, frames[index].delay);
    add_archive_entry(zip.get(), filename, frames[index].svg);
  }
  for (const auto& alias : aliases) meta += "define_override = " + alias + "\n";
  add_archive_entry(zip.get(), "meta.hl", meta);
  if (archive_write_close(zip.get()) != ARCHIVE_OK)
    throw std::runtime_error("unable to finish the Hyprcursor archive");
  write_bytes(path, std::span(buffer.data(), used));
}

void write_pack(const fs::path& source, const fs::path& destination,
                const plainroot_ui_theme_v3& theme) {
  const auto manifest = load_text(source / "cursors.json");
  json_error_t parse_error{};
  std::unique_ptr<json_t, decltype(&json_decref)> spec(
      json_loadb(manifest.data(), manifest.size(), JSON_REJECT_DUPLICATES, &parse_error), json_decref);
  const auto* shapes = json_object_get(spec.get(), "shapes");
  auto* aliases = json_object_get(spec.get(), "aliases");
  if (!spec || json_integer_value(json_object_get(spec.get(), "schema_version")) != 1 ||
      !json_is_object(shapes) || !json_is_object(aliases) || json_object_size(shapes) > 128 ||
      json_object_size(aliases) > 512 || !json_object_get(shapes, "default"))
    throw std::runtime_error("invalid Oreo cursor manifest");

  std::map<std::string, std::vector<std::string>> by_shape;
  const char* name;
  json_t* value;
  json_object_foreach(aliases, name, value) {
    const char* target = json_string_value(value);
    if (!valid_name(name) || !target || !json_object_get(shapes, target) || json_object_get(shapes, name))
      throw std::runtime_error("invalid Oreo cursor alias");
    by_shape[target].emplace_back(name);
  }

  const auto xcursor = destination / "cursors";
  const auto hyprcursor = destination / "hyprcursors";
  for (const auto& path : {xcursor, hyprcursor}) fs::create_directories(path);
  auto* entries = json_object_get(spec.get(), "shapes");
  json_object_foreach(entries, name, value) {
    if (!valid_name(name)) throw std::runtime_error("invalid Oreo shape name");
    const auto frames = load_frames(source, value, theme);
    write_xcursor(xcursor / name, frames);
    write_hyprcursor(hyprcursor / (std::string(name) + ".hlc"), frames, by_shape[name]);
    for (const auto& alias : by_shape[name]) fs::create_symlink(name, xcursor / alias);
  }

  std::string error;
  const auto write = [&](const char* name, std::string_view text) {
    if (!detail::write_generated_file(destination / name, text, &error))
      throw std::runtime_error(error);
  };
  write("index.theme", "[Icon Theme]\nName=Plainroot Oreo\nComment=Oreo cursors recolored by Plainroot\nInherits=Adwaita\n");
  write("cursor.theme", "[Icon Theme]\nName=Plainroot Oreo\nInherits=Adwaita\n");
  write("manifest.hl", hypr_manifest);
  write("LICENSE", load_text(source / "LICENSE"));
  write("AUTHORS", load_text(source / "AUTHORS"));
}

}  // namespace

bool export_cursor_theme(const ThemeSelection& selection, const fs::path& data_directory,
                         std::string* error) {
  try {
    const auto source = locate_sources(data_directory);
    if (source.empty()) return true;
    PendingTheme pending(data_directory / "icons");
    write_pack(source, pending.path(), make_ui_theme(selection));
    pending.publish(data_directory / "icons" / theme_name);
    return true;
  } catch (const std::exception& failure) {
    if (error) *error = "unable to generate the Oreo cursor theme: " + std::string(failure.what());
    return false;
  }
}

}  // namespace plainroot::appearance
