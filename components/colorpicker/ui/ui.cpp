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

#include <bamboo/component/entry.hpp>
#include <bamboo/components/colorpicker/ColorPickerApi.hpp>
#include <bamboo/components/colorpicker/ColorPickerLogic.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace {

using namespace bamboo;

// Old syntax helpers (and some hand-built Props) wrote booleans as the strings
// "true"/"false". Parse those as well as real bools so existing callers keep
// working.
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

bool toggle_prop(const Props& props, std::string_view key, std::string_view alias,
                 bool fallback) {
    if (props.has(key)) return prop_bool(props, key, fallback);
    if (!alias.empty() && props.has(alias)) return prop_bool(props, alias, fallback);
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

colorpicker::ShadowPreset parse_shadow_preset(std::string_view raw) {
    const std::string value = lower_trim(raw);
    if (value.empty() || value == "inherit" || value == "default" || value == "custom") {
        return colorpicker::ShadowPreset::Inherit;
    }
    if (value == "none" || value == "off" || value == "false" || value == "0") {
        return colorpicker::ShadowPreset::Off;
    }
    if (value == "sm" || value == "small") return colorpicker::ShadowPreset::Sm;
    if (value == "md" || value == "medium") return colorpicker::ShadowPreset::Md;
    if (value == "lg" || value == "large") return colorpicker::ShadowPreset::Lg;
    return colorpicker::ShadowPreset::Inherit;
}

void read_gradient_props(const Props& props, const std::string& prefix,
                         colorpicker::GradientStyle& out) {
    const auto add = [&](const std::string& name) {
        const std::string color = props.string(prefix + name, "");
        if (!color.empty()) {
            out.stops.push_back(colorpicker::gradient_stop(color));
        }
    };
    add("_from");
    add("_mid");
    add("_to");
    out.angle = static_cast<float>(props.number(prefix + "_angle", 0.0));
}

// Reads the flat manifest props for one PartStyle. Corner prop names use
// radius_prefix + "_radius_tl/tr/br/bl"; all other props use prefix + suffix.
void read_part_style(const Props& props, const std::string& prefix,
                     const std::string& radius_prefix, colorpicker::PartStyle& part) {
    const auto read_corner = [&](const char* suffix, float& target) {
        const std::string key = radius_prefix + "_radius_" + suffix;
        const double value = props.number(key, -1.0);
        if (value >= 0.0) target = static_cast<float>(value);
    };
    read_corner("tl", part.corners.tl);
    read_corner("tr", part.corners.tr);
    read_corner("br", part.corners.br);
    read_corner("bl", part.corners.bl);

    const std::string preset_raw = props.string(prefix + "_shadow_preset", "");
    const std::string preset_norm = lower_trim(preset_raw);
    const bool custom_requested = preset_norm == "custom";
    part.shadow_preset = parse_shadow_preset(preset_norm);

    const float dx = static_cast<float>(props.number(prefix + "_shadow_dx", 0.0));
    const float dy = static_cast<float>(props.number(prefix + "_shadow_dy", 6.0));
    const float blur = static_cast<float>(props.number(prefix + "_shadow_blur", 14.0));
    const float spread = static_cast<float>(props.number(prefix + "_shadow_spread", 0.0));
    const std::string color = props.string(prefix + "_shadow_color", "");
    const bool custom_fields =
        dx != 0.0f || dy != 6.0f || blur != 14.0f || spread != 0.0f || !color.empty();
    const bool explicit_preset = part.shadow_preset != colorpicker::ShadowPreset::Inherit;
    if (custom_requested || (custom_fields && !explicit_preset)) {
        ShadowLayer layer;
        layer.dx = dx;
        layer.dy = dy;
        layer.blur = blur;
        layer.spread = spread;
        // Empty or invalid colour -> transparent, which ShadowLayer resolves
        // from Theme::shadow_color at paint time (same as resolve_color rules).
        layer.color = colorpicker::logic::resolve_color(color, colors::transparent);
        part.shadow = layer;
    }

    read_gradient_props(props, prefix + "_border_gradient", part.border_gradient);
    read_gradient_props(props, prefix + "_bg_gradient", part.background_gradient);

    const double opacity = props.number(prefix + "_opacity", -1.0);
    if (opacity >= 0.0) part.opacity = static_cast<float>(opacity);

    const bool beam_flag = prop_bool(props, prefix + "_border_beam", false);
    const double beam_width = props.number(prefix + "_border_beam_width", -1.0);
    const double beam_glow = props.number(prefix + "_border_beam_glow", -1.0);
    const double beam_glow_strength = props.number(prefix + "_border_beam_glow_strength", -1.0);
    const double beam_speed = props.number(prefix + "_border_beam_speed", -1.0);
    const double beam_angle = props.number(prefix + "_border_beam_angle", 0.0);
    const double beam_softness = props.number(prefix + "_border_beam_softness", -1.0);
    const double beam_arc = props.number(prefix + "_border_beam_beam", -1.0);
    const std::string beam_from = props.string(prefix + "_border_beam_from", "");
    const std::string beam_to = props.string(prefix + "_border_beam_to", "");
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
        beam.from = colorpicker::logic::resolve_color(beam_from, colors::transparent);
        beam_dirty = true;
    }
    if (!beam_to.empty()) {
        beam.to = colorpicker::logic::resolve_color(beam_to, colors::transparent);
        beam_dirty = true;
    }
    if (beam_flag || beam_dirty) part.beam = beam;
}

