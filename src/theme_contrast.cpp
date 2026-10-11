#include "theme_contrast.hpp"

#include <algorithm>
#include <cmath>

namespace plainroot::appearance {
namespace {

double linear_channel(float value) noexcept {
  const double channel = std::clamp(static_cast<double>(value), 0.0, 1.0);
  return channel <= 0.04045 ? channel / 12.92
                            : std::pow((channel + 0.055) / 1.055, 2.4);
}

double luminance(const float color[4]) noexcept {
  return 0.2126 * linear_channel(color[0]) +
         0.7152 * linear_channel(color[1]) +
         0.0722 * linear_channel(color[2]);
}

}  // namespace

double wcag_contrast_ratio(const float foreground[4],
                           const float background[4]) noexcept {
  if (foreground == nullptr || background == nullptr) return 1.0;
  const double alpha = std::clamp(static_cast<double>(foreground[3]), 0.0, 1.0);
  float composited[4]{
      static_cast<float>(foreground[0] * alpha + background[0] * (1.0 - alpha)),
      static_cast<float>(foreground[1] * alpha + background[1] * (1.0 - alpha)),
      static_cast<float>(foreground[2] * alpha + background[2] * (1.0 - alpha)),
      1.0F,
  };
  const double first = luminance(composited);
  const double second = luminance(background);
  const double lighter = std::max(first, second);
  const double darker = std::min(first, second);
  return (lighter + 0.05) / (darker + 0.05);
}

}  // namespace plainroot::appearance
