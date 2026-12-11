#include "terminal_theme_exporter.hpp"

#include <toml++/toml.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

namespace fs = std::filesystem;

struct TestDirectory {
  fs::path path;

  TestDirectory() {
    auto pattern =
        (fs::temp_directory_path() / "plainroot-terminal-theme-XXXXXX").string();
    const auto* directory = mkdtemp(pattern.data());
    if (directory == nullptr)
      throw std::runtime_error("could not create test directory");
    path = directory;
  }

  ~TestDirectory() {
    std::error_code ignored;
    fs::remove_all(path, ignored);
  }
};

void check(bool value, std::string_view message) {
  if (!value) throw std::runtime_error(std::string(message));
}

}  // namespace

int main() {
  using namespace plainroot::appearance;
  try {
    const TestDirectory directory;
    check(setenv("HOME", directory.path.c_str(), 1) == 0, "set fixture home");
    check(setenv("XDG_CONFIG_HOME", directory.path.c_str(), 1) == 0,
          "set fixture config directory");
    check(setenv("XDG_DATA_HOME", directory.path.c_str(), 1) == 0,
          "set fixture data directory");
    check(unsetenv("PLAINROOT_STARSHIP_BASE_CONFIG") == 0, "clear base override");
    const auto base = directory.path / "starship.toml";
    constexpr std::string_view name = "plainroot_generated_palette_nord_default";
    const auto generated = directory.path / "plainroot/appearance/themes" /
                           (std::string(name) + ".starship.toml");
    std::string error;
    const ThemeSelection selection{};
    const auto export_themes = [&] {
      const auto starship = prepare_starship_config(selection, &error);
      return !starship.empty() && export_terminal_themes(selection, starship, &error);
    };
    if (!export_themes())
      throw std::runtime_error(error);
    check(toml::parse_file(generated.string())["palette"].value_or(std::string_view{}) == name,
          "select a generated palette without a base configuration");

    std::ofstream(base) << R"TOML(
"palette" = "base"
format = '''
[prompt text]
$character
'''
add_newline = false
[palettes.base]
blue = '#123456'
[palettes.plainroot_generated_palette_nord_default]
blue = '#000000'
custom = '#abcdef'
[character]
success_symbol = '[>](blue)'
)TOML";
    const auto original = toml::parse_file(base.string());
    error.clear();
    if (!export_themes())
      throw std::runtime_error(error);
    const auto result = toml::parse_file(generated.string());
    check(result["palette"].value_or(std::string_view{}) == name, "replace the quoted root palette");
    check(result["format"].value_or(std::string_view{}) == original["format"].value_or(std::string_view{}),
          "preserve multiline format text");
    check(!result["add_newline"].value_or(true), "preserve unrelated root options");
    check(result["character"]["success_symbol"].value_or(std::string_view{}) == "[>](blue)",
          "preserve module configuration");
    check(result["palettes"]["base"]["blue"].value_or(std::string_view{}) == "#123456",
          "preserve independent color palettes");
    check(result["palettes"][name]["custom"].value_or(std::string_view{}) == "#abcdef" &&
              result["palettes"][name]["blue"].value_or(std::string_view{"#000000"}) != "#000000",
          "refresh generated colors and retain custom colors");
    check(toml::parse_file(base.string()) == original, "preserve the source config");

    std::ofstream(base) << "format = [\n";
    check(!export_themes() &&
              error.contains("unable to parse Starship configuration"),
          "report an invalid base");
    check(toml::parse_file(generated.string()) == result,
          "keep the prior Starship export on parse failure");

    std::ofstream(base) << "palettes = []\n";
    check(!export_themes() &&
              error.contains("palettes must be a table"),
          "report an incompatible palettes node");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
