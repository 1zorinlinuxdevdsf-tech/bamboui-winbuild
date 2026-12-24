// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cstdint>

namespace bamboo {

struct Color {
    uint8_t r = 0, g = 0, b = 0, a = 255;

    constexpr Color() = default;
    constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255)
        : r(r_), g(g_), b(b_), a(a_) {}

    [[nodiscard]] constexpr bool visible() const { return a > 0; }
};

constexpr Color rgb(uint32_t hex) {
    return Color{uint8_t((hex >> 16) & 0xFF), uint8_t((hex >> 8) & 0xFF),
                 uint8_t(hex & 0xFF), 255};
}

constexpr Color rgba(uint32_t hex, uint8_t alpha) {
    return Color{uint8_t((hex >> 16) & 0xFF), uint8_t((hex >> 8) & 0xFF),
                 uint8_t(hex & 0xFF), alpha};
}

inline Color with_alpha(Color c, float alpha) {
    c.a = uint8_t(alpha <= 0.0f ? 0.0f : (alpha >= 1.0f ? 255.0f : alpha * 255.0f));
    return c;
}

inline Color mix(Color x, Color y, float t) {
    auto lerp = [t](uint8_t a, uint8_t b) {
        return uint8_t(float(a) + (float(b) - float(a)) * t);
    };
    return Color{lerp(x.r, y.r), lerp(x.g, y.g), lerp(x.b, y.b), lerp(x.a, y.a)};
}

// OKLCH → sRGB. Modern palettes (Tailwind v4 style) read much better in OKLCH.
Color oklch(float l, float c, float h_deg, float alpha = 1.0f);

namespace colors {
constexpr Color transparent = rgba(0x000000, 0);
constexpr Color white = rgb(0xFFFFFF);
constexpr Color black = rgb(0x000000);
} // namespace colors

} // namespace bamboo
