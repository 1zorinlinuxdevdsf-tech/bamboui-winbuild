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

#include <bamboo/ui/style.hpp>

#include <algorithm>

namespace bamboo {

namespace {

float lerp(float a, float b, float t) { return a + (b - a) * t; }

} // namespace

LiquidGlass mix(const LiquidGlass& a, const LiquidGlass& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    LiquidGlass out = t < 0.5f ? a : b;
    out.refraction = lerp(a.refraction, b.refraction, t);
    out.magnify = lerp(a.magnify, b.magnify, t);
    out.dispersion = lerp(a.dispersion, b.dispersion, t);
    out.bend_curve = lerp(a.bend_curve, b.bend_curve, t);
    out.bevel = lerp(a.bevel, b.bevel, t);
    out.blur = lerp(a.blur, b.blur, t);
    out.tint = lerp(a.tint, b.tint, t);
    // An automatic tint colour (alpha 0) stays automatic unless both ends
    // name a colour: mixing towards "transparent" would read as black.
    if (a.tint_color.a > 0 && b.tint_color.a > 0) {
        out.tint_color = mix(a.tint_color, b.tint_color, t);
    }
    out.saturation = lerp(a.saturation, b.saturation, t);
    out.rim = lerp(a.rim, b.rim, t);
    out.fresnel = lerp(a.fresnel, b.fresnel, t);
    out.light = lerp(a.light, b.light, t);
    out.light_angle = lerp(a.light_angle, b.light_angle, t);
    out.mirror = lerp(a.mirror, b.mirror, t);
    out.shadow = lerp(a.shadow, b.shadow, t);
    out.opacity = lerp(a.opacity, b.opacity, t);
    return out;
}

BorderGradient mix(const BorderGradient& a, const BorderGradient& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    BorderGradient out = t < 0.5f ? a : b;
    out.angle = lerp(a.angle, b.angle, t);
    if (a.enabled && b.enabled && a.stop_count == b.stop_count && a.stop_count > 0) {
        const int count = std::min(a.stop_count, 4);
        out.stop_count = count;
        for (int i = 0; i < count; ++i) {
            out.stops[i].position =
                lerp(a.stops[i].position, b.stops[i].position, t);
            out.stops[i].color = mix(a.stops[i].color, b.stops[i].color, t);
        }
    }
    return out;
}

Grain mix(const Grain& a, const Grain& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    Grain out = a;
    out.intensity = lerp(a.intensity, b.intensity, t);
    out.scale = lerp(a.scale, b.scale, t);
    out.dither = lerp(a.dither, b.dither, t);
    out.speed = lerp(a.speed, b.speed, t);
    return out;
}

BorderBeam mix(const BorderBeam& a, const BorderBeam& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    BorderBeam out = a;
    out.width = lerp(a.width, b.width, t);
    out.glow = lerp(a.glow, b.glow, t);
    out.glow_strength = lerp(a.glow_strength, b.glow_strength, t);
    out.speed = lerp(a.speed, b.speed, t);
    out.angle = lerp(a.angle, b.angle, t);
    out.softness = lerp(a.softness, b.softness, t);
    out.beam = lerp(a.beam, b.beam, t);
    if (a.from.a > 0 && b.from.a > 0) out.from = mix(a.from, b.from, t);
    if (a.to.a > 0 && b.to.a > 0) out.to = mix(a.to, b.to, t);
    return out;
}

Vibrancy mix(const Vibrancy& a, const Vibrancy& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    Vibrancy out = a;
    out.saturation = lerp(a.saturation, b.saturation, t);
    out.brightness = lerp(a.brightness, b.brightness, t);
    out.contrast = lerp(a.contrast, b.contrast, t);
    out.tint_opacity = lerp(a.tint_opacity, b.tint_opacity, t);
    if (a.tint.a > 0 && b.tint.a > 0) out.tint = mix(a.tint, b.tint, t);
    return out;
}

Effect mix(const Effect& a, const Effect& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    if (a.kind == b.kind) {
        Effect out = a;
        out.blur = lerp(a.blur, b.blur, t);
        out.mask_top = lerp(a.mask_top, b.mask_top, t);
        out.mask_bottom = lerp(a.mask_bottom, b.mask_bottom, t);
        out.glass = mix(a.glass, b.glass, t);
        out.grain = mix(a.grain, b.grain, t);
        out.border_beam = mix(a.border_beam, b.border_beam, t);
        out.vibrancy = mix(a.vibrancy, b.vibrancy, t);
        if (a.kind == b.kind && a.kind == EffectKind::CustomPost) {
            out.post_effect_id = b.post_effect_id;
            for (int i = 0; i < 32; ++i) {
                out.post_params[i] = a.post_params[i] + (b.post_params[i] - a.post_params[i]) * t;
            }
        }
        return out;
    }
    // None <-> an effect: ramp the effect's strength from nothing.
    if (a.kind == EffectKind::None || b.kind == EffectKind::None) {
        const bool to_effect = a.kind == EffectKind::None;
        Effect out = to_effect ? b : a;
        const float k = to_effect ? t : 1.0f - t;
        out.blur *= k;
        out.glass.refraction *= k;
        out.glass.tint *= k;
        out.glass.light *= k;
        out.grain.intensity *= k;
        out.grain.dither *= k;
        out.border_beam.width *= k;
        out.border_beam.glow *= k;
        out.border_beam.glow_strength *= k;
        if ((out.kind == EffectKind::LiquidGlass || out.kind == EffectKind::Grain ||
             out.kind == EffectKind::BorderBeam || out.kind == EffectKind::Vibrancy ||
             out.kind == EffectKind::CustomPost) &&
            k <= 0.0f) {
            out.kind = EffectKind::None;
        }
        return out;
    }
    return t < 0.5f ? a : b;
}

} // namespace bamboo
