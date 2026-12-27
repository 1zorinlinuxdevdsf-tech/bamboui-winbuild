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

#include "SliderUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <bamboo/components/slider/SliderLogic.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>

namespace bamboo::slider::ui {

Element build(const SliderProps& props) { return ::bamboo::slider::build(props); }

Element build(const SliderProps& props, Ui& ui) {
    return ::bamboo::slider::build(props, ui);
}

} // namespace bamboo::slider::ui

namespace {

using namespace bamboo;

bool string_to_bool(std::string_view text, bool fallback) {
    std::string lower;
    lower.reserve(text.size());
    for (char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    if (lower == "true" || lower == "1" || lower == "yes" || lower == "on") return true;
    if (lower == "false" || lower == "0" || lower == "no" || lower == "off") return false;
    return fallback;
}

bool prop_bool(const Props& props, std::string_view key, bool fallback) {
    const Props::Map& values = props.values();
    const auto it = values.find(key);
    if (it == values.end()) return fallback;
    if (const auto* flag = std::get_if<bool>(&it->second)) return *flag;
    if (const auto* text = std::get_if<std::string>(&it->second)) {
        return string_to_bool(*text, fallback);
    }
    if (const auto* number = std::get_if<double>(&it->second)) return *number != 0.0;
    return fallback;
}

std::string lower_trim(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

slider::ShadowPreset parse_shadow_preset(std::string_view raw) {
    const std::string value = lower_trim(raw);
    if (value.empty() || value == "inherit" || value == "default" || value == "custom") {
        return slider::ShadowPreset::Inherit;
    }
    if (value == "none" || value == "off" || value == "false" || value == "0") {
        return slider::ShadowPreset::Off;
    }
    if (value == "sm" || value == "small") return slider::ShadowPreset::Sm;
    if (value == "md" || value == "medium") return slider::ShadowPreset::Md;
    if (value == "lg" || value == "large") return slider::ShadowPreset::Lg;
    return slider::ShadowPreset::Inherit;
}

void read_gradient_props(const Props& props, const std::string& prefix,
                         slider::GradientStyle& out) {
    const auto add = [&](const std::string& name) {
        const std::string color = props.string(prefix + name, "");
        if (!color.empty()) out.stops.push_back(slider::gradient_stop(color));
    };
    add("_from");
    add("_mid");
    add("_to");
    out.angle = static_cast<float>(props.number(prefix + "_angle", 0.0));
}

void read_part_style(const Props& props, const std::string& prefix,
                     slider::PartStyle& part) {
    const std::string base = prefix;
    const std::string bg = props.string(base + "_background", "");
    if (!bg.empty()) part.background = bg;
    const std::string border = props.string(base + "_border_color", "");
    if (!border.empty()) part.border_color = border;
    const std::string text_color = props.string(base + "_text_color", "");
    if (!text_color.empty()) part.text_color = text_color;
    if (props.has(base + "_border_width")) {
        part.border_width = static_cast<float>(props.number(base + "_border_width", -1.0));
    }
    if (props.has(base + "_radius")) {
        part.radius = static_cast<float>(props.number(base + "_radius", -1.0));
    }
    const auto read_corner = [&](const char* suffix, float& target) {
        const std::string key = base + "_radius_" + suffix;
        if (!props.has(key)) return;
        const double value = props.number(key, -1.0);
        if (value >= 0.0) target = static_cast<float>(value);
    };
    read_corner("tl", part.corners.tl);
    read_corner("tr", part.corners.tr);
    read_corner("br", part.corners.br);
    read_corner("bl", part.corners.bl);

    const std::string preset_raw = props.string(base + "_shadow_preset", "");
    const std::string preset_norm = lower_trim(preset_raw);
    const bool custom_requested = preset_norm == "custom";
    part.shadow_preset = parse_shadow_preset(preset_norm);

    const float dx = static_cast<float>(props.number(base + "_shadow_dx", 0.0));
    const float dy = static_cast<float>(props.number(base + "_shadow_dy", 6.0));
    const float blur = static_cast<float>(props.number(base + "_shadow_blur", 14.0));
    const float spread = static_cast<float>(props.number(base + "_shadow_spread", 0.0));
    const std::string color = props.string(base + "_shadow_color", "");
    const bool custom_fields =
        dx != 0.0f || dy != 6.0f || blur != 14.0f || spread != 0.0f || !color.empty();
    const bool explicit_preset = part.shadow_preset != slider::ShadowPreset::Inherit;
    if (custom_requested || (custom_fields && !explicit_preset)) {
        ShadowLayer layer;
        layer.dx = dx;
        layer.dy = dy;
        layer.blur = blur;
        layer.spread = spread;
        layer.color = slider::logic::resolve_color(color, colors::transparent);
        part.shadow = layer;
    }

    read_gradient_props(props, base + "_border_gradient", part.border_gradient);
    read_gradient_props(props, base + "_bg_gradient", part.background_gradient);

    if (props.has(base + "_opacity")) {
        part.opacity = static_cast<float>(props.number(base + "_opacity", -1.0));
    }

    const bool beam_flag = prop_bool(props, base + "_border_beam", false);
    const double beam_width = props.number(base + "_border_beam_width", -1.0);
    const double beam_glow = props.number(base + "_border_beam_glow", -1.0);
    const double beam_glow_strength = props.number(base + "_border_beam_glow_strength", -1.0);
    const double beam_speed = props.number(base + "_border_beam_speed", -1.0);
    const double beam_angle = props.number(base + "_border_beam_angle", 0.0);
    const double beam_softness = props.number(base + "_border_beam_softness", -1.0);
    const double beam_arc = props.number(base + "_border_beam_beam", -1.0);
    const std::string beam_from = props.string(base + "_border_beam_from", "");
    const std::string beam_to = props.string(base + "_border_beam_to", "");
    BorderBeam beam{};
    bool beam_dirty = false;
    if (beam_width >= 0.0) { beam.width = static_cast<float>(beam_width); beam_dirty = true; }
    if (beam_glow >= 0.0) { beam.glow = static_cast<float>(beam_glow); beam_dirty = true; }
    if (beam_glow_strength >= 0.0) {
        beam.glow_strength = static_cast<float>(beam_glow_strength);
        beam_dirty = true;
    }
    if (beam_speed >= 0.0) { beam.speed = static_cast<float>(beam_speed); beam_dirty = true; }
    if (beam_angle != 0.0) { beam.angle = static_cast<float>(beam_angle); beam_dirty = true; }
    if (beam_softness >= 0.0) {
        beam.softness = static_cast<float>(beam_softness);
        beam_dirty = true;
    }
    if (beam_arc >= 0.0) { beam.beam = static_cast<float>(beam_arc); beam_dirty = true; }
    if (!beam_from.empty()) {
        beam.from = slider::logic::resolve_color(beam_from, colors::transparent);
        beam_dirty = true;
    }
    if (!beam_to.empty()) {
        beam.to = slider::logic::resolve_color(beam_to, colors::transparent);
        beam_dirty = true;
    }
    if (beam_flag || beam_dirty) part.beam = beam;
}

bool parse_optional_float_prop(const Props& props, std::string_view key, float& out) {
    const Props::Map& values = props.values();
    const auto it = values.find(key);
    if (it == values.end()) return false;
    if (const auto* number = std::get_if<double>(&it->second)) {
        if (!std::isfinite(*number)) return false;
        out = static_cast<float>(*number);
        return true;
    }
    if (const auto* text = std::get_if<std::string>(&it->second)) {
        const std::string trimmed = lower_trim(*text);
        if (trimmed.empty() || trimmed == "middle" || trimmed == "mid") return false;
        char* end = nullptr;
        const float value = std::strtof(text->c_str(), &end);
        if (end && *end == '\0' && std::isfinite(value)) {
            out = value;
            return true;
        }
    }
    return false;
}

slider::SliderProps to_slider_props(const Props& props) {
    slider::SliderProps out;
    out.value = static_cast<float>(props.number("value", out.value));
    out.min = static_cast<float>(props.number("min", out.min));
    out.max = static_cast<float>(props.number("max", out.max));
    out.step = static_cast<float>(props.number("step", out.step));
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.track_height = static_cast<float>(props.number("track_height", out.track_height));
    out.thumb_size = static_cast<float>(props.number("thumb_size", out.thumb_size));
    std::string shape = props.string("shape", "oval");
    for (char& c : shape) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.shape = (shape == "cube" || shape == "square") ? slider::SliderShape::Cube
                                                         : slider::SliderShape::Oval;
    std::string orientation = props.string("orientation", "horizontal");
    for (char& c : orientation) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    out.orientation = (orientation == "vertical" || orientation == "v")
                          ? slider::SliderOrientation::Vertical
                          : slider::SliderOrientation::Horizontal;
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.disabled = prop_bool(props, "disabled", out.disabled);

    out.state_key = props.string("state_key", out.state_key);
    out.key = props.string("key", out.key);
    out.range = prop_bool(props, "range", out.range);
    out.upper_value = static_cast<float>(props.number("upper_value", out.upper_value));
    out.min_separation = static_cast<float>(props.number("min_separation", out.min_separation));
    out.on_range_change = {};
    out.inverted = prop_bool(props, "inverted", out.inverted);
    out.rtl = prop_bool(props, "rtl", out.rtl);
    out.compact = prop_bool(props, "compact", out.compact);
    out.show_ticks = prop_bool(props, "show_ticks", out.show_ticks);
    if (props.has("ticks")) out.ticks = slider::logic::parse_ticks_csv(props.string("ticks", ""));
    out.tick_count = static_cast<int>(props.number("tick_count", out.tick_count));
    out.show_tick_labels = prop_bool(props, "show_tick_labels", out.show_tick_labels);
    out.label = props.string("label", out.label);
    out.description = props.string("description", out.description);
    out.show_value = prop_bool(props, "show_value", out.show_value);
    out.show_value_bubble = prop_bool(props, "show_value_bubble", out.show_value_bubble);
    out.aria_label = props.string("aria_label", out.aria_label);
    out.value_format = props.string("value_format", out.value_format);
    out.decimals = static_cast<int>(props.number("decimals", out.decimals));
    out.prefix = props.string("prefix", out.prefix);
    out.suffix = props.string("suffix", out.suffix);
    out.reset_on_double_click =
        prop_bool(props, "reset_on_double_click", out.reset_on_double_click);
    out.wheel_enabled = prop_bool(props, "wheel_enabled", out.wheel_enabled);
    out.wheel_step = static_cast<float>(props.number("wheel_step", out.wheel_step));
    out.page_step = static_cast<float>(props.number("page_step", out.page_step));
    out.focusable = prop_bool(props, "focusable", out.focusable);
    float reset = 0.0f;
    if (parse_optional_float_prop(props, "reset_value", reset)) out.reset_value = reset;
    if (parse_optional_float_prop(props, "reset_upper_value", reset)) out.reset_upper_value = reset;

    slider::SliderStyle& s = out.style;
    const auto str = [&](std::string_view name, std::string& field) {
        if (props.has(name)) field = props.string(name, field);
    };
    const auto num = [&](std::string_view name, float& field) {
        if (props.has(name)) field = static_cast<float>(props.number(name, field));
    };

    str("track_background", s.track_background);
    str("track_border_color", s.track_border_color);
    num("track_border_width", s.track_border_width);
    num("track_radius", s.track_radius);
    str("fill_background", s.fill_background);
    str("fill_border_color", s.fill_border_color);
    num("fill_border_width", s.fill_border_width);
    num("fill_radius", s.fill_radius);
    str("thumb_background", s.thumb_background);
    str("thumb_border_color", s.thumb_border_color);
    num("thumb_border_width", s.thumb_border_width);
    num("thumb_radius", s.thumb_radius);
    str("thumb_hover_background", s.thumb_hover_background);
    str("thumb_hover_border_color", s.thumb_hover_border_color);
    str("thumb_press_background", s.thumb_press_background);
    str("thumb_press_border_color", s.thumb_press_border_color);
    str("focus_ring_border_color", s.focus_ring_border_color);
    num("focus_ring_width", s.focus_ring_width);
    num("focus_ring_offset", s.focus_ring_offset);
    num("focus_ring_radius", s.focus_ring_radius);
    str("tick_color", s.tick_color);
    num("tick_thickness", s.tick_thickness);
    num("tick_length", s.tick_length);
    num("tick_gap", s.tick_gap);
    str("tick_label_color", s.tick_label_color);
    num("tick_label_font_size", s.tick_label_font_size);
    num("tick_label_gap", s.tick_label_gap);
    str("label_color", s.label_color);
    num("label_font_size", s.label_font_size);
    num("label_gap", s.label_gap);
    str("description_color", s.description_color);
    num("description_font_size", s.description_font_size);
    num("description_gap", s.description_gap);
    str("value_color", s.value_color);
    num("value_font_size", s.value_font_size);
    num("value_gap", s.value_gap);
    str("bubble_background", s.bubble_background);
    str("bubble_border_color", s.bubble_border_color);
    str("bubble_text_color", s.bubble_text_color);
    num("bubble_border_width", s.bubble_border_width);
    num("bubble_radius", s.bubble_radius);
    num("bubble_padding_x", s.bubble_padding_x);
    num("bubble_padding_y", s.bubble_padding_y);
    num("bubble_font_size", s.bubble_font_size);
    num("bubble_gap", s.bubble_gap);
    num("disabled_opacity", s.disabled_opacity);

    read_part_style(props, "root", s.root);
    read_part_style(props, "track", s.track);
    read_part_style(props, "fill", s.fill);
    read_part_style(props, "thumb", s.thumb);
    read_part_style(props, "thumb_upper", s.thumb_upper);
    read_part_style(props, "ticks", s.ticks);
    read_part_style(props, "tick_labels", s.tick_labels);
    read_part_style(props, "label", s.label);
    read_part_style(props, "description", s.description);
    read_part_style(props, "value", s.value);
    read_part_style(props, "bubble", s.bubble);
    read_part_style(props, "focus_ring", s.focus_ring);
    return out;
}

Element build_slider(Ui& ui, const Props& props) {
    return slider::build(to_slider_props(props), ui);
}

} // namespace

BAMBOO_COMPONENT_ENTRY(slider, build_slider)
