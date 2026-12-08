#include "gtk_theme_exporter.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>

namespace {

namespace fs = std::filesystem;

struct TestDirectory {
  fs::path path;

  TestDirectory() {
    auto pattern = (fs::temp_directory_path() / "plainroot-gtk-theme-XXXXXX").string();
    const auto* directory = mkdtemp(pattern.data());
    if (directory == nullptr) throw std::runtime_error("could not create test directory");
    path = directory;
  }

  ~TestDirectory() {
    std::error_code ignored;
    fs::remove_all(path, ignored);
  }
};

std::string read(const fs::path& path) {
  std::ifstream stream(path);
  if (!stream) throw std::runtime_error("missing generated file " + path.string());
  return {std::istreambuf_iterator<char>{stream}, {}};
}

std::string token(const std::string& css, std::string_view name) {
  const auto declaration = "@define-color " + std::string(name) + " ";
  const auto found = css.find(declaration);
  if (found == std::string::npos)
    throw std::runtime_error("missing GTK color " + std::string(name));
  const auto start = found + declaration.size();
  return css.substr(start, css.find(';', start) - start);
}

void check(bool value, std::string_view message) {
  if (!value) throw std::runtime_error(std::string(message));
}

}  // namespace

int main() {
  using namespace plainroot::appearance;
  try {
    TestDirectory directory;
    check(setenv("XDG_DATA_HOME", directory.path.c_str(), 1) == 0, "set fixture data directory");
    ThemeSelection selection{};
    selection.variant = ColorVariant::light;
    std::string light_name;
    std::string error;
    if (!export_gtk_theme(selection, &light_name, &error)) throw std::runtime_error(error);

    selection.variant = ColorVariant::dark;
    std::string dark_name;
    if (!export_gtk_theme(selection, &dark_name, &error)) throw std::runtime_error(error);
    check(light_name.ends_with("-light") && dark_name.ends_with("-dark"),
          "the selected mode retains a distinct GTK theme identity");

    const auto themes = directory.path / "themes";
    for (std::string_view toolkit : {"gtk-3.0", "gtk-4.0", "gtk-4.20"}) {
      const auto light_path = themes / light_name / toolkit;
      const auto dark_path = themes / dark_name / toolkit;
      const auto light_css = read(light_path / "gtk-light.css");
      const auto dark_css = read(dark_path / "gtk-dark.css");
      check(read(light_path / "gtk.css") == light_css && read(dark_path / "gtk.css") == dark_css,
            "GTK versions that load gtk.css receive the selected variant");
      check(read(light_path / "gtk-dark.css") == dark_css && read(dark_path / "gtk-light.css") == light_css,
            "mode-aware GTK clients receive both variants");
      check(token(light_css, "m3_surface") != token(dark_css, "m3_surface") &&
                token(light_css, "m3_primary") != token(dark_css, "m3_primary"),
            "the paired schemes supply distinct semantic colors");
      const auto expected = toolkit == "gtk-3.0" ? "theme/Adwaita/gtk.css" : "theme/Default/gtk-light.css";
      check(light_css.contains(expected), "each GTK major inherits its own widget baseline");

      constexpr std::string_view dark_query = "@media (prefers-color-scheme: dark)";
      constexpr std::string_view light_query = "@media (prefers-color-scheme: light)";
      if (toolkit == "gtk-4.20") {
        const auto dark_override = light_css.find(dark_query);
        const auto light_override = dark_css.find(light_query);
        check(dark_override != std::string::npos && light_override != std::string::npos,
              "the GTK 4 palette follows live preferences in either variant file");
        check(token(light_css.substr(dark_override), "m3_primary") == token(dark_css, "m3_primary") &&
                  token(dark_css.substr(light_override), "m3_primary") == token(light_css, "m3_primary"),
              "each GTK 4 file carries the alternate semantic palette");
      } else {
        check(!light_css.contains(dark_query) && !dark_css.contains(light_query),
              "GTK 3 and older GTK 4 keep static stylesheets");
      }
    }
    check(read(themes / light_name / "index.theme").contains("GtkTheme=" + light_name + "\n"),
          "GTK theme metadata names the selected package");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
