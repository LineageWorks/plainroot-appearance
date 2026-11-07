#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <string>

namespace plainroot::appearance::detail {

inline bool supported_wallpaper_image(const std::filesystem::path& path) {
  auto extension = path.extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(),
                 [](unsigned char ch) {
                   return static_cast<char>(std::tolower(ch));
                 });
  constexpr std::array extensions{
      ".png",  ".jpg",  ".jpeg", ".gif",  ".bmp",  ".webp", ".jxl",
      ".tif",  ".tiff", ".svg",  ".avif", ".heif", ".heic", ".3fr",
      ".arw",  ".bay",  ".cap",  ".crw",  ".cr2",  ".cr3",  ".crn",
      ".dcr",  ".dng",  ".erf",  ".fff",  ".gpr",  ".iiq",  ".k25",
      ".kdc",  ".mdc",
      ".mef",  ".mos",  ".mrw",  ".nef",  ".nrw",  ".orf",  ".pef",
      ".ptx",  ".raf",  ".raw",  ".rwl",  ".rw2",  ".sr2",  ".srf",
      ".srw",  ".sti",  ".x3f",  ".jp2",  ".j2k",  ".tga",  ".pbm",
      ".pgm",  ".ppm",  ".pnm",  ".exr",  ".hdr",  ".rgbe",
  };
  return std::find(extensions.begin(), extensions.end(), extension) !=
         extensions.end();
}

}  // namespace plainroot::appearance::detail
