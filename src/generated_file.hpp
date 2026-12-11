#ifndef PLAINROOT_APPEARANCE_GENERATED_FILE_HPP
#define PLAINROOT_APPEARANCE_GENERATED_FILE_HPP

#include <plainroot/core/filesystem.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace plainroot::appearance::detail {

inline std::string filesystem_error_text(
    plainroot::core::filesystem::Result result, int32_t native_error) {
  if (result == PLAINROOT_CORE_FS_COMMITTED_NOT_DURABLE)
    return "contents were replaced, but directory durability was not confirmed";
  if (native_error != 0)
    return std::error_code(native_error, std::generic_category()).message();
  switch (result) {
    case PLAINROOT_CORE_FS_SYMLINK_REJECTED:
      return "destination is a symbolic link";
    case PLAINROOT_CORE_FS_TOO_LARGE:
      return "file exceeds the configured size limit";
    case PLAINROOT_CORE_FS_INVALID_UTF8:
      return "text is not valid UTF-8";
    case PLAINROOT_CORE_FS_NOT_SUPPORTED:
      return "filesystem object type is not supported";
    default:
      return "filesystem operation failed";
  }
}

inline bool create_generated_directories(const std::filesystem::path& path,
                                         std::string_view context,
                                         std::string* error) {
  int32_t native_error = 0;
  const auto result =
      plainroot::core::filesystem::create_directories(path.native(),
                                                      &native_error);
  if (result == PLAINROOT_CORE_FS_OK) return true;
  if (error != nullptr)
    *error = std::string(context) + ": " +
             filesystem_error_text(result, native_error);
  return false;
}

inline bool write_generated_file(const std::filesystem::path& path,
                                std::string_view contents,
                                std::string* error) {
  plainroot::core::filesystem::WriteOptions options;
  options.flags = PLAINROOT_CORE_FS_WRITE_PRESERVE_PERMISSIONS;
  int32_t native_error = 0;
  const auto result = plainroot::core::filesystem::write_utf8(
      path.native(), contents, options, &native_error);
  if (result == PLAINROOT_CORE_FS_OK) return true;
  if (error != nullptr)
    *error = "unable to write " + path.string() + ": " +
             filesystem_error_text(result, native_error);
  return false;
}

bool write_generated_alias(const std::filesystem::path& path,
                           std::string_view marker, std::string_view contents,
                           std::string* error);

}  // namespace plainroot::appearance::detail

#endif
