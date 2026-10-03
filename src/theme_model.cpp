#include "theme_model.hpp"

#include <algorithm>

namespace lattice::appearance {
namespace {

struct Rgb {
  float r;
  float g;
  float b;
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
  }
  return "unknown";
}

std::string_view source_name(PaletteSource source) noexcept {
  switch (source) {
    case PaletteSource::nord: return "Nord palette";
    case PaletteSource::solarized: return "Solarized palette";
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
  return "generated:palette:" + std::string(source_id(selection.source)) +
         ":" + std::string(profile_id(selection.profile));
}

std::string generated_theme_label(const ThemeSelection& selection) {
  return std::string(source_name(selection.source)) + " · " +
         std::string(profile_name(selection.profile)) + " · " +
         (selection.variant == ColorVariant::dark ? "Dark" : "Light");
}

lattice_ui_theme_v1 make_ui_theme(const ThemeSelection& selection) {
  const bool dark = selection.variant == ColorVariant::dark;
  Rgb accent = selection.source == PaletteSource::nord
                   ? Rgb{0.53F, 0.75F, 0.82F}
                   : Rgb{0.15F, 0.55F, 0.82F};
  accent = profile_accent(selection.profile, accent);
  const Rgb canvas = selection.source == PaletteSource::nord
                         ? (dark ? Rgb{0.18F, 0.20F, 0.25F}
                                 : Rgb{0.94F, 0.95F, 0.97F})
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

}  // namespace lattice::appearance
