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
#include <bamboo/ui/color.hpp>
#include <algorithm>

namespace bamboo {

// Linear background gradient, measured in the node's own box. `from` paints at
// the start of the axis and `to` at the end; the angle is in degrees, 0 being
// left to right and 90 top to bottom. Each stop carries its own alpha, so a
// fade-out is the same path as a ramp between two hues.
enum class GradientKind : uint8_t { Linear, Radial };

struct GradientStop {
    Color color = colors::transparent;
    // Position along the gradient axis in 0..1; has_position false lets the
    // renderer space stops evenly.
    float position = 0.0f;
    bool has_position = false;
};

inline constexpr int kMaxGradientStops = 4;
// Extended text gradients (e.g. React Bits ShinyText's 14 falloff stops) live
// in a heap payload referenced by Style so Node keeps its inline footprint.
inline constexpr int kMaxTextGradientStops = 16;

struct Gradient {
    Color from = colors::transparent;
    Color to = colors::transparent;
    float angle = 0.0f;
    bool enabled = false;
    // Extended CSS gradient data. stop_count == 0 keeps the legacy 2-stop
    // {from, to, angle} path; stops[0]/stops[last] mirror from/to for paint
    // paths that only know the endpoints.
    GradientKind kind = GradientKind::Linear;
    int stop_count = 0;
    GradientStop stops[kMaxGradientStops]{};
    float radial_cx = 50.0f;
    float radial_cy = 50.0f;
    float radial_rx = 50.0f;
    float radial_ry = 50.0f;
    bool radial_percent = true;
};

// One stop of a progressive border gradient. Positions are 0..1 along the
// gradient axis; the color carries its own alpha so hue, opacity and
// transparency can all ramp along the border.
struct TextGradientStops {
    int count = 0;
    GradientStop stops[kMaxTextGradientStops]{};
};

struct BorderGradientStop {
    float position = 0.0f;
    Color color = colors::transparent;
};

// Progressive RGBA border paint. Like Gradient, the axis is measured in the
// node's own box: angle 0 = left -> right, 90 = top -> bottom. Up to four stops
// are supported (first stop at 0, last at 1; interior positions are arbitrary).
// Disabled falls back to the flat border_color.
struct BorderGradient {
    bool enabled = false;
    float angle = 0.0f;
    int stop_count = 0;
    BorderGradientStop stops[4]{};

    // CPU sampler used by procedural border geometry and custom painters.
    // Interpolates premultiplied RGBA so translucent stops do not darken.
    [[nodiscard]] inline Color sample(float t) const {
        if (!enabled || stop_count <= 0) return colors::transparent;
        t = std::clamp(t, 0.0f, 1.0f);
        if (stop_count == 1 || t <= stops[0].position) return stops[0].color;
        for (int i = 0; i + 1 < stop_count && i < 3; ++i) {
            const BorderGradientStop& a = stops[i];
            const BorderGradientStop& b = stops[i + 1];
            if (t <= b.position || i == stop_count - 2) {
                const float span = b.position - a.position;
                const float k = span > 1e-5f
                                    ? std::clamp((t - a.position) / span, 0.0f, 1.0f)
                                    : 1.0f;
                const float aa = float(a.color.a) / 255.0f;
                const float ba = float(b.color.a) / 255.0f;
                const float oa = aa + (ba - aa) * k;
                if (oa <= 1e-4f) {
                    return Color{a.color.r, a.color.g, a.color.b, 0};
                }
                auto ch = [&](uint8_t ca, uint8_t cb) {
                    const float pa = float(ca) * aa;
                    const float pb = float(cb) * ba;
                    const float v = (pa + (pb - pa) * k) / oa;
                    return uint8_t(std::clamp(v, 0.0f, 255.0f) + 0.5f);
                };
                return Color{ch(a.color.r, b.color.r), ch(a.color.g, b.color.g),
                             ch(a.color.b, b.color.b),
                             uint8_t(std::clamp(oa * 255.0f, 0.0f, 255.0f) + 0.5f)};
            }
        }
        return stops[stop_count - 1].color;
    }
};

// Liquid-glass optics: the single-lens path of bilalgursen/liquid-glass (MIT).
// Like the reference, every glass is 120 design units tall whatever its size,
// so a button and a panel bend, shade and light in proportion. The backdrop
// already painted behind the node is magnified, bent inwards at the rim and
// split into colours there, covered by the tint, shaded inside the rim, lit
// along it, and the rim mirrors what surrounds the glass.
struct LiquidGlass {
    // x the reference's rim bend (44 design units). 0 disables the bend.
    float refraction = 1.0f;
    // Magnification of the middle (0 = none).
    float magnify = 0.0f;
    // Colour split at the rim.
    float dispersion = 0.12f;
    // How sharply the bend falls off from the rim inwards.
    float bend_curve = 1.6f;
    // Bevel width in logical px; 0 = the reference's (0.42 x the height,
    // kept within a square corner).
    float bevel = 0.0f;
    // Frost: gaussian blur in logical px, like CSS blur() (0 = sharp glass).
    float blur = 0.0f;
    // How much the tint covers what shows through (0 = invisible, 1 = solid).
    float tint = 0.6f;
    // Tint colour. Transparent = the reference's: white on a light page,
    // black on a dark one.
    Color tint_color = colors::transparent;
    // Saturation of what shows through (1 = unchanged).
    float saturation = 1.0f;
    // x the rim light (and what the rim mirrors), x the fresnel glow.
    float rim = 1.0f;
    float fresnel = 1.0f;
    // Light on the glass, all of it.
    float light = 1.0f;
    // Direction the rim light leans to, in degrees (270 = up, the reference's
    // light without a cursor).
    float light_angle = 270.0f;
    // The rim light leans towards the pointer while it is near (the
    // reference's cursorLight). Needs repaints on pointer motion, which the
    // host schedules only while such glass is on screen.
    bool cursor_light = true;
    // x what the rim mirrors of the surroundings (0 = nothing).
    float mirror = 1.0f;
    // x the drop shadow under the glass (0 = none, as a card whose shadow is
    // its own Style::shadow).
    float shadow = 1.0f;
    // Overall alpha of the glass lens and its shadow (1 = opaque lens).
    float opacity = 1.0f;
};

// Mix of two glasses, field by field: what a hover transition paints.
LiquidGlass mix(const LiquidGlass& a, const LiquidGlass& b, float t);

} // namespace bamboo
