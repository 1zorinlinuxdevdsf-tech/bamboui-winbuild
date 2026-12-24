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

#include <bamboo/components/overlay/OverlaySyntax.hpp>

#include <bamboo/ui/theme.hpp>

#include <string_view>

namespace bamboo::overlay::syntax {

namespace {

std::string_view trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
        value.remove_suffix(1);
    }
    return value;
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool parse_hex(std::string_view text, Color& out) {
    if (text.size() < 2 || text.front() != '#') return false;
    text.remove_prefix(1);
    if (text.size() != 3 && text.size() != 4 && text.size() != 6 && text.size() != 8) {
        return false;
    }
    for (char c : text) {
        if (hex_digit(c) < 0) return false;
    }

    if (text.size() == 3 || text.size() == 4) {
        out = Color{uint8_t(hex_digit(text[0]) * 17), uint8_t(hex_digit(text[1]) * 17),
                    uint8_t(hex_digit(text[2]) * 17),
                    text.size() == 4 ? uint8_t(hex_digit(text[3]) * 17) : uint8_t(255)};
        return true;
    }

    const auto byte = [&](size_t i) {
        return uint8_t(hex_digit(text[i]) * 16 + hex_digit(text[i + 1]));
    };
    out = Color{byte(0), byte(2), byte(4), text.size() == 8 ? byte(6) : uint8_t(255)};
    return true;
}

Align align_from(std::string_view name) {
    if (name == "start") return Align::Start;
    if (name == "end") return Align::End;
    if (name == "stretch") return Align::Stretch;
    if (name == "auto") return Align::Auto;
    return Align::Center;
}

Justify justify_from(std::string_view name) {
    if (name == "start") return Justify::Start;
    if (name == "end") return Justify::End;
    if (name == "space_between") return Justify::SpaceBetween;
    if (name == "space_around") return Justify::SpaceAround;
    return Justify::Center;
}

float corner(float value, float fallback) {
    return value >= 0.0f ? value : fallback;
}

} // namespace

Color parse_color(std::string_view text, Color fallback) {
    text = trim(text);
    if (text.empty()) return fallback;
    if (text == "none" || text == "transparent") return colors::transparent;

    const Theme& theme = Theme::current();
    if (text == "bg") return theme.bg;
    if (text == "surface") return theme.surface;
    if (text == "surface_alt") return theme.surface_alt;
    if (text == "fg") return theme.fg;
    if (text == "fg_muted") return theme.fg_muted;
    if (text == "border") return theme.border;
    if (text == "primary") return theme.primary;
    if (text == "primary_fg") return theme.primary_fg;
    if (text == "danger") return theme.danger;
    if (text == "success") return theme.success;

    Color parsed;
    if (parse_hex(text, parsed)) return parsed;
    return fallback;
}

void apply(Element& el, const OverlayProps& props) {
    const Theme& theme = Theme::current();

    // The scrim alpha is baked into the colour: Style::opacity cascades, and the
    // panel hanging inside this node has to stay opaque.
    const Color base = parse_color(props.background, colors::black);
    const float alpha = (float(base.a) / 255.0f) * props.opacity;
    const Color scrim = with_alpha(base, alpha);

    el.absolute()
        .index(props.index)
        .flex_col()
        .gap(props.gap)
        .p(props.padding)
        .items(align_from(props.align))
        .justify(justify_from(props.justify))
        .text_color(theme.fg);

    if (props.direction == "row") el.flex();

    // Edge-to-edge by default: with no explicit size the box spans `left/right`
    // and `top/bottom`, so the scrim follows the parent instead of guessing a
    // pixel size. The layout only stretches when both edges are given.
    if (props.width > 0.0f) {
        el.w(px(props.width));
        el.left(props.inset + props.offset_x);
    } else {
        el.left(props.inset + props.offset_x);
        el.right(props.inset - props.offset_x);
    }
    if (props.height > 0.0f) {
        el.h(px(props.height));
        el.top(props.inset + props.offset_y);
    } else {
        el.top(props.inset + props.offset_y);
        el.bottom(props.inset - props.offset_y);
    }

    if (props.gradient_to.empty()) {
        el.bg(scrim);
    } else {
        const Color second = parse_color(props.gradient_to, scrim);
        el.bg_gradient(scrim, with_alpha(second, alpha), props.gradient_angle);
    }

    const float radius = props.radius < 0.0f ? theme.radius_md : props.radius;
    el.rounded_tl(corner(props.radius_tl, radius))
        .rounded_tr(corner(props.radius_tr, radius))
        .rounded_br(corner(props.radius_br, radius))
        .rounded_bl(corner(props.radius_bl, radius));

    if (props.border && props.border_width > 0.0f) {
        el.border(props.border_width, parse_color(props.border_color, theme.border));
    }
    if (props.clip) el.clip();

    shadow::apply(el, props.shadow);
}

} // namespace bamboo::overlay::syntax
