#include "theme_model.hpp"
#include "i18n.hpp"

#include <array>

namespace plainroot::appearance {
namespace {

bool split_fields(std::string_view value, std::array<std::string_view, 5>* fields,
                  std::size_t* count) {
  if (fields == nullptr || count == nullptr) return false;
  *count = 0;
  while (true) {
    if (*count == fields->size()) return false;
    const auto delimiter = value.find(':');
    (*fields)[(*count)++] = value.substr(0, delimiter);
    if (delimiter == std::string_view::npos) return true;
    value.remove_prefix(delimiter + 1);
  }
}

bool parse_profile(std::string_view value, StyleProfile* profile) {
  if (profile == nullptr) return false;
  if (value == "default") *profile = StyleProfile::default_style;
  else if (value == "retro") *profile = StyleProfile::retro;
  else if (value == "modern") *profile = StyleProfile::modern;
  else if (value == "compact") *profile = StyleProfile::compact;
  else return false;
  return true;
}

bool parse_strategy(std::string_view value, PaletteStrategy* strategy) {
  if (strategy == nullptr) return false;
  if (value == "balanced") *strategy = PaletteStrategy::balanced;
  else if (value == "dominant") *strategy = PaletteStrategy::dominant;
  else if (value == "vivid") *strategy = PaletteStrategy::vivid;
  else return false;
  return true;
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
    case PaletteSource::nord: return tr("Nord palette");
    case PaletteSource::solarized: return tr("Solarized palette");
    case PaletteSource::wallpaper: return tr("Wallpaper");
  }
  return tr("Unknown palette");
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
    case StyleProfile::default_style: return tr("Default");
    case StyleProfile::retro: return tr("Retro");
    case StyleProfile::modern: return tr("Modern");
    case StyleProfile::compact: return tr("Compact");
  }
  return tr("Unknown");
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
    case PaletteStrategy::balanced: return tr("Balanced");
    case PaletteStrategy::dominant: return tr("Dominant colors");
    case PaletteStrategy::vivid: return tr("Vivid colors");
  }
  return tr("Balanced");
}

bool parse_generated_theme_id(std::string_view id,
                              std::string_view color_scheme,
                              ThemeSelection* selection) {
  if (selection == nullptr) return false;
  std::array<std::string_view, 5> fields{};
  std::size_t field_count = 0;
  if (!split_fields(id, &fields, &field_count) || field_count < 4 ||
      fields[0] != "generated")
    return false;

  ThemeSelection parsed{};
  if (color_scheme == "prefer-light")
    parsed.variant = ColorVariant::light;
  else if (color_scheme == "prefer-dark")
    parsed.variant = ColorVariant::dark;

  if (fields[1] == "wallpaper") {
    if (field_count != 5 || fields[2].size() != 64) return false;
    for (const unsigned char byte : fields[2])
      if (!((byte >= '0' && byte <= '9') ||
            (byte >= 'a' && byte <= 'f') ||
            (byte >= 'A' && byte <= 'F')))
        return false;
    parsed.source = PaletteSource::wallpaper;
    parsed.wallpaper_content_id = fields[2];
    if (!parse_strategy(fields[3], &parsed.palette_strategy) ||
        !parse_profile(fields[4], &parsed.profile))
      return false;
  } else if (fields[1] == "palette") {
    if (field_count != 4) return false;
    if (fields[2] == "nord")
      parsed.source = PaletteSource::nord;
    else if (fields[2] == "solarized")
      parsed.source = PaletteSource::solarized;
    else
      return false;
    if (!parse_profile(fields[3], &parsed.profile)) return false;
  } else {
    return false;
  }
  *selection = parsed;
  return true;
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
         (selection.variant == ColorVariant::dark ? tr("Dark") : tr("Light"));
}

}  // namespace plainroot::appearance
