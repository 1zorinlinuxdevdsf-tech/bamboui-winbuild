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

#include <bamboo/components/button/ButtonSyntax.hpp>

#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <string_view>

namespace bamboo::button::syntax {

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

FontWeight weight_from(std::string_view name) {
    if (name == "medium") return FontWeight::Medium;
    if (name == "semibold") return FontWeight::SemiBold;
    if (name == "bold") return FontWeight::Bold;
    return FontWeight::Regular;
}

} // namespace

void apply(Element& el, const ButtonProps& props) {
    const Theme& theme = Theme::current();

    const float border_width = props.border ? props.border_width : 0.0f;
    const Color border =
        border_width > 0.0f ? parse_color(props.border_color, theme.border)
                            : colors::transparent;
    const Color background = parse_color(props.background, theme.surface_alt);
    const Color text = parse_color(props.text_color, theme.fg);
    const float radius = props.radius < 0.0f ? theme.radius_md : props.radius;

    TextAlign horizontal = TextAlign::Center;
    bool vertical_top = false;
    bool vertical_bottom = false;
    if (props.align == "left" || props.align == "start") {
        horizontal = TextAlign::Start;
    } else if (props.align == "right" || props.align == "end") {
        horizontal = TextAlign::End;
    } else if (props.align == "top") {
        vertical_top = true;
    } else if (props.align == "bottom") {
        vertical_bottom = true;
    }

    const float line_height = props.size * props.leading;
    const float height = props.compact && props.height > 0.0f
                             ? std::min(props.height, 28.0f)
                             : props.height;
    const float padding_x = props.compact ? std::min(props.padding_x, 10.0f)
                                          : props.padding_x;
    const auto side_padding = [&](float value) {
        const float base = value < 0.0f ? padding_x : value;
        return props.compact ? std::min(base, 10.0f) : base;
    };
    float padding_top = props.compact ? 4.0f : 10.0f;
    float padding_bottom = props.compact ? 4.0f : 10.0f;
    if (height > 0.0f) {
        const float inner = std::max(0.0f, height - border_width * 2.0f);
        const float slack = std::max(0.0f, inner - line_height);
        if (vertical_bottom) {
            padding_top = slack;
            padding_bottom = 0.0f;
        } else if (!vertical_top) {
            padding_top = slack * 0.5f;
            padding_bottom = slack * 0.5f;
        } else {
            padding_top = 0.0f;
            padding_bottom = slack;
        }
    }

    el.text_size(props.size)
        .font_weight(weight_from(props.weight))
        .text_color(text)
        .leading(props.leading)
        .line_clamp(1)
        .text_wrap(TextWrap::NoWrap)
        .text_align(horizontal)
        .px(padding_x)
        .pl(side_padding(props.padding_left))
        .pr(side_padding(props.padding_right))
        .pt(padding_top)
        .pb(padding_bottom)
        .bg(background)
        .border(border_width, border)
        .rounded(radius)
        .text_offset(props.text_x, props.text_y)
        .opacity(1.0f);

    // Explicit sizing path: fit_content asks for Length::Fit; width > 0 is a
    // fixed px box. width <= 0 without fit_content keeps the old "leave the
    // width auto" behaviour for compatibility (deprecated, see button.md).
    if (props.fit_content) {
        el.fit_width();
    } else if (props.width > 0.0f) {
        el.w(px(props.width));
    }
    if (height > 0.0f) el.h(px(height));

    // Before the hover copy, so the elevation survives the swap.
    shadow::apply(el, props.shadow);

    // Always register a hover style: it also marks the node as interactive for
    // cursor/hit-testing. When hover is disabled it is simply the base paint.
    Style hover = el.style();
    if (props.hover) {
        hover.bg = parse_color(props.hover_background, theme.surface);
        hover.border_color =
            border_width > 0.0f ? parse_color(props.hover_border_color, theme.primary)
                                : colors::transparent;
        hover.text_color = parse_color(props.hover_text_color, text);
    }
    el.hover_style(hover);
}

} // namespace bamboo::button::syntax
