#include "theme_model.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <openssl/evp.h>
#include <sstream>
#include <vector>

namespace plainroot::appearance {
namespace {

struct ColorBin {
  std::uint64_t count = 0;
  std::uint64_t red = 0;
  std::uint64_t green = 0;
  std::uint64_t blue = 0;
};

struct Lab {
  float l;
  float a;
  float b;
};

struct Candidate {
  PaletteColor color;
  Lab lab;
  float score = 0.0F;
};

float linear_channel(float value) {
  return value <= 0.04045F ? value / 12.92F
                           : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

float lab_curve(float value) {
  constexpr float delta = 6.0F / 29.0F;
  constexpr float delta_cubed = delta * delta * delta;
  return value > delta_cubed
             ? std::cbrt(value)
             : value / (3.0F * delta * delta) + 4.0F / 29.0F;
}

Lab to_lab(const std::array<float, 3>& rgb) {
  const float red = linear_channel(rgb[0]);
  const float green = linear_channel(rgb[1]);
  const float blue = linear_channel(rgb[2]);
  const float x = lab_curve((0.4124564F * red + 0.3575761F * green +
                             0.1804375F * blue) / 0.95047F);
  const float y = lab_curve(0.2126729F * red + 0.7151522F * green +
                            0.0721750F * blue);
  const float z = lab_curve((0.0193339F * red + 0.1191920F * green +
                             0.9503041F * blue) / 1.08883F);
  return {116.0F * y - 16.0F, 500.0F * (x - y), 200.0F * (y - z)};
}

float distance(const Lab& a, const Lab& b) {
  const float lightness = a.l - b.l;
  const float green_red = a.a - b.a;
  const float blue_yellow = a.b - b.b;
  return std::sqrt(lightness * lightness + green_red * green_red +
                   blue_yellow * blue_yellow);
}

float saturation(const std::array<float, 3>& rgb) {
  const float high = std::max({rgb[0], rgb[1], rgb[2]});
  const float low = std::min({rgb[0], rgb[1], rgb[2]});
  if (high <= 0.00001F) return 0.0F;
  return (high - low) / high;
}

bool digest_image(uint32_t width, uint32_t height, std::size_t row_stride,
                  std::span<const uint8_t> rgba, std::string* content_id) {
  std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
  unsigned int digest_size = 0;
  EVP_MD_CTX* context = EVP_MD_CTX_new();
  if (context == nullptr ||
      EVP_DigestInit_ex(context, EVP_sha256(), nullptr) != 1) {
    EVP_MD_CTX_free(context);
    return false;
  }
  for (uint32_t y = 0; y < height; ++y) {
    const auto row_offset = static_cast<std::size_t>(y) * row_stride;
    if (EVP_DigestUpdate(context, rgba.data() + row_offset,
                         static_cast<std::size_t>(width) * 4) != 1) {
      EVP_MD_CTX_free(context);
      return false;
    }
  }
  const bool success =
      EVP_DigestFinal_ex(context, digest.data(), &digest_size) == 1;
  EVP_MD_CTX_free(context);
  if (!success) return false;
  std::ostringstream id;
  id << std::hex << std::setfill('0');
  for (unsigned int index = 0; index < digest_size; ++index)
    id << std::setw(2) << static_cast<unsigned int>(digest[index]);
  *content_id = id.str();
  return true;
}

}  // namespace

WallpaperPalette extract_wallpaper_palette(uint32_t width, uint32_t height,
                                            std::size_t row_stride,
                                            std::span<const uint8_t> rgba,
                                            PaletteStrategy strategy) {
  WallpaperPalette result;
  result.strategy = strategy;
  if (width == 0 || height == 0 ||
      row_stride < static_cast<std::size_t>(width) * 4 ||
      static_cast<std::uint64_t>(height - 1) * row_stride +
              static_cast<std::size_t>(width) * 4 >
          rgba.size())
    return result;
  if (!digest_image(width, height, row_stride, rgba, &result.content_id))
    return {};

  std::array<ColorBin, 4096> bins{};
  const std::uint64_t pixel_count = static_cast<std::uint64_t>(width) * height;
  const auto step = static_cast<uint32_t>(std::max(
      1.0, std::ceil(std::sqrt(static_cast<double>(pixel_count) / 250000.0))));
  std::uint64_t total_weight = 0;
  for (uint32_t y = 0; y < height; y += step) {
    for (uint32_t x = 0; x < width; x += step) {
      const auto offset = static_cast<std::size_t>(y) * row_stride +
                          static_cast<std::size_t>(x) * 4;
      const std::uint64_t alpha = rgba[offset + 3];
      if (alpha == 0) continue;
      const uint32_t red = rgba[offset];
      const uint32_t green = rgba[offset + 1];
      const uint32_t blue = rgba[offset + 2];
      auto& bin = bins[((red >> 4) << 8) | ((green >> 4) << 4) | (blue >> 4)];
      bin.count += alpha;
      bin.red += red * alpha;
      bin.green += green * alpha;
      bin.blue += blue * alpha;
      total_weight += alpha;
    }
  }
  if (total_weight == 0) return result;

  std::vector<Candidate> candidates;
  candidates.reserve(bins.size());
  for (const auto& bin : bins) {
    if (bin.count == 0) continue;
    std::array<float, 3> rgb{
        static_cast<float>(bin.red) / static_cast<float>(bin.count) / 255.0F,
        static_cast<float>(bin.green) / static_cast<float>(bin.count) / 255.0F,
        static_cast<float>(bin.blue) / static_cast<float>(bin.count) / 255.0F};
    const float weight = static_cast<float>(bin.count) /
                         static_cast<float>(total_weight);
    Candidate candidate{{rgb, weight}, to_lab(rgb), 0.0F};
    candidates.push_back(candidate);
  }
  constexpr float minimum_distance = 13.0F;
  for (auto& candidate : candidates) {
    float neighborhood_weight = 0.0F;
    for (const auto& neighbor : candidates)
      if (distance(candidate.lab, neighbor.lab) < minimum_distance)
        neighborhood_weight += neighbor.color.weight;
    const float colorfulness = saturation(candidate.color.rgb);
    switch (strategy) {
      case PaletteStrategy::dominant:
        candidate.score = neighborhood_weight;
        break;
      case PaletteStrategy::vivid:
        candidate.score = neighborhood_weight *
                          (0.15F + 0.85F * colorfulness * colorfulness);
        break;
      case PaletteStrategy::balanced:
      default:
        candidate.score = neighborhood_weight *
                          (0.82F + 0.18F * colorfulness);
        break;
    }
  }
  while (!candidates.empty() && result.count < result.colors.size()) {
    const auto strongest = std::max_element(
        candidates.begin(), candidates.end(),
        [](const Candidate& left, const Candidate& right) {
          return left.score < right.score;
        });
    const Lab center = strongest->lab;
    PaletteColor cluster{};
    std::array<double, 3> weighted_rgb{};
    for (auto candidate = candidates.begin(); candidate != candidates.end();) {
      if (distance(center, candidate->lab) >= minimum_distance) {
        ++candidate;
        continue;
      }
      const double weight = candidate->color.weight;
      for (std::size_t channel = 0; channel < weighted_rgb.size(); ++channel)
        weighted_rgb[channel] += candidate->color.rgb[channel] * weight;
      cluster.weight += candidate->color.weight;
      candidate = candidates.erase(candidate);
    }
    if (cluster.weight <= 0.0F) continue;
    for (std::size_t channel = 0; channel < cluster.rgb.size(); ++channel)
      cluster.rgb[channel] = static_cast<float>(
          weighted_rgb[channel] / cluster.weight);
    result.colors[result.count++] = cluster;
  }
  return result;
}

}  // namespace plainroot::appearance
