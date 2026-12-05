#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace plainroot::appearance {

struct ThemeTargetFile {
  std::filesystem::path relative_path;
  std::string contents;
};

using ThemeRoleNames = std::span<const std::pair<std::string_view, unsigned>>;

// Render all attachments before publishing any artifact. The bundle is the
// same semantic source used by the desktop and holds native target snapshots.
bool generate_theme_targets(const std::filesystem::path& data_home,
                            ThemeRoleNames roles, std::string& bundle,
                            std::vector<ThemeTargetFile>& files,
                            std::string* error);

bool write_theme_targets(const std::filesystem::path& data_home,
                         const std::vector<ThemeTargetFile>& files,
                         std::string* error);

}  // namespace plainroot::appearance
