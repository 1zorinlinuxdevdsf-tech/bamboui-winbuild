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

#include <bamboo/components/contextmenu/ContextMenuSyntax.hpp>

#include <bamboo/components/contextmenu/ContextMenuLogic.hpp>
#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <string_view>

namespace bamboo::menu::syntax {

namespace {

std::string_view trim(std::string_view value) {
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

Color token(std::string_view value, const Theme& theme, Color fallback) {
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

} // namespace

Color color(std::string_view value, Color fallback) {
    value = trim(value);
    if (value.empty()) return fallback;
    if (value == "none" || value == "transparent") return colors::transparent;
    return token(value, Theme::current(), fallback);
}

void apply(Element& el, const ContextMenuProps& props) {
    const Theme& theme = Theme::current();

    el.flex_col()
        .w(px(props.width))
        .p(props.padding)
        .gap(props.gap)
        .shrink(0.0f)
        .bg(color(props.background, theme.surface))
        .border(props.border_width, color(props.border_color, theme.border))
        .rounded(props.radius)
        .rounded_tl(props.radius_tl)
        .rounded_tr(props.radius_tr)
        .rounded_br(props.radius_br)
        .rounded_bl(props.radius_bl);

    shadow::apply(el, props.shadow);
}

button::ButtonProps item_button(const ContextMenuProps& menu, const ResolvedItem& item,
                                float width) {
    button::ButtonProps out;
    out.value = item.label;
    out.size = menu.item_text_size;
    out.weight = menu.item_weight;
    out.width = width;
    out.height = menu.item_height;
    const logic::LabelInsets insets = logic::label_insets(menu, item);
    out.padding_x = menu.item_padding;
    out.padding_left = insets.left;
    out.padding_right = insets.right;
    if (!item.shortcut.empty()) {
        // The label gives up the trailing room the keyboard hint needs.
        const float shortcut_w =
            txt::api::measure(item.shortcut, menu.item_shortcut_size).width;
        out.padding_right =
            std::max(out.padding_right, menu.item_padding + shortcut_w + 8.0f);
    }
    out.radius = item.radius;
    out.border = item.border_width > 0.0f;
    out.border_width = item.border_width;
    out.border_color = item.border_color;
    out.background = item.background.empty() ? "transparent" : item.background;
    out.text_color = item.text_color;
    out.align = "left";
    out.hover = item.enabled;
    out.hover_background =
        item.hover_background.empty() ? "surface_alt" : item.hover_background;
    out.hover_border_color = item.border_color;
    return out;
}

} // namespace bamboo::menu::syntax
