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
#include <bamboo/components/colorpicker/ColorPickerTypes.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace bamboo::colorpicker::logic {

// ── RGB / HSV conversion ────────────────────────────────────────────────────

struct Rgb { double r = 0.0; double g = 0.0; double b = 0.0; };
struct Hsv { double h = 0.0; double s = 1.0; double v = 1.0; };

inline bool hex_to_rgb(std::string_view hex, Rgb& out) {
    if (hex.size() != 7 || hex[0] != '#') return false;
    unsigned int r, g, b;
    if (sscanf(hex.data(), "#%02x%02x%02x", &r, &g, &b) != 3) return false;
    out.r = r / 255.0; out.g = g / 255.0; out.b = b / 255.0;
    return true;
}

inline std::string rgb_to_hex(const Rgb& c) {
    char buf[8];
    snprintf(buf, sizeof(buf), "#%02x%02x%02x",
        (int)(std::clamp(c.r, 0.0, 1.0) * 255),
        (int)(std::clamp(c.g, 0.0, 1.0) * 255),
        (int)(std::clamp(c.b, 0.0, 1.0) * 255));
    return std::string(buf);
}

inline bool hex_to_hsv(std::string_view hex, Hsv& out) {
    Rgb rgb;
    if (!hex_to_rgb(hex, rgb)) return false;
    double max = std::max({rgb.r, rgb.g, rgb.b});
    double min = std::min({rgb.r, rgb.g, rgb.b});
    double delta = max - min;
    if (delta == 0) out.h = 0;
    else if (max == rgb.r) out.h = fmod((60 * ((rgb.g - rgb.b) / delta) + 360), 360);
    else if (max == rgb.g) out.h = fmod((60 * ((rgb.b - rgb.r) / delta) + 120), 360);
    else out.h = fmod((60 * ((rgb.r - rgb.g) / delta) + 240), 360);
    out.s = (max == 0) ? 0 : delta / max;
    out.v = max;
    return true;
}

inline std::string hsv_to_hex(const Hsv& h) {
    double hh = h.h / 60.0;
    double c = h.v * h.s;
    double x = c * (1 - std::fabs(fmod(hh, 2) - 1));
    double m = h.v - c;
    double r1 = 0, g1 = 0, b1 = 0;
    if (hh >= 0 && hh < 1) { r1 = c; g1 = x; b1 = 0; }
    else if (hh >= 1 && hh < 2) { r1 = x; g1 = c; b1 = 0; }
    else if (hh >= 2 && hh < 3) { r1 = 0; g1 = c; b1 = x; }
    else if (hh >= 3 && hh < 4) { r1 = 0; g1 = x; b1 = c; }
    else if (hh >= 4 && hh < 5) { r1 = x; g1 = 0; b1 = c; }
    else { r1 = c; g1 = 0; b1 = x; }
    Rgb out{r1 + m, g1 + m, b1 + m};
    return rgb_to_hex(out);
}

// ── Validation ──────────────────────────────────────────────────────────────

inline bool is_valid_hex(std::string_view hex) {
    if (hex.size() != 7 || hex[0] != '#') return false;
    for (size_t i = 1; i < 7; ++i) {
        char c = hex[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
}

// ── Default preset palette ──────────────────────────────────────────────────

inline std::vector<std::string> default_presets() {
    return {
        "#ef4444", "#f97316", "#f59e0b", "#eab308", "#84cc16",
        "#22c55e", "#10b981", "#14b8a6", "#06b6d4", "#0ea5e9",
        "#3b82f6", "#6366f1", "#8b5cf6", "#a855f7", "#d946ef",
        "#ec4899", "#f43f5e", "#ffffff", "#a3a3a3", "#000000"
    };
}

} // namespace bamboo::colorpicker::logic