#include "theme_model.hpp"

namespace plainroot::appearance {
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

}  // namespace plainroot::appearance
