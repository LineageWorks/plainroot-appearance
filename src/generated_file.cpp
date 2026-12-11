#include "generated_file.hpp"

#include <gio/gio.h>

namespace plainroot::appearance::detail {

bool write_generated_alias(const std::filesystem::path& path,
                           std::string_view marker, std::string_view contents,
                           std::string* error) {
  namespace fs = plainroot::core::filesystem;
  g_autoptr(GFile) file = g_file_new_for_path(path.c_str());
  g_autoptr(GError) lookup_error = nullptr;
  g_autoptr(GFileInfo) info = g_file_query_info(
      file, G_FILE_ATTRIBUTE_STANDARD_TYPE "," G_FILE_ATTRIBUTE_ETAG_VALUE,
      G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, nullptr, &lookup_error);
  if (info == nullptr) {
    if (g_error_matches(lookup_error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND)) {
      fs::WriteOptions options;
      options.flags = PLAINROOT_CORE_FS_WRITE_NO_REPLACE;
      int32_t native_error = 0;
      const auto result = fs::write_utf8(path.native(), contents, options,
                                         &native_error);
      if (result == PLAINROOT_CORE_FS_OK ||
          result == PLAINROOT_CORE_FS_ALREADY_EXISTS ||
          result == PLAINROOT_CORE_FS_SYMLINK_REJECTED ||
          result == PLAINROOT_CORE_FS_IS_DIRECTORY)
        return true;
      if (error != nullptr)
        *error = "unable to write " + path.string() + ": " +
                 filesystem_error_text(result, native_error);
      return false;
    }
    if (error != nullptr)
      *error = "unable to inspect " + path.string() + ": " +
               lookup_error->message;
    return false;
  }

  const char* etag = g_file_info_get_etag(info);
  if (g_file_info_get_file_type(info) != G_FILE_TYPE_REGULAR || etag == nullptr)
    return true;
  fs::Buffer current;
  constexpr fs::ReadOptions read_options{64 * 1024};
  if (fs::read_utf8(path.native(), current, read_options) != PLAINROOT_CORE_FS_OK ||
      !current.text().starts_with(marker) || current.text() == contents)
    return true;

  // Treat a concurrently changed alias as user-owned. The canonical export
  // is already available under Appearance's data directory.
  g_autoptr(GError) write_error = nullptr;
  const auto flags = static_cast<GFileCreateFlags>(
      G_FILE_CREATE_PRIVATE | G_FILE_CREATE_REPLACE_DESTINATION);
  if (g_file_replace_contents(file, contents.data(), contents.size(), etag,
                              false, flags, nullptr, nullptr, &write_error) ||
      g_error_matches(write_error, G_IO_ERROR, G_IO_ERROR_WRONG_ETAG))
    return true;
  if (error != nullptr)
    *error = "unable to write " + path.string() + ": " + write_error->message;
  return false;
}

}  // namespace plainroot::appearance::detail
