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

#include <bamboo/components/input/InputSyntax.hpp>

#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cstdlib>
#include <string_view>

namespace bamboo::field::syntax {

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

void apply(Element& root, Element& editor, const InputProps& props) {
    const Theme& theme = Theme::current();
    const float border_width =
        props.border_width >= 0.0f ? props.border_width : props.border;

    // A zero-width border removes the stroke; the color is irrelevant then.
    const Color border = border_width > 0.0f
                             ? parse_color(props.border_color,
                                            props.focused ? theme.primary : theme.border)
                             : colors::transparent;
    const Color background = parse_color(props.background, theme.surface_alt);
    const Color text = props.disabled
                           ? theme.fg_muted
                           : parse_color(props.value.empty() ? props.placeholder_color
                                                             : props.text_color,
                                         props.value.empty() ? theme.fg_muted : theme.fg);
    const float radius = props.radius < 0.0f ? theme.radius_input : props.radius;
    const float line_height = props.size * 1.2f;
    const float inner_height =
        props.height > 0.0f ? std::max(0.0f, props.height - border_width * 2.0f) : 0.0f;
    // Leave a hair of slack so a fitting single line never reports a tiny
    // vertical overflow (and never pops in a vertical scrollbar by accident).
    const float padding_y =
        inner_height > 0.0f
            ? std::max(0.0f, (inner_height - line_height) * 0.5f - 0.01f)
            : 0.0f;

    root.flex_col()
        .bg(background)
        .border(border_width, border)
        .rounded(radius)
        .opacity(props.disabled ? 0.55f : 1.0f);
    if (props.width > 0.0f) root.w(px(props.width));
    if (props.height > 0.0f) root.h(px(props.height));
    shadow::apply(root, props.shadow);

    // The editable text keeps the natural width of the string so the scroll
    // viewport can pan it horizontally; line_clamp stays off to avoid the
    // ellipsis truncation that made long values unreadable/unscrollable.
    editor.text_size(props.size)
        .font_weight(weight_from(props.weight))
        .text_color(text)
        .leading(1.2f)
        .text_wrap(TextWrap::NoWrap)
        .line_clamp(0)
        .px(props.padding_x)
        .pt(padding_y)
        .pb(padding_y)
        .min_w(pct(100.0f))
        .shortcut_enabled(Shortcut::SelectAll, props.enable_select_all)
        .shortcut_enabled(Shortcut::Copy, props.enable_copy)
        .shortcut_enabled(Shortcut::Cut, props.enable_cut)
        .shortcut_enabled(Shortcut::Paste, props.enable_paste);
}

} // namespace bamboo::field::syntax
