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

#include <bamboo/components/scroll/ScrollApi.hpp>

#include <bamboo/components/scroll/ScrollSyntax.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cctype>
#include <string_view>

namespace bamboo::scroll {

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

ScrollbarMode mode_from(std::string_view value, ScrollbarMode fallback) {
    if (value == "always") return ScrollbarMode::Always;
    if (value == "hover") return ScrollbarMode::Hover;
    if (value == "hidden" || value == "never" || value == "none") {
        return ScrollbarMode::Hidden;
    }
    if (value == "auto") return ScrollbarMode::Auto;
    return fallback;
}

ScrollbarSide side_from(std::string_view value, ScrollbarSide fallback) {
    if (value == "left") return ScrollbarSide::Left;
    if (value == "right") return ScrollbarSide::Right;
    return fallback;
}

ScrollAxis axis_from(std::string_view value, ScrollAxis fallback) {
    if (value == "horizontal" || value == "x") return ScrollAxis::Horizontal;
    if (value == "both" || value == "xy" || value == "all") return ScrollAxis::Both;
    if (value == "vertical" || value == "y") return ScrollAxis::Vertical;
    return fallback;
}

void parse_optional_color(const Props& props, const char* key, Color& slot,
                          bool& touched) {
    std::string text = props.string(key, "");
    if (text.empty()) return;
    slot = parse_color(text, slot);
    touched = true;
}

void parse_gradient(const Props& props, const std::string& prefix, Gradient& out,
                    bool& touched) {
    std::string from = props.string(prefix + "_from", "");
    std::string to = props.string(prefix + "_to", "");
    if (from.empty() && to.empty()) return;
    if (!from.empty()) out.from = parse_color(from, out.from);
    if (!to.empty()) out.to = parse_color(to, out.to);
    out.angle = static_cast<float>(props.number(prefix + "_angle", out.angle));
    out.enabled = true;
    touched = true;
}

void parse_glass(const Props& props, const std::string& bool_key,
                 const std::string& base, LiquidGlass& g, bool& enabled) {
    enabled = props.boolean(bool_key, enabled);
    auto number = [&](const char* name, float fallback) {
        return static_cast<float>(props.number(base + name, fallback));
    };
    g.refraction = number("refraction", g.refraction);
    g.magnify = number("magnify", g.magnify);
    g.dispersion = number("dispersion", g.dispersion);
    g.bend_curve = number("bend_curve", g.bend_curve);
    g.bevel = number("bevel", g.bevel);
    g.blur = number("blur", g.blur);
    g.tint = number("tint", g.tint);
    {
        const std::string tint = props.string(base + "tint_color", "");
        if (!tint.empty()) g.tint_color = parse_color(tint, g.tint_color);
    }
    g.saturation = number("saturation", g.saturation);
    g.rim = number("rim", g.rim);
    g.fresnel = number("fresnel", g.fresnel);
    g.light = number("light", g.light);
    g.light_angle = number("light_angle", g.light_angle);
    g.cursor_light = props.boolean(base + "cursor_light", g.cursor_light);
    g.mirror = number("mirror", g.mirror);
    g.shadow = number("shadow", g.shadow);
    g.opacity = number("opacity", g.opacity);
}

} // namespace

void apply(Element& el, const ScrollProps& props) {
    el.scroll_options(to_options(props));
    if (!props.key.empty()) el.scroll_key(props.key);

    if (props.viewport_width > 0.0f) el.w(px(props.viewport_width));
    if (props.viewport_height > 0.0f) el.h(px(props.viewport_height));
    if (props.padding > 0.0f) el.p(props.padding);
    if (props.gap > 0.0f) el.gap(props.gap);
}

Element build(const ScrollProps& props) {
    Element root = div().flex_col().shrink(0.0f);
    syntax::apply(root, props);
    return root;
}

