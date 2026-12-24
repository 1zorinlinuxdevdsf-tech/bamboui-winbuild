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

#include <bamboo/components/switch/SwitchSyntax.hpp>

#include <bamboo/ui/theme.hpp>

#include <string_view>

namespace bamboo::toggle::syntax {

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

void apply(Element& el, const SwitchProps& props) {
    const Theme& theme = Theme::current();
    el.w(px(props.width))
        .h(px(props.height))
        .shrink(0.0f)
        .bg(color(props.checked ? props.track_on_color : props.track_color,
                  props.checked ? theme.primary : theme.surface_alt))
        .border(props.border_width, color(props.border_color, theme.border))
        .rounded(props.radius)
        .opacity(props.disabled ? 0.55f : 1.0f);
}

Color thumb_color(const SwitchProps& props) {
    const Theme& theme = Theme::current();
    return color(props.checked ? props.thumb_on_color : props.thumb_color,
                 props.checked ? theme.primary_fg : theme.fg);
}

Color content_color(const SwitchProps& props) {
    const Theme& theme = Theme::current();
    // Falling back to the track color keeps the glyph readable whichever thumb
    // color the caller picked: it looks like a cutout.
    const Color track = color(props.checked ? props.track_on_color : props.track_color,
                              props.checked ? theme.primary : theme.surface_alt);
    return color(props.thumb_content_color, track);
}

} // namespace bamboo::toggle::syntax
