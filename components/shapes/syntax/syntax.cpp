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

#include <bamboo/components/shapes/ShapesSyntax.hpp>

#include <bamboo/ui/theme.hpp>

#include <string_view>

namespace bamboo::shapes::syntax {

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

ShapeKind core_kind(Shape shape) {
    switch (shape) {
        case Shape::Line: return ShapeKind::Line;
        case Shape::Circle: return ShapeKind::Circle;
        case Shape::Triangle:
        case Shape::Polygon: return ShapeKind::Polygon;
        case Shape::Square:
        case Shape::Rect: break;
    }
    return ShapeKind::Rect;
}

} // namespace

void apply(Element& el, const ShapesProps& props) {
    const Theme& theme = Theme::current();

    ShapePaint paint;
    paint.kind = core_kind(props.shape);
    paint.angle = props.angle;
    paint.thickness = props.thickness;
    paint.sides = props.sides;
    paint.fill = parse_color(props.fill, theme.fg);
    paint.stroke = props.thickness > 0.0f ? parse_color(props.stroke, theme.primary)
                                          : colors::transparent;

    if (paint.kind == ShapeKind::Line) {
        // A line has no interior: its stroke color paints the line itself, and
        // a zero thickness still needs a visible width.
        paint.fill = props.stroke.empty() ? paint.fill
                                          : parse_color(props.stroke, theme.primary);
        paint.stroke = colors::transparent;
        if (paint.thickness <= 0.0f) paint.thickness = 2.0f;
    }

    el.w(px(props.width)).h(px(props.height)).shape(paint);
    if (paint.kind == ShapeKind::Rect && props.radius > 0.0f) el.rounded(props.radius);
}

} // namespace bamboo::shapes::syntax
