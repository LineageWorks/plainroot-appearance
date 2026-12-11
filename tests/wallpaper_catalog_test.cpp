#include <plainroot/appearance/operations.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string_view>

namespace fs = std::filesystem;

namespace {

struct Fixture {
  fs::path root;

  ~Fixture() {
    std::error_code error;
    fs::remove_all(root, error);
  }

  void file(const fs::path& path, std::string_view bytes = {}) const {
    fs::create_directories((root / path).parent_path());
    std::ofstream output(root / path);
    output << bytes;
    if (!output)
      throw std::runtime_error("unable to create wallpaper catalog fixture");
  }
};

bool setup(const Fixture& fixture, std::string_view scenario,
           std::set<fs::path>& expected) {
  const auto home = fixture.root / "home";
  const auto config = fixture.root / "config";
  if (setenv("HOME", home.c_str(), 1) != 0 ||
      setenv("XDG_CONFIG_HOME", config.c_str(), 1) != 0 ||
      unsetenv("XDG_PICTURES_DIR") != 0 ||
      unsetenv("PLAINROOT_APPEARANCE_WALLPAPER_DIR") != 0)
    return false;

  fixture.file("home/Pictures/legacy.png");
  fixture.file("home/whole-home.png");

  if (scenario == "localized") {
    fixture.file("config/user-dirs.dirs", "XDG_PICTURES_DIR=\"$HOME/Bilder für Hintergründe\"\n");
    fixture.file("home/Bilder für Hintergründe/chosen.png");
    fixture.file("custom/extra.png");
    expected.insert(home / "Bilder für Hintergründe/chosen.png");
    expected.insert(fixture.root / "custom/extra.png");
    return setenv("PLAINROOT_APPEARANCE_WALLPAPER_DIR",
                  (fixture.root / "custom").c_str(), 1) == 0 &&
           setenv("XDG_PICTURES_DIR",
                  (home / "Bilder für Hintergründe").c_str(), 1) == 0;
  }
  if (scenario == "absolute") {
    fixture.file("config/user-dirs.dirs",
                 "XDG_PICTURES_DIR=\"" + (fixture.root / "other").string() + "\"\n");
    fixture.file("other/absolute.png");
    expected.insert(fixture.root / "other/absolute.png");
  } else if (scenario == "disabled") {
    fixture.file("config/user-dirs.dirs", "XDG_PICTURES_DIR=\"$HOME/\"\n");
  } else if (scenario == "exported-home") {
    fixture.file("config/user-dirs.dirs", "XDG_PICTURES_DIR=\"$HOME/\"\n");
    return setenv("XDG_PICTURES_DIR", (home / ".").c_str(), 1) == 0;
  } else if (scenario == "missing-target") {
    fixture.file("config/user-dirs.dirs", "XDG_PICTURES_DIR=\"$HOME/Removed\"\n");
  } else if (scenario == "fallback") {
    expected.insert(home / "Pictures/legacy.png");
  } else {
    return false;
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2)
    return 2;
  char temporary[] = "/tmp/plainroot-wallpaper-catalog.XXXXXX";
  const char* root = mkdtemp(temporary);
  if (root == nullptr)
    return 2;
  const Fixture fixture{root};
  std::set<fs::path> expected;
  if (!setup(fixture, argv[1], expected))
    return 2;

  plainroot_appearance_wallpaper_catalog_v1* raw = nullptr;
  std::array<char, 512> error{};
  if (plainroot_appearance_wallpaper_catalog_create_v1(
          PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1, &raw,
          error.data(), error.size()) != PLAINROOT_APPEARANCE_RESULT_OK) {
    std::cerr << error.data() << '\n';
    return 1;
  }
  const std::unique_ptr<plainroot_appearance_wallpaper_catalog_v1,
                        decltype(&plainroot_appearance_wallpaper_catalog_destroy_v1)>
      catalog(raw, plainroot_appearance_wallpaper_catalog_destroy_v1);
  const auto count = plainroot_appearance_wallpaper_catalog_count_v1(catalog.get());
  std::set<fs::path> actual;
  for (std::size_t index = 0; index < count; ++index) {
    plainroot_appearance_wallpaper_v1 entry{};
    entry.struct_size = sizeof(entry);
    if (plainroot_appearance_wallpaper_catalog_get_v1(catalog.get(), index, &entry) !=
            PLAINROOT_APPEARANCE_RESULT_OK ||
        entry.location != PLAINROOT_APPEARANCE_WALLPAPER_LOCATION_HOME_V1 ||
        entry.path == nullptr)
      return 1;
    actual.insert(entry.path);
  }
  if (actual == expected && count == expected.size())
    return 0;
  for (const auto& path : actual)
    std::cerr << "discovered " << path << '\n';
  for (const auto& path : expected)
    std::cerr << "expected " << path << '\n';
  return 1;
}
