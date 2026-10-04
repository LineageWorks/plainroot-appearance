#include "theme_model.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace lattice::appearance {
namespace {

struct Rgb {
  float r;
  float g;
  float b;
};

struct Hsl {
  float h;
  float s;
  float l;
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

Hsl to_hsl(Rgb color) {
  const float high = std::max({color.r, color.g, color.b});
  const float low = std::min({color.r, color.g, color.b});
  const float delta = high - low;
  Hsl result{0.0F, 0.0F, (high + low) * 0.5F};
  if (delta <= 0.00001F) return result;
  result.s = delta / (1.0F - std::abs(2.0F * result.l - 1.0F));
  if (high == color.r)
    result.h = 60.0F * std::fmod((color.g - color.b) / delta, 6.0F);
  else if (high == color.g)
    result.h = 60.0F * ((color.b - color.r) / delta + 2.0F);
  else
    result.h = 60.0F * ((color.r - color.g) / delta + 4.0F);
  if (result.h < 0.0F) result.h += 360.0F;
  return result;
}

Rgb from_hsl(Hsl color) {
  const float chroma = (1.0F - std::abs(2.0F * color.l - 1.0F)) * color.s;
  const float section = color.h / 60.0F;
  const float secondary = chroma *
      (1.0F - std::abs(std::fmod(section, 2.0F) - 1.0F));
  Rgb result{};
  if (section < 1.0F) result = {chroma, secondary, 0.0F};
  else if (section < 2.0F) result = {secondary, chroma, 0.0F};
  else if (section < 3.0F) result = {0.0F, chroma, secondary};
  else if (section < 4.0F) result = {0.0F, secondary, chroma};
  else if (section < 5.0F) result = {secondary, 0.0F, chroma};
  else result = {chroma, 0.0F, secondary};
  const float offset = color.l - chroma * 0.5F;
  return {result.r + offset, result.g + offset, result.b + offset};
}

float linear_channel(float value) {
  return value <= 0.04045F ? value / 12.92F
                           : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

float luminance(Rgb color) {
  return 0.2126F * linear_channel(color.r) +
         0.7152F * linear_channel(color.g) +
         0.0722F * linear_channel(color.b);
}

float contrast(Rgb a, Rgb b) {
  const float high = std::max(luminance(a), luminance(b));
  const float low = std::min(luminance(a), luminance(b));
  return (high + 0.05F) / (low + 0.05F);
}

Rgb from_triplet(const std::array<float, 3>& color) {
  return {color[0], color[1], color[2]};
}

std::array<float, 3> to_triplet(Rgb color) {
  return {color.r, color.g, color.b};
}

Rgb adjust_accent(Rgb source, std::size_t index, bool dark) {
  Hsl hsl = to_hsl(source);
  static constexpr std::array<float, wallpaper_palette_limit> offsets{
      0.0F, 0.10F, -0.10F, 0.18F, -0.18F};
  if (hsl.s < 0.12F) {
    static constexpr std::array<float, wallpaper_palette_limit> fallback_hues{
        195.0F, 265.0F, 165.0F, 42.0F, 335.0F};
    hsl.h = fallback_hues[index];
    hsl.s = 0.58F;
  }
  const float base_lightness = dark ? 0.64F : 0.34F;
  const float offset = dark ? offsets[index] : -offsets[index];
  hsl.l = std::clamp(base_lightness + offset, 0.20F, 0.82F);
  return from_hsl(hsl);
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

std::string_view palette_strategy_id(PaletteStrategy strategy) noexcept {
  switch (strategy) {
    case PaletteStrategy::balanced: return "balanced";
    case PaletteStrategy::dominant: return "dominant";
    case PaletteStrategy::vivid: return "vivid";
  }
  return "balanced";
}

std::string_view palette_strategy_name(PaletteStrategy strategy) noexcept {
  switch (strategy) {
    case PaletteStrategy::balanced: return "Balanced";
    case PaletteStrategy::dominant: return "Dominant colors";
    case PaletteStrategy::vivid: return "Vivid colors";
  }
  return "Balanced";
}

std::string generated_theme_id(const ThemeSelection& selection) {
  if (selection.source == PaletteSource::wallpaper)
    return "generated:wallpaper:" + selection.wallpaper_content_id + ":" +
           std::string(palette_strategy_id(selection.palette_strategy)) + ":" +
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
         (selection.source == PaletteSource::wallpaper
              ? std::string(palette_strategy_name(selection.palette_strategy)) +
                    " · "
              : std::string()) +
         std::string(profile_name(selection.profile)) + " · " +
         (selection.variant == ColorVariant::dark ? "Dark" : "Light");
}

lattice_ui_theme_v1 make_ui_theme(const ThemeSelection& selection) {
  const bool dark = selection.variant == ColorVariant::dark;
  const auto accent_palette = make_accent_palette(selection);
  const Rgb accent = from_triplet(accent_palette[0]);
  const Rgb secondary_accent = from_triplet(accent_palette[1]);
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
            mix(surface, secondary_accent, 0.14F));
  set_color(&theme, LATTICE_UI_COLOR_TEXT_PRIMARY, text);
  set_color(&theme, LATTICE_UI_COLOR_TEXT_SECONDARY,
            dark ? mix(text, canvas, 0.32F) : mix(text, canvas, 0.42F));
  set_color(&theme, LATTICE_UI_COLOR_ACCENT, accent);
  const Rgb black{0.04F, 0.05F, 0.06F};
  const Rgb white{0.98F, 0.98F, 0.98F};
  const Rgb on_accent = contrast(accent, black) >= contrast(accent, white)
                            ? black : white;
  set_color(&theme, LATTICE_UI_COLOR_ON_ACCENT, on_accent);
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

std::array<std::array<float, 3>, wallpaper_palette_limit>
make_accent_palette(const ThemeSelection& selection) {
  std::array<std::array<float, 3>, wallpaper_palette_limit> result{};
  Rgb fallback = selection.source == PaletteSource::nord
                     ? Rgb{0.53F, 0.75F, 0.82F}
                     : Rgb{0.15F, 0.55F, 0.82F};
  if (selection.source == PaletteSource::wallpaper &&
      selection.wallpaper_palette_size > 0) {
    const Rgb sampled = from_triplet(selection.wallpaper_palette[0].rgb);
    if (to_hsl(sampled).s >= 0.12F) fallback = sampled;
  }
  const bool dark = selection.variant == ColorVariant::dark;
  for (std::size_t index = 0; index < result.size(); ++index) {
    Rgb source = fallback;
    if (selection.source == PaletteSource::wallpaper &&
        index < selection.wallpaper_palette_size) {
      source = from_triplet(selection.wallpaper_palette[index].rgb);
    } else if (index > 0) {
      auto hsl = to_hsl(fallback);
      hsl.h = std::fmod(hsl.h + 27.0F * static_cast<float>(index), 360.0F);
      source = from_hsl(hsl);
    }
    auto adjusted = adjust_accent(source, index, dark);
    if (index == 0) adjusted = profile_accent(selection.profile, adjusted);
    result[index] = to_triplet(adjusted);
  }
  return result;
}

}  // namespace lattice::appearance