colorpicker::ColorPickerProps to_colorpicker_props(const Props& props) {
    colorpicker::ColorPickerProps out;
    out.value = props.string("value", out.value);
    out.width = static_cast<int>(props.number("width", static_cast<double>(out.width)));
    out.show_alpha = prop_bool(props, "show_alpha", out.show_alpha);
    out.show_presets = toggle_prop(props, "show_presets", "show_swatches", out.show_presets);
    out.compact = prop_bool(props, "compact", out.compact);
    out.alpha = props.number("alpha", out.alpha);
    out.state_key = props.string("state_key", out.state_key);

    out.show_gradient = toggle_prop(props, "show_gradient", "show_canvas", out.show_gradient);
    out.show_hue_slider =
        toggle_prop(props, "show_hue_slider", "show_hue", out.show_hue_slider);
    out.show_hex = toggle_prop(props, "show_hex", "show_input", out.show_hex);
    out.show_copy = toggle_prop(props, "show_copy", "show_dropper", out.show_copy);
    out.show_preview = prop_bool(props, "show_preview", out.show_preview);
    out.disabled = prop_bool(props, "disabled", out.disabled);

    if (props.has("presets")) {
        out.presets = colorpicker::logic::parse_presets_csv(props.string("presets", ""));
    }

    colorpicker::ColorPickerStyle& s = out.style;
    const auto str = [&](std::string_view name, std::string& field) {
        if (props.has(name)) field = props.string(name, field);
    };
    const auto num = [&](std::string_view name, float& field) {
        if (props.has(name)) field = static_cast<float>(props.number(name, field));
    };
    const auto flag = [&](std::string_view name, bool& field) {
        if (props.has(name)) field = prop_bool(props, name, field);
    };
    const auto integer = [&](std::string_view name, int& field) {
        if (props.has(name)) field = static_cast<int>(props.number(name, field));
    };

    str("panel_background", s.panel_background);
    str("panel_border_color", s.panel_border_color);
    num("panel_border_width", s.panel_border_width);
    num("panel_radius", s.panel_radius);
    num("panel_padding", s.panel_padding);
    num("panel_gap", s.panel_gap);
    flag("panel_shadow", s.panel_shadow);

    str("gradient_thumb_color", s.gradient_thumb_color);
    str("gradient_thumb_border_color", s.gradient_thumb_border_color);
    num("gradient_height", s.gradient_height);
    num("gradient_radius", s.gradient_radius);
    num("gradient_thumb_size", s.gradient_thumb_size);
    num("gradient_thumb_border_width", s.gradient_thumb_border_width);
    num("gradient_thumb_radius", s.gradient_thumb_radius);
    flag("gradient_thumb_shadow", s.gradient_thumb_shadow);

    str("hue_track_background", s.hue_track_background);
    str("hue_track_border_color", s.hue_track_border_color);
    str("hue_thumb_color", s.hue_thumb_color);
    str("hue_thumb_border_color", s.hue_thumb_border_color);
    num("hue_height", s.hue_height);
    num("hue_track_height", s.hue_track_height);
    num("hue_track_radius", s.hue_track_radius);
    num("hue_track_border_width", s.hue_track_border_width);
    num("hue_thumb_width", s.hue_thumb_width);
    num("hue_thumb_height", s.hue_thumb_height);
    num("hue_thumb_border_width", s.hue_thumb_border_width);
    num("hue_thumb_radius", s.hue_thumb_radius);
    flag("hue_thumb_shadow", s.hue_thumb_shadow);

    str("alpha_track_background", s.alpha_track_background);
    str("alpha_track_border_color", s.alpha_track_border_color);
    str("alpha_checker_color_a", s.alpha_checker_color_a);
    str("alpha_checker_color_b", s.alpha_checker_color_b);
    str("alpha_thumb_color", s.alpha_thumb_color);
    str("alpha_thumb_border_color", s.alpha_thumb_border_color);
    num("alpha_height", s.alpha_height);
    num("alpha_track_height", s.alpha_track_height);
    num("alpha_track_radius", s.alpha_track_radius);
    num("alpha_track_border_width", s.alpha_track_border_width);
    num("alpha_thumb_width", s.alpha_thumb_width);
    num("alpha_thumb_height", s.alpha_thumb_height);
    num("alpha_thumb_border_width", s.alpha_thumb_border_width);
    num("alpha_thumb_radius", s.alpha_thumb_radius);
    flag("alpha_thumb_shadow", s.alpha_thumb_shadow);

    str("input_background", s.input_background);
    str("input_border_color", s.input_border_color);
    str("input_text_color", s.input_text_color);
    str("input_prefix_color", s.input_prefix_color);
    str("copy_icon_color", s.copy_icon_color);
    str("copy_background", s.copy_background);
    str("copy_hover_background", s.copy_hover_background);
    num("input_height", s.input_height);
    num("input_padding_x", s.input_padding_x);
    num("input_gap", s.input_gap);
    num("input_radius", s.input_radius);
    num("input_border_width", s.input_border_width);
    num("input_font_size", s.input_font_size);
    num("copy_icon_size", s.copy_icon_size);
    num("copy_radius", s.copy_radius);
    num("copy_button_size", s.copy_button_size);

    str("preset_border_color", s.preset_border_color);
    str("preset_active_border_color", s.preset_active_border_color);
    str("preset_hover_border_color", s.preset_hover_border_color);
    num("preset_swatch_size", s.preset_swatch_size);
    num("preset_swatch_radius", s.preset_swatch_radius);
    num("preset_gap", s.preset_gap);
    num("preset_border_width", s.preset_border_width);
    num("preset_active_border_width", s.preset_active_border_width);
    integer("preset_columns", s.preset_columns);

    str("preview_border_color", s.preview_border_color);
    num("preview_height", s.preview_height);
    num("preview_radius", s.preview_radius);
    num("preview_border_width", s.preview_border_width);

    str("gradient_border_color", s.gradient_border_color);
    num("gradient_border_width", s.gradient_border_width);
    str("copy_border_color", s.copy_border_color);
    num("copy_border_width", s.copy_border_width);

    read_part_style(props, "panel", "panel", s.panel);
    read_part_style(props, "preview", "preview", s.preview);
    read_part_style(props, "gradient", "gradient", s.gradient_field);
    read_part_style(props, "gradient_thumb", "gradient_thumb", s.gradient_thumb);
    read_part_style(props, "hue_track", "hue_track", s.hue_track);
    read_part_style(props, "hue_thumb", "hue_thumb", s.hue_thumb);
    read_part_style(props, "alpha_track", "alpha_track", s.alpha_track);
    read_part_style(props, "alpha_thumb", "alpha_thumb", s.alpha_thumb);
    read_part_style(props, "input", "input", s.input);
    read_part_style(props, "copy", "copy", s.copy);
    read_part_style(props, "preset", "preset_swatch", s.preset);
    read_part_style(props, "preset_hover", "preset_hover", s.preset_hover);
    read_part_style(props, "preset_active", "preset_active", s.preset_active);

    return out;
}

Element build_colorpicker(Ui& ui, const Props& props) {
    return colorpicker::build(ui, to_colorpicker_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(colorpicker, build_colorpicker)