ScrollProps from_props(const Props& props, ScrollProps fallback) {
    ScrollProps out = fallback;
    out.enabled = props.boolean("scroll", out.enabled);

    std::string mode = props.string("scrollbar", "auto");
    std::string side = props.string("scrollbar_side", "right");
    for (char& c : mode) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (char& c : side) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.mode = mode_from(mode, out.mode);
    out.side = side_from(side, out.side);
    {
        std::string xmode = props.string("scrollbar_x", "inherit");
        for (char& c : xmode) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (xmode.empty() || xmode == "inherit") {
            out.mode_x = ScrollbarMode::Inherit;
        } else {
            out.mode_x = mode_from(xmode, out.mode_x);
        }
    }

    std::string axis = props.string("scroll_axis", "vertical");
    for (char& c : axis) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.axis = axis_from(axis, out.axis);
    // `scroll_horizontal` is the shorthand for "keep vertical, add sideways".
    if (props.boolean("scroll_horizontal", false) && out.axis == ScrollAxis::Vertical) {
        out.axis = ScrollAxis::Both;
    }

    out.width = static_cast<float>(props.number("scrollbar_width", out.width));
    out.hover_width =
        static_cast<float>(props.number("scrollbar_hover_width", out.hover_width));
    out.inset = static_cast<float>(props.number("scrollbar_inset", out.inset));
    out.radius = static_cast<float>(props.number("scrollbar_radius", out.radius));
    out.min_thumb =
        static_cast<float>(props.number("scrollbar_min_thumb", out.min_thumb));
    out.reserve_space = props.boolean("scrollbar_reserve", out.reserve_space);
    out.auto_bottom = props.boolean("scroll_auto_bottom", out.auto_bottom);
    {
        std::string reveal = props.string("scrollbar_reveal", "");
        for (char& c : reveal) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (reveal == "visible" || reveal == "always") {
            out.reveal = ScrollbarReveal::Visible;
        } else if (reveal == "hover" || reveal == "container_hover" || reveal == "on_hover") {
            out.reveal = ScrollbarReveal::OnContainerHover;
        } else if (reveal == "inherit" || reveal.empty()) {
            out.reveal = ScrollbarReveal::Inherit;
        }
    }
    // ── Scrollbar appearance ─────────────────────────────────────────────
    // Thumb: solid color, opacity, gradient, hover overrides and liquid glass.
    {
        bool color_set = false;
        parse_optional_color(props, "scrollbar_color", out.thumb.color, color_set);
        if (color_set) out.thumb_color = out.thumb.color;
        if (props.has("scrollbar_opacity")) {
            out.thumb.opacity = static_cast<float>(props.number("scrollbar_opacity",
                                                                out.thumb.opacity));
        }
        if (props.has("scrollbar_hover_opacity")) {
            out.thumb.hover_opacity = static_cast<float>(
                props.number("scrollbar_hover_opacity", out.thumb.hover_opacity));
        }
        bool hover_color_set = false;
        parse_optional_color(props, "scrollbar_hover_color",
                             out.thumb.hover_color, hover_color_set);
        bool grad_touched = false;
        parse_gradient(props, "scrollbar_gradient", out.thumb.gradient, grad_touched);
        bool hover_grad_touched = false;
        parse_gradient(props, "scrollbar_hover_gradient", out.thumb.hover_gradient,
                       hover_grad_touched);
        parse_glass(props, "scrollbar_liquid_glass", "scrollbar_glass_",
                    out.thumb.glass, out.thumb.liquid_glass);
        if (props.has("scrollbar_hover_liquid_glass")) {
            out.thumb.hover_liquid_glass =
                props.boolean("scrollbar_hover_liquid_glass", out.thumb.hover_liquid_glass);
        }
        if (out.thumb.hover_liquid_glass) out.thumb.hover_glass = out.thumb.glass;
    }
    // Track: color, opacity, gradient and liquid glass.
    {
        bool color_set = false;
        parse_optional_color(props, "scrollbar_track_color", out.track.color, color_set);
        if (color_set) out.track_color = out.track.color;
        if (props.has("scrollbar_track_opacity")) {
            out.track.opacity = static_cast<float>(
                props.number("scrollbar_track_opacity", out.track.opacity));
        }
        bool grad_touched = false;
        parse_gradient(props, "scrollbar_track_gradient", out.track.gradient, grad_touched);
        parse_glass(props, "scrollbar_track_liquid_glass", "scrollbar_track_glass_",
                    out.track.glass, out.track.liquid_glass);
    }
    out.key = props.string("scroll_key", out.key);

    out.viewport_width =
        static_cast<float>(props.number("width", out.viewport_width));
    out.viewport_height =
        static_cast<float>(props.number("height", out.viewport_height));
    out.padding = static_cast<float>(props.number("padding", out.padding));
    out.gap = static_cast<float>(props.number("gap", out.gap));
    return out;
}

} // namespace bamboo::scroll
