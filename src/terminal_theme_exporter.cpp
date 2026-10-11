#include "terminal_theme_exporter.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string_view>
#include <unistd.h>

namespace plainroot::appearance {
namespace {

using Rgb = std::array<float, 3>;

std::filesystem::path data_directory() {
  const char* xdg_data = std::getenv("XDG_DATA_HOME");
  if (xdg_data != nullptr && *xdg_data != '\0') return xdg_data;
  const char* home = std::getenv("HOME");
  return std::filesystem::path(home == nullptr ? "." : home) / ".local" /
         "share";
}

std::filesystem::path config_directory() {
  const char* xdg_config = std::getenv("XDG_CONFIG_HOME");
  if (xdg_config != nullptr && *xdg_config != '\0') return xdg_config;
  const char* home = std::getenv("HOME");
  return std::filesystem::path(home == nullptr ? "." : home) / ".config";
}

Rgb color(const plainroot_ui_theme_v3& theme, std::size_t role) {
  return {theme.colors[role][0], theme.colors[role][1],
          theme.colors[role][2]};
}

unsigned channel(float value) {
  return static_cast<unsigned>(std::clamp(std::lround(value * 255.0F), 0L,
                                          255L));
}

std::string hex(const Rgb& rgb) {
  std::ostringstream output;
  output << '#' << std::uppercase << std::hex << std::setfill('0');
  for (const auto component : rgb)
    output << std::setw(2) << channel(component);
  return output.str();
}

unsigned xterm_index(const Rgb& rgb) {
  constexpr std::array<int, 6> levels{0, 95, 135, 175, 215, 255};
  const std::array<int, 3> input{static_cast<int>(channel(rgb[0])),
                                 static_cast<int>(channel(rgb[1])),
                                 static_cast<int>(channel(rgb[2]))};
  std::array<int, 3> cube{};
  unsigned cube_index = 16;
  for (std::size_t index = 0; index < input.size(); ++index) {
    const auto level = std::min_element(levels.begin(), levels.end(),
        [value = input[index]](int left, int right) {
          return std::abs(value - left) < std::abs(value - right);
        });
    cube[index] = *level;
    cube_index += static_cast<unsigned>(level - levels.begin()) *
                  (index == 0 ? 36u : index == 1 ? 6u : 1u);
  }
  const int cube_distance =
      (input[0] - cube[0]) * (input[0] - cube[0]) +
      (input[1] - cube[1]) * (input[1] - cube[1]) +
      (input[2] - cube[2]) * (input[2] - cube[2]);

  const int average = (input[0] + input[1] + input[2]) / 3;
  const int gray_step = std::clamp((average - 8 + 5) / 10, 0, 23);
  const int gray_level = 8 + gray_step * 10;
  const int gray_distance = (input[0] - gray_level) * (input[0] - gray_level) +
                            (input[1] - gray_level) * (input[1] - gray_level) +
                            (input[2] - gray_level) * (input[2] - gray_level);
  return static_cast<unsigned>(gray_distance < cube_distance
                                   ? 232 + gray_step
                                   : static_cast<int>(cube_index));
}

std::string theme_filename_stem(const ThemeSelection& selection) {
  std::string result = "plainroot_";
  for (const unsigned char byte : generated_theme_id(selection))
    result.push_back(std::isalnum(byte) ? static_cast<char>(std::tolower(byte))
                                        : '_');
  return result;
}

std::string starship_config(const ThemeSelection& selection,
                            const plainroot_ui_theme_v3& theme,
                            std::string_view palette_name,
                            std::string* error) {
  auto base_path = config_directory() / "starship.toml";
  if (const char* configured_path =
          std::getenv("PLAINROOT_STARSHIP_BASE_CONFIG");
      configured_path != nullptr && *configured_path != '\0')
    base_path = configured_path;

  std::ostringstream output;
  std::ifstream base(base_path, std::ios::binary);
  if (base) {
    bool in_root = true;
    bool palette_written = false;
    std::string line;
    while (std::getline(base, line)) {
      const auto first = line.find_first_not_of(" \t");
      const std::string_view trimmed = first == std::string::npos
          ? std::string_view{} : std::string_view(line).substr(first);
      if (in_root && !trimmed.empty() && trimmed.front() == '[' &&
          trimmed.find(']') != std::string_view::npos) {
        if (!palette_written) {
          output << "palette = '" << palette_name << "'\n";
          palette_written = true;
        }
        in_root = false;
      }
      if (in_root) {
        const auto equal = trimmed.find('=');
        if (equal != std::string_view::npos) {
          const auto key = trimmed.substr(0, equal);
          const auto key_end = key.find_last_not_of(" \t");
          if (key_end != std::string_view::npos &&
              key.substr(0, key_end + 1) == "palette") {
            if (!palette_written) {
              output << "palette = '" << palette_name << "'\n";
              palette_written = true;
            }
            continue;
          }
        }
      }
      output << line << '\n';
    }
    if (base.bad()) {
      if (error != nullptr)
        *error = "unable to read Starship configuration " + base_path.string();
      return {};
    }
    if (!palette_written) output << "palette = '" << palette_name << "'\n";
  } else {
    std::error_code filesystem_error;
    if (std::filesystem::exists(base_path, filesystem_error) || filesystem_error) {
      if (error != nullptr)
        *error = "unable to read Starship configuration " + base_path.string();
      return {};
    }
    output << "palette = '" << palette_name << "'\n";
  }

  const auto accents = make_accent_palette(selection);
  output << "\n[palettes." << palette_name << "]\n"
         << "black = '" << hex(color(theme, PLAINROOT_UI_COLOR_SURFACE_V3)) << "'\n"
         << "white = '" << hex(color(theme, PLAINROOT_UI_COLOR_ON_SURFACE_V3)) << "'\n"
         << "red = '" << hex(color(theme, PLAINROOT_UI_COLOR_ERROR_V3)) << "'\n"
         << "green = '" << hex(accents[0]) << "'\n"
         << "yellow = '" << hex(accents[1]) << "'\n"
         << "blue = '" << hex(color(theme, PLAINROOT_UI_COLOR_PRIMARY_V3)) << "'\n"
         << "purple = '" << hex(accents[3]) << "'\n"
         << "cyan = '" << hex(accents[4]) << "'\n";
  return output.str();
}

std::string bash_prompt(const plainroot_ui_theme_v3& theme) {
  const auto accent = color(theme, PLAINROOT_UI_COLOR_PRIMARY_V3);
  const auto secondary = color(theme, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3);
  const auto prompt = color(theme, PLAINROOT_UI_COLOR_ON_SURFACE_V3);
  std::ostringstream output;
  output << "# Generated by plainroot-appearance. Source this file from ~/.bashrc.\n"
         << "if [[ $- == *i* ]]; then\n"
         << "  PS1='\\[\\e[38;2;" << channel(accent[0]) << ';'
         << channel(accent[1]) << ';' << channel(accent[2])
         << "m\\]\\u@\\h \\[\\e[38;2;" << channel(secondary[0]) << ';'
         << channel(secondary[1]) << ';' << channel(secondary[2])
         << "m\\]\\w\\n\\[\\e[38;2;" << channel(prompt[0]) << ';'
         << channel(prompt[1]) << ';' << channel(prompt[2])
         << "m\\]\\$\\[\\e[0m\\] '\n"
         << "fi\n";
  return output.str();
}

void highlight(std::ostream& output, std::string_view group, const Rgb& fg,
               const Rgb& bg, std::string_view attributes = {}) {
  output << "highlight " << group << " guifg=" << hex(fg)
         << " guibg=" << hex(bg) << " ctermfg=" << xterm_index(fg)
         << " ctermbg=" << xterm_index(bg);
  if (!attributes.empty()) output << " gui=" << attributes << " cterm=" << attributes;
  output << '\n';
}

std::string vim_colorscheme(const plainroot_ui_theme_v3& theme,
                            const ThemeSelection& selection,
                            std::string_view scheme_name) {
  const bool dark = selection.variant == ColorVariant::dark;
  const auto canvas = color(theme, PLAINROOT_UI_COLOR_SURFACE_V3);
  const auto surface = color(theme, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3);
  const auto surface_variant = color(theme, PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3);
  const auto text = color(theme, PLAINROOT_UI_COLOR_ON_SURFACE_V3);
  const auto secondary = color(theme, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3);
  const auto accent = color(theme, PLAINROOT_UI_COLOR_PRIMARY_V3);
  const auto on_accent = color(theme, PLAINROOT_UI_COLOR_ON_PRIMARY_V3);
  const auto danger = color(theme, PLAINROOT_UI_COLOR_ERROR_V3);
  const auto accents = make_accent_palette(selection);

  std::ostringstream output;
  output << "\" Generated by plainroot-appearance.\n"
         << "highlight clear\n"
         << "if exists('syntax_on') | syntax reset | endif\n"
         << "let g:colors_name = '" << scheme_name << "'\n"
         << "set background=" << (dark ? "dark" : "light") << "\n\n";
  highlight(output, "Normal", text, canvas);
  highlight(output, "CursorLine", text, surface);
  highlight(output, "CursorLineNr", accent, surface);
  highlight(output, "LineNr", secondary, canvas);
  highlight(output, "Visual", text, surface_variant);
  highlight(output, "Search", on_accent, accent);
  highlight(output, "IncSearch", on_accent, accents[1]);
  highlight(output, "StatusLine", on_accent, accent);
  highlight(output, "StatusLineNC", secondary, surface_variant);
  highlight(output, "VertSplit", surface_variant, canvas);
  highlight(output, "Pmenu", text, surface);
  highlight(output, "PmenuSel", on_accent, accent);
  highlight(output, "Comment", secondary, canvas);
  highlight(output, "Constant", accents[1], canvas);
  highlight(output, "String", accents[2], canvas);
  highlight(output, "Character", accents[2], canvas);
  highlight(output, "Number", accents[3], canvas);
  highlight(output, "Boolean", accents[1], canvas);
  highlight(output, "Identifier", text, canvas);
  highlight(output, "Function", accents[0], canvas);
  highlight(output, "Statement", accent, canvas);
  highlight(output, "Conditional", accent, canvas);
  highlight(output, "Repeat", accent, canvas);
  highlight(output, "Operator", secondary, canvas);
  highlight(output, "PreProc", accents[3], canvas);
  highlight(output, "Type", accents[0], canvas);
  highlight(output, "Special", accents[4], canvas);
  highlight(output, "Error", danger, canvas, "bold");
  highlight(output, "Todo", on_accent, danger, "bold");
  return output.str();
}

bool write_file(const std::filesystem::path& path, std::string_view contents,
                std::string* error) {
  const auto temporary = path.string() + ".pending-" +
                         std::to_string(static_cast<long>(getpid()));
  std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
  if (!output) {
    if (error != nullptr) *error = "unable to create " + path.string();
    return false;
  }
  output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
  output.close();
  if (!output) {
    std::error_code ignored;
    std::filesystem::remove(temporary, ignored);
    if (error != nullptr) *error = "unable to write " + path.string();
    return false;
  }
  std::error_code filesystem_error;
  std::filesystem::rename(temporary, path, filesystem_error);
  if (filesystem_error) {
    std::filesystem::remove(temporary);
    if (error != nullptr)
      *error = "unable to publish " + path.string() + ": " +
               filesystem_error.message();
    return false;
  }
  return true;
}

}  // namespace

bool export_terminal_themes(const ThemeSelection& selection,
                            std::string* error) {
  const auto directory = data_directory() / "plainroot" / "appearance" / "themes";
  std::error_code filesystem_error;
  std::filesystem::create_directories(directory, filesystem_error);
  if (filesystem_error) {
    if (error != nullptr)
      *error = "unable to create generated terminal theme directory: " +
               filesystem_error.message();
    return false;
  }
  const auto stem = theme_filename_stem(selection);
  const auto bash_file = directory / (stem + ".bash");
  const auto vim_file = directory / (stem + ".vim");
  const auto starship_file = directory / (stem + ".starship.toml");
  const auto theme = make_ui_theme(selection);
  const auto starship = starship_config(selection, theme, stem, error);
  if (starship.empty()) return false;
  if (!write_file(starship_file, starship, error) ||
      !write_file(bash_file, bash_prompt(theme), error) ||
      !write_file(vim_file, vim_colorscheme(theme, selection, stem), error))
    return false;
  return true;
}

}  // namespace plainroot::appearance
