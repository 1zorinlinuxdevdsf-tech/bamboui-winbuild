#pragma once

#include <bamboo/bamboo.hpp>

#include <cstdint>

namespace anim_gallery {

// Monochrome palette for the gallery: the single source of truth shared by
// the local Theme and every explicit color prop/string.
namespace palette {
constexpr uint32_t kBlack = 0x000000;
constexpr uint32_t kSurface = 0x0a0a0a;
constexpr uint32_t kSurfaceAlt = 0x111111;
constexpr uint32_t kSurfaceRaised = 0x161616;
constexpr uint32_t kSurfaceHigh = 0x1c1c1c;
constexpr uint32_t kBorder = 0x262626;
constexpr uint32_t kBorderStrong = 0x2e2e2e;
constexpr uint32_t kText = 0xf2f2f2;
constexpr uint32_t kTextMuted = 0xa8a8a8;
constexpr uint32_t kTextDim = 0x6e6e6e;
constexpr uint32_t kWhite = 0xffffff;
} // namespace palette

// Local theme for the gallery window (black + greys, zero accent hue).
bamboo::Theme theme();

bamboo::Element build(bamboo::Ui& ui);

} // namespace anim_gallery
