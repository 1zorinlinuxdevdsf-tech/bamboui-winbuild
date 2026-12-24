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
#include <bamboo/component/props.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/element.hpp>
#include <bamboo/ui/shadow.hpp>
#include <bamboo/ui/theme.hpp>

#include <string>
#include <string_view>

namespace bamboo::shadow {

// The normalized shadow keys every component manifest exposes. -1 on a size and
// an empty color mean "whatever the preset and the theme say", the same
// sentinel convention radius and border_width already use.
struct ShadowProps {
    bool enabled = false;
    std::string preset{"none"}; // none, sm, md, lg
    float dx = -1.0f;
    float dy = -1.0f;
    float blur = -1.0f;
    float spread = 0.0f;
    // Direction/density keys. Defaults match the neutral layer.
    float spread_x = 0.0f;
    float spread_y = 0.0f;
    float intensity = 1.0f;
    float opacity = 1.0f;
    std::string color{};
};

namespace detail {

inline std::string_view trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' ||
                              value.front() == '\n' || value.front() == '\r')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                              value.back() == '\n' || value.back() == '\r')) {
        value.remove_suffix(1);
    }
    return value;
}

inline int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

inline bool parse_hex(std::string_view text, Color& out) {
    if (text.size() < 2 || text.front() != '#') return false;
    text.remove_prefix(1);
    if (text.size() != 3 && text.size() != 6 && text.size() != 8) return false;
    for (char c : text) {
        if (hex_digit(c) < 0) return false;
    }

    if (text.size() == 3) {
        out = Color{uint8_t(hex_digit(text[0]) * 17), uint8_t(hex_digit(text[1]) * 17),
                    uint8_t(hex_digit(text[2]) * 17), 255};
        return true;
    }
    const auto byte = [&](size_t i) {
        return uint8_t(hex_digit(text[i]) * 16 + hex_digit(text[i + 1]));
    };
    out = Color{byte(0), byte(2), byte(4), text.size() == 8 ? byte(6) : uint8_t(255)};
    return true;
}

// Same grammar as every other component color: #hex, a theme token or "none".
inline Color themed(std::string_view value, Color fallback) {
    value = trim(value);
    if (value.empty()) return fallback;
    if (value == "none" || value == "transparent") return colors::transparent;

    const Theme& theme = Theme::current();
    if (value == "bg") return theme.bg;
    if (value == "surface") return theme.surface;
    if (value == "surface_alt") return theme.surface_alt;
    if (value == "fg") return theme.fg;
    if (value == "fg_muted") return theme.fg_muted;
    if (value == "border") return theme.border;
    if (value == "primary") return theme.primary;
    if (value == "primary_fg") return theme.primary_fg;
    if (value == "danger") return theme.danger;
    if (value == "success") return theme.success;

    Color parsed;
    if (parse_hex(value, parsed)) return parsed;
    return fallback;
}

} // namespace detail

inline ShadowProps from_props(const Props& props) {
    ShadowProps out;
    out.enabled = props.boolean("shadow", out.enabled);
    out.preset = props.string("shadow_preset", out.preset);
    out.dx = static_cast<float>(props.number("shadow_dx", out.dx));
    out.dy = static_cast<float>(props.number("shadow_dy", out.dy));
    out.blur = static_cast<float>(props.number("shadow_blur", out.blur));
    out.spread = static_cast<float>(props.number("shadow_spread", out.spread));
    out.spread_x = static_cast<float>(props.number("shadow_spread_x", out.spread_x));
    out.spread_y = static_cast<float>(props.number("shadow_spread_y", out.spread_y));
    out.intensity = static_cast<float>(props.number("shadow_intensity", out.intensity));
    out.opacity = static_cast<float>(props.number("shadow_opacity", out.opacity));
    out.color = props.string("shadow_color", out.color);
    return out;
}

inline void write_props(Props& out, const ShadowProps& props) {
    out.set("shadow", props.enabled);
    out.set("shadow_preset", props.preset);
    out.set("shadow_dx", double(props.dx));
    out.set("shadow_dy", double(props.dy));
    out.set("shadow_blur", double(props.blur));
    out.set("shadow_spread", double(props.spread));
    out.set("shadow_spread_x", double(props.spread_x));
    out.set("shadow_spread_y", double(props.spread_y));
    out.set("shadow_intensity", double(props.intensity));
    out.set("shadow_opacity", double(props.opacity));
    out.set("shadow_color", props.color);
}

// Preset sizes, overridden key by key. `shadow: true` without a preset is md,
// so a boolean alone already produces something visible.
inline bool resolve(const ShadowProps& props, ShadowLayer& out) {
    const Theme& theme = Theme::current();
    float blur = 0.0f;
    float dy = 0.0f;
    bool paint = props.enabled;

    if (props.preset == "sm") {
        blur = theme.shadow_blur_sm;
        dy = theme.shadow_dy_sm;
        paint = true;
    } else if (props.preset == "md") {
        blur = theme.shadow_blur_md;
        dy = theme.shadow_dy_md;
        paint = true;
    } else if (props.preset == "lg") {
        blur = theme.shadow_blur_lg;
        dy = theme.shadow_dy_lg;
        paint = true;
    } else if (props.enabled) {
        blur = theme.shadow_blur_md;
        dy = theme.shadow_dy_md;
    }

    if (!paint) return false;

    // -1 is the manifest sentinel for "not set". Every other value is literal,
    // including negative offsets: a negative dy lifts the halo above the box.
    out.dx = props.dx == -1.0f ? 0.0f : props.dx;
    out.dy = props.dy == -1.0f ? dy : props.dy;
    out.blur = props.blur == -1.0f ? blur : (props.blur < 0.0f ? 0.0f : props.blur);
    out.spread = props.spread;
    out.spread_x = props.spread_x;
    out.spread_y = props.spread_y;
    out.intensity = props.intensity < 0.0f ? 0.0f : props.intensity;
    out.opacity = props.opacity < 0.0f ? 0.0f : (props.opacity > 1.0f ? 1.0f : props.opacity);
    out.color = detail::themed(props.color, colors::transparent);
    return true;
}

// The single entry point: a component that wants a shadow calls this and never
// builds layers by hand.
inline void apply(Element& el, const ShadowProps& props) {
    ShadowLayer layer;
    if (resolve(props, layer)) el.shadow(layer);
}

} // namespace bamboo::shadow
