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

#include <bamboo/ui/color.hpp>
#include <cmath>

namespace bamboo {

namespace {

float srgb_encode(float linear) {
    if (linear <= 0.0031308f) return 12.92f * linear;
    return 1.055f * std::pow(linear, 1.0f / 2.4f) - 0.055f;
}

float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

uint8_t to_byte(float v) { return uint8_t(clamp01(v) * 255.0f + 0.5f); }

} // namespace

Color oklch(float l, float c, float h_deg, float alpha) {
    const float h = h_deg * 3.14159265358979323846f / 180.0f;
    const float a = c * std::cos(h);
    const float b = c * std::sin(h);

    // OKLab → LMS
    const float lp = l + 0.3963377774f * a + 0.2158037573f * b;
    const float mp = l - 0.1055613458f * a - 0.0638541728f * b;
    const float sp = l - 0.0894841775f * a - 1.2914855480f * b;

    const float l3 = lp * lp * lp;
    const float m3 = mp * mp * mp;
    const float s3 = sp * sp * sp;

    // LMS → linear sRGB
    const float r = +4.0767416621f * l3 - 3.3077115913f * m3 + 0.2309699292f * s3;
    const float g = -1.2684380046f * l3 + 2.6097574011f * m3 - 0.3413193965f * s3;
    const float bl = -0.0041960863f * l3 - 0.7034186147f * m3 + 1.7076147010f * s3;

    return Color{to_byte(srgb_encode(r)), to_byte(srgb_encode(g)),
                 to_byte(srgb_encode(bl)), to_byte(clamp01(alpha))};
}

} // namespace bamboo
