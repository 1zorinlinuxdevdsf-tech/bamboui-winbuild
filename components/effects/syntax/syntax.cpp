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

#include <bamboo/components/effects/EffectsSyntax.hpp>

#include <bamboo/core/log.hpp>
#include <bamboo/effects/PostEffectChain.hpp>
#include <bamboo/json/json.hpp>

#include <cctype>
#include <string_view>

namespace bamboo::effects::syntax {
namespace {

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = char(std::tolower(static_cast<unsigned char>(c)));
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    return -1;
}

Color parse_hex_color(std::string_view text, Color fallback) {
    if (text.size() != 7 && text.size() != 9) return fallback;
    if (text[0] != '#') return fallback;
    uint8_t v[4] = {fallback.r, fallback.g, fallback.b, fallback.a};
    for (int i = 0; i < int((text.size() - 1) / 2); ++i) {
        const int hi = hex_digit(text[1 + i * 2]);
        const int lo = hex_digit(text[2 + i * 2]);
        if (hi < 0 || lo < 0) return fallback;
        v[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return Color{v[0], v[1], v[2], v[3]};
}

} // namespace

EffectProps from_props(const Props& props) {
    EffectProps out;
    out.kind = props.string("kind", out.kind);
    out.blur = static_cast<float>(props.number("blur", out.blur));
    out.mask_top = static_cast<float>(props.number("mask_top", out.mask_top));
    out.mask_bottom = static_cast<float>(props.number("mask_bottom", out.mask_bottom));
    out.refraction = static_cast<float>(props.number("refraction", out.refraction));
    out.magnify = static_cast<float>(props.number("magnify", out.magnify));
    out.dispersion = static_cast<float>(props.number("dispersion", out.dispersion));
    out.bend_curve = static_cast<float>(props.number("bend_curve", out.bend_curve));
    out.bevel = static_cast<float>(props.number("bevel", out.bevel));
    out.tint = static_cast<float>(props.number("tint", out.tint));
    out.tint_color = props.string("tint_color", out.tint_color);
    out.saturation = static_cast<float>(props.number("saturation", out.saturation));
    out.rim = static_cast<float>(props.number("rim", out.rim));
    out.fresnel = static_cast<float>(props.number("fresnel", out.fresnel));
    out.light = static_cast<float>(props.number("light", out.light));
    out.light_angle = static_cast<float>(props.number("light_angle", out.light_angle));
    out.cursor_light = props.boolean("cursor_light", out.cursor_light);
    out.mirror = static_cast<float>(props.number("mirror", out.mirror));
    out.shadow = static_cast<float>(props.number("shadow", out.shadow));
    out.opacity = static_cast<float>(props.number("opacity", out.opacity));
    out.intensity = static_cast<float>(props.number("intensity", out.intensity));
    out.grain_scale = static_cast<float>(props.number("grain_scale", out.grain_scale));
    out.dither = static_cast<float>(props.number("dither", out.dither));
    out.speed = static_cast<float>(props.number("speed", out.speed));
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.glow = static_cast<float>(props.number("glow", out.glow));
    out.glow_strength = static_cast<float>(props.number("glow_strength", out.glow_strength));
    out.beam_speed = static_cast<float>(props.number("beam_speed", out.beam_speed));
    out.beam_angle = static_cast<float>(props.number("beam_angle", out.beam_angle));
    out.beam_softness = static_cast<float>(props.number("beam_softness", out.beam_softness));
    out.beam_amount = static_cast<float>(props.number("beam_amount", out.beam_amount));
    out.beam_from = props.string("beam_from", out.beam_from);
    out.beam_to = props.string("beam_to", out.beam_to);
    out.vibrancy_saturation =
        static_cast<float>(props.number("vibrancy_saturation", out.vibrancy_saturation));
    out.vibrancy_brightness =
        static_cast<float>(props.number("vibrancy_brightness", out.vibrancy_brightness));
    out.vibrancy_contrast =
        static_cast<float>(props.number("vibrancy_contrast", out.vibrancy_contrast));
    out.vibrancy_tint = props.string("vibrancy_tint", out.vibrancy_tint);
    out.vibrancy_tint_opacity = static_cast<float>(
        props.number("vibrancy_tint_opacity", out.vibrancy_tint_opacity));
    out.custom_effect = props.string("custom_effect", out.custom_effect);
    out.custom_params = props.string("custom_params", out.custom_params);
    return out;
}

void apply(Element& element, const EffectProps& props) {
    Effect effect;
    effect.mask_top = props.mask_top;
    effect.mask_bottom = props.mask_bottom;
    if (props.kind == "liquid_glass") {
        effect.kind = EffectKind::LiquidGlass;
        effect.blur = props.blur;
        effect.glass.refraction = props.refraction;
        effect.glass.magnify = props.magnify;
        effect.glass.dispersion = props.dispersion;
        effect.glass.bend_curve = props.bend_curve;
        effect.glass.bevel = props.bevel;
        effect.glass.blur = props.blur;
        effect.glass.tint = props.tint;
        effect.glass.tint_color = parse_hex_color(props.tint_color, colors::transparent);
        effect.glass.saturation = props.saturation;
        effect.glass.rim = props.rim;
        effect.glass.fresnel = props.fresnel;
        effect.glass.light = props.light;
        effect.glass.light_angle = props.light_angle;
        effect.glass.cursor_light = props.cursor_light;
        effect.glass.mirror = props.mirror;
        effect.glass.shadow = props.shadow;
        effect.glass.opacity = props.opacity;
    } else if (props.kind == "vibrancy" || props.kind == "material") {
        effect.kind = EffectKind::Vibrancy;
        effect.blur = props.blur;
        effect.vibrancy.saturation = props.vibrancy_saturation;
        effect.vibrancy.brightness = props.vibrancy_brightness;
        effect.vibrancy.contrast = props.vibrancy_contrast;
        effect.vibrancy.tint = parse_hex_color(props.vibrancy_tint, colors::transparent);
        effect.vibrancy.tint_opacity = props.vibrancy_tint_opacity;
    } else if (props.kind == "border_beam") {
        effect.kind = EffectKind::BorderBeam;
        effect.border_beam.width = props.border_width;
        effect.border_beam.glow = props.glow;
        effect.border_beam.glow_strength = props.glow_strength;
        effect.border_beam.speed = props.beam_speed;
        effect.border_beam.angle = props.beam_angle;
        effect.border_beam.softness = props.beam_softness;
        effect.border_beam.beam = props.beam_amount;
        effect.border_beam.from = parse_hex_color(props.beam_from, colors::transparent);
        effect.border_beam.to = parse_hex_color(props.beam_to, colors::transparent);
    } else if (props.kind == "grain") {
        effect.kind = EffectKind::Grain;
        effect.grain.intensity = props.intensity;
        effect.grain.scale = props.grain_scale;
        effect.grain.dither = props.dither;
        effect.grain.speed = props.speed;
    } else if (props.kind == "blur") {
        effect.kind = EffectKind::Blur;
        effect.blur = props.blur;
    } else if (props.kind == "custom" || props.kind == "custom_post" ||
               props.kind == "post_process") {
        std::vector<std::pair<std::string, double>> numbers;
        std::vector<std::pair<std::string, std::string>> colors;
        if (!props.custom_params.empty()) {
            bamboo::json::Parser parser(props.custom_params);
            std::string err;
            auto parsed = parser.parse(&err);
            if (parsed && parsed->kind == bamboo::json::Value::Kind::Object) {
                for (const auto& [key, value] : parsed->object) {
                    if (value.kind == bamboo::json::Value::Kind::Number)
                        numbers.emplace_back(key, value.number);
                    else if (value.kind == bamboo::json::Value::Kind::String)
                        colors.emplace_back(key, value.string);
                }
            } else {
                BAMBOO_ERROR("effects: invalid custom_params JSON: %s", err.c_str());
            }
        }
        effect = bamboo::effects::make_post_effect(props.custom_effect, numbers, colors);
        effect.mask_top = props.mask_top;
        effect.mask_bottom = props.mask_bottom;
        element.effect(effect);
        return;
    } else {
        effect.kind = EffectKind::None;
    }
    element.effect(effect);
}

} // namespace bamboo::effects::syntax
