#include "terminal_theme_exporter.hpp"
#include "wezterm_theme_exporter.hpp"

#include <toml++/toml.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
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

std::string read(const fs::path& path) {
  std::ifstream stream(path);
  if (!stream) throw std::runtime_error("could not read " + path.string());
  return {std::istreambuf_iterator<char>(stream), {}};
}

void check_aliases(const fs::path& root) {
  using namespace plainroot::appearance;
  const auto exports = root / "plainroot/appearance/themes";
  const auto vim_alias = root / ".vim/color.vim";
  const auto wezterm_alias = root / "wezterm/plainroot-appearance-colors.lua";
  const auto base = root / "starship.toml";
  fs::remove(base);

  ThemeSelection selection{};
  const auto stem = theme_filename_stem(selection);
  const auto vim = exports / (stem + ".vim");
  const auto wezterm = exports / (stem + ".wezterm.lua");
  const auto export_themes = [&] {
    std::string error;
    const auto starship = prepare_starship_config(selection, &error);
    if (starship.empty() || !export_terminal_themes(selection, starship, &error) ||
        !export_wezterm_theme(selection, wezterm, &error))
      throw std::runtime_error(error);
  };
  fs::remove(vim_alias);
  export_themes();
  const auto first_vim = read(vim_alias);
  const auto first_wezterm = read(wezterm_alias);
  check(first_wezterm == read(wezterm), "create the generated WezTerm alias");
  selection.variant = selection.variant == ColorVariant::light
      ? ColorVariant::dark : ColorVariant::light;
  export_themes();
  check(read(vim_alias) != first_vim && read(wezterm_alias) != first_wezterm,
        "refresh existing Plainroot-generated aliases");

  const auto light_or_dark_vim = read(vim);
  const auto light_or_dark_wezterm = read(wezterm);
  constexpr auto user_vim = "\" User colors\nhighlight Normal guifg=#abcdef\n";
  constexpr auto user_wezterm = "-- User colors\nreturn {foreground = '#abcdef'}\n";
  std::ofstream(vim_alias) << user_vim;
  std::ofstream(wezterm_alias) << user_wezterm;
  selection.variant = selection.variant == ColorVariant::light
      ? ColorVariant::dark : ColorVariant::light;
  export_themes();
  check(read(vim_alias) == user_vim && read(wezterm_alias) == user_wezterm,
        "preserve both user-owned files");
  check(read(vim) != light_or_dark_vim && read(wezterm) != light_or_dark_wezterm,
        "publish canonical colors with user-owned aliases");

  const auto linked = root / "user-colors";
  std::ofstream(linked) << first_vim;
  fs::remove(vim_alias);
  fs::create_symlink(linked, vim_alias);
  fs::remove(wezterm_alias);
  fs::create_symlink(root / "missing-configuration", wezterm_alias);
  export_themes();
  check(fs::is_symlink(vim_alias) && read(linked) == first_vim &&
            fs::is_symlink(wezterm_alias) && !fs::exists(wezterm_alias),
        "preserve both a generated-looking link target and a dangling link");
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
    check_aliases(directory.path);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
