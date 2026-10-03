#include "theme_model.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <openssl/evp.h>
#include <sstream>

namespace lattice::appearance {
namespace {

struct Rgb {
  float r;
  float g;
  float b;
};

struct ColorBin {
  uint32_t count = 0;
  uint64_t red = 0;
  uint64_t green = 0;
  uint64_t blue = 0;
};

Rgb mix(Rgb a, Rgb b, float amount) {
  return {a.r + (b.r - a.r) * amount,
          a.g + (b.g - a.g) * amount,
          a.b + (b.b - a.b) * amount};
}

void set_color(lattice_ui_theme_v1* theme, uint32_t role, Rgb color) {
  theme->colors[role][0] = color.r;
  theme->colors[role][1] = color.g;
  theme->colors[role][2] = color.b;
  theme->colors[role][3] = 1.0F;
}

Rgb profile_accent(StyleProfile profile, Rgb accent) {
  switch (profile) {
    case StyleProfile::retro:
      return mix(accent, {0.94F, 0.59F, 0.24F}, 0.45F);
    case StyleProfile::modern:
      return mix(accent, {0.31F, 0.78F, 0.83F}, 0.24F);
    case StyleProfile::compact:
    case StyleProfile::default_style:
      return accent;
  }
  return accent;
}

}  // namespace

std::string_view source_id(PaletteSource source) noexcept {
  switch (source) {
    case PaletteSource::nord: return "nord";
    case PaletteSource::solarized: return "solarized";
    case PaletteSource::wallpaper: return "wallpaper";
  }
  return "unknown";
}

std::string_view source_name(PaletteSource source) noexcept {
  switch (source) {
    case PaletteSource::nord: return "Nord palette";
    case PaletteSource::solarized: return "Solarized palette";
    case PaletteSource::wallpaper: return "Wallpaper";
  }
  return "Unknown palette";
}

std::string_view profile_id(StyleProfile profile) noexcept {
  switch (profile) {
    case StyleProfile::default_style: return "default";
    case StyleProfile::retro: return "retro";
    case StyleProfile::modern: return "modern";
    case StyleProfile::compact: return "compact";
  }
  return "unknown";
}

std::string_view profile_name(StyleProfile profile) noexcept {
  switch (profile) {
    case StyleProfile::default_style: return "Default";
    case StyleProfile::retro: return "Retro";
    case StyleProfile::modern: return "Modern";
    case StyleProfile::compact: return "Compact";
  }
  return "Unknown";
}

std::string generated_theme_id(const ThemeSelection& selection) {
  if (selection.source == PaletteSource::wallpaper)
    return "generated:wallpaper:" + selection.wallpaper_content_id + ":" +
           std::string(profile_id(selection.profile));
  return "generated:palette:" + std::string(source_id(selection.source)) +
         ":" + std::string(profile_id(selection.profile));
}

std::string generated_theme_label(const ThemeSelection& selection) {
  const auto source = selection.source == PaletteSource::wallpaper &&
                              !selection.wallpaper_label.empty()
                          ? selection.wallpaper_label
                          : std::string(source_name(selection.source));
  return source + " · " +
         std::string(profile_name(selection.profile)) + " · " +
         (selection.variant == ColorVariant::dark ? "Dark" : "Light");
}

lattice_ui_theme_v1 make_ui_theme(const ThemeSelection& selection) {
  const bool dark = selection.variant == ColorVariant::dark;
  Rgb accent = selection.source == PaletteSource::nord
                   ? Rgb{0.53F, 0.75F, 0.82F}
               : selection.source == PaletteSource::wallpaper
                   ? Rgb{selection.wallpaper_accent[0],
                         selection.wallpaper_accent[1],
                         selection.wallpaper_accent[2]}
                   : Rgb{0.15F, 0.55F, 0.82F};
  accent = profile_accent(selection.profile, accent);
  const Rgb canvas = selection.source == PaletteSource::nord
                         ? (dark ? Rgb{0.18F, 0.20F, 0.25F}
                                 : Rgb{0.94F, 0.95F, 0.97F})
                     : selection.source == PaletteSource::wallpaper
                         ? (dark ? Rgb{0.12F, 0.13F, 0.16F}
                                 : Rgb{0.95F, 0.95F, 0.93F})
                         : (dark ? Rgb{0.00F, 0.17F, 0.21F}
                                 : Rgb{0.99F, 0.97F, 0.91F});
  const Rgb text = dark ? Rgb{0.91F, 0.93F, 0.96F}
                        : Rgb{0.12F, 0.16F, 0.18F};
  const Rgb surface = dark ? mix(canvas, text, 0.10F)
                           : mix(canvas, text, 0.045F);

  lattice_ui_theme_v1 theme{};
  theme.struct_size = sizeof(theme);
  set_color(&theme, LATTICE_UI_COLOR_CANVAS, canvas);
  set_color(&theme, LATTICE_UI_COLOR_SURFACE, surface);
  set_color(&theme, LATTICE_UI_COLOR_SURFACE_VARIANT,
            mix(surface, accent, 0.14F));
  set_color(&theme, LATTICE_UI_COLOR_TEXT_PRIMARY, text);
  set_color(&theme, LATTICE_UI_COLOR_TEXT_SECONDARY,
            dark ? mix(text, canvas, 0.32F) : mix(text, canvas, 0.42F));
  set_color(&theme, LATTICE_UI_COLOR_ACCENT, accent);
  set_color(&theme, LATTICE_UI_COLOR_ON_ACCENT,
            dark ? Rgb{0.08F, 0.10F, 0.12F} : Rgb{0.98F, 0.98F, 0.98F});
  set_color(&theme, LATTICE_UI_COLOR_FOCUS,
            mix(accent, dark ? Rgb{1.0F, 1.0F, 1.0F}
                             : Rgb{0.0F, 0.0F, 0.0F},
                0.16F));
  set_color(&theme, LATTICE_UI_COLOR_DANGER, {0.78F, 0.25F, 0.29F});

  theme.font_size = selection.profile == StyleProfile::compact ? 14.0F : 16.0F;
  theme.line_height = 1.35F;
  theme.spacing = selection.profile == StyleProfile::compact ? 6.0F : 10.0F;
  theme.control_radius = selection.profile == StyleProfile::compact ? 4.0F : 9.0F;
  theme.focus_width = 2.0F;
  theme.motion_scale = 1.0F;
  return theme;
}

WallpaperPalette extract_wallpaper_palette(
    uint32_t width, uint32_t height, std::size_t row_stride,
    std::span<const uint8_t> rgba) {
  WallpaperPalette result;
  if (width == 0 || height == 0 ||
      row_stride < static_cast<std::size_t>(width) * 4 ||
      static_cast<uint64_t>(height - 1) * row_stride +
              static_cast<std::size_t>(width) * 4 >
          rgba.size())
    return result;

  std::array<ColorBin, 4096> bins{};
  std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
  unsigned int digest_size = 0;
  EVP_MD_CTX* hash_context = EVP_MD_CTX_new();
  if (hash_context == nullptr ||
      EVP_DigestInit_ex(hash_context, EVP_sha256(), nullptr) != 1) {
    EVP_MD_CTX_free(hash_context);
    return result;
  }
  for (uint32_t y = 0; y < height; ++y) {
    const auto row_offset = static_cast<std::size_t>(y) * row_stride;
    if (EVP_DigestUpdate(hash_context, rgba.data() + row_offset,
                         static_cast<std::size_t>(width) * 4) != 1) {
      EVP_MD_CTX_free(hash_context);
      return result;
    }
  }
  const bool hash_ok =
      EVP_DigestFinal_ex(hash_context, digest.data(), &digest_size) == 1;
  EVP_MD_CTX_free(hash_context);
  if (!hash_ok) return result;

  const uint64_t pixel_count = static_cast<uint64_t>(width) * height;
  const uint32_t step = static_cast<uint32_t>(
      std::max(1.0, std::ceil(std::sqrt(pixel_count / 250000.0))));
  for (uint32_t y = 0; y < height; y += step) {
    for (uint32_t x = 0; x < width; x += step) {
      const auto offset = static_cast<std::size_t>(y) * row_stride +
                          static_cast<std::size_t>(x) * 4;
      const uint8_t alpha = rgba[offset + 3];
      if (alpha == 0) continue;
      const uint32_t red = rgba[offset];
      const uint32_t green = rgba[offset + 1];
      const uint32_t blue = rgba[offset + 2];
      auto& bin = bins[((red >> 4) << 8) | ((green >> 4) << 4) | (blue >> 4)];
      bin.count += alpha;
      bin.red += static_cast<uint64_t>(red) * alpha;
      bin.green += static_cast<uint64_t>(green) * alpha;
      bin.blue += static_cast<uint64_t>(blue) * alpha;
    }
  }

  const ColorBin* best = nullptr;
  double best_score = -1.0;
  for (const auto& bin : bins) {
    if (bin.count == 0) continue;
    const double red = static_cast<double>(bin.red) / bin.count / 255.0;
    const double green = static_cast<double>(bin.green) / bin.count / 255.0;
    const double blue = static_cast<double>(bin.blue) / bin.count / 255.0;
    const double high = std::max({red, green, blue});
    const double low = std::min({red, green, blue});
    const double colorfulness = high == 0 ? 0 : (high - low) / high;
    const double score = bin.count * (0.35 + colorfulness);
    if (score > best_score) {
      best = &bin;
      best_score = score;
    }
  }

  if (best != nullptr && best->count != 0) {
    result.accent[0] = static_cast<float>(best->red) / best->count / 255.0F;
    result.accent[1] = static_cast<float>(best->green) / best->count / 255.0F;
    result.accent[2] = static_cast<float>(best->blue) / best->count / 255.0F;
  }
  std::ostringstream id;
  id << std::hex << std::setfill('0');
  for (unsigned int i = 0; i < digest_size; ++i)
    id << std::setw(2) << static_cast<unsigned int>(digest[i]);
  result.content_id = id.str();
  return result;
}

}  // namespace lattice::appearance
