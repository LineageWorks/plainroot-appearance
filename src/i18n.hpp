#pragma once

#include <plainroot/i18n/i18n.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace plainroot::appearance {

inline const char* tr(const char* message) noexcept {
  return plainroot_i18n_gettext_v1("plainroot-appearance", message);
}

inline const char* trf(const char* message) noexcept {
  return plainroot_i18n_gettext_v1("plainroot-appearance", message);
}

template <typename... Args>
std::string format(const char* pattern, Args... args) {
  const int length = std::snprintf(nullptr, 0, pattern, args...);
  if (length < 0) return pattern;
  std::vector<char> buffer(static_cast<std::size_t>(length) + 1);
  std::snprintf(buffer.data(), buffer.size(), pattern, args...);
  return {buffer.data(), static_cast<std::size_t>(length)};
}

}  // namespace plainroot::appearance
