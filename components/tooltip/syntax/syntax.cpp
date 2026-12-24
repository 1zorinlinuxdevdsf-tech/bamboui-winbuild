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

#include <bamboo/components/tooltip/TooltipSyntax.hpp>

#include <bamboo/ui/theme.hpp>

#include <string_view>

namespace bamboo::tooltip::syntax {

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

float corner(float value, float fallback) {
    return value >= 0.0f ? value : fallback;
}

} // namespace

FontWeight weight_from(std::string_view name) {
    if (name == "medium") return FontWeight::Medium;
    if (name == "semibold") return FontWeight::SemiBold;
    if (name == "bold") return FontWeight::Bold;
    return FontWeight::Regular;
}

void apply(Element& el, const TooltipProps& props) {
    const Theme& theme = Theme::current();

    const float border_width = props.border ? props.border_width : 0.0f;
    const Color border =
        border_width > 0.0f ? parse_color(props.border_color, theme.border)
                            : colors::transparent;
    const Color background = parse_color(props.background, theme.surface_alt);
    const Color text = parse_color(props.text_color, theme.fg);
    const float radius = props.radius < 0.0f ? theme.radius_sm : props.radius;

    el.flex_col()
        .justify_center()
        .px(props.padding_x)
        .py(props.padding_y)
        .bg(background)
        .border(border_width, border)
        .rounded_tl(corner(props.radius_tl, radius))
        .rounded_tr(corner(props.radius_tr, radius))
        .rounded_br(corner(props.radius_br, radius))
        .rounded_bl(corner(props.radius_bl, radius))
        .text_size(props.size)
        .font_weight(weight_from(props.weight))
        .text_color(text)
        .leading(1.35f);

    shadow::apply(el, props.shadow);

    if (props.width > 0.0f) el.w(px(props.width));
    if (props.height > 0.0f) el.h(px(props.height));
}

} // namespace bamboo::tooltip::syntax
