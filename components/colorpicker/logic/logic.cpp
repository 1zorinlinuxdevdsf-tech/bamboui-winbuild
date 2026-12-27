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

#include <bamboo/components/colorpicker/ColorPickerLogic.hpp>

#include <bamboo/ui/theme.hpp>

#include <algorithm>

namespace bamboo::colorpicker::logic {

namespace {

float resolve_size(float value, float fallback) {
    return value < 0.0f ? fallback : value;
}

} // namespace

bool parse_hex_rgba(std::string_view text, Color& out) {
    text = trim(text);
    if (text.size() < 4 || text.front() != '#') return false;
    text.remove_prefix(1);
    if (text.size() != 3 && text.size() != 6 && text.size() != 8) return false;
    for (char c : text) {
        if (hex_digit(c) < 0) return false;
    }
    const auto byte = [&](size_t i) {
        return static_cast<uint8_t>(hex_digit(text[i]) * 16 + hex_digit(text[i + 1]));
    };
    if (text.size() == 3) {
        out = Color{static_cast<uint8_t>(hex_digit(text[0]) * 17),
                    static_cast<uint8_t>(hex_digit(text[1]) * 17),
                    static_cast<uint8_t>(hex_digit(text[2]) * 17), 255};
        return true;
    }
    out = Color{byte(0), byte(2), byte(4),
                text.size() == 8 ? byte(6) : static_cast<uint8_t>(255)};
    return true;
}

namespace {

// Resolves hex / transparent / theme token. Returns false for empty or invalid
// strings so callers can skip invalid gradient stops or apply a fallback.
bool resolve_optional_color(std::string_view text, const Theme& th, Color& out) {
    text = trim(text);
    if (text.empty()) return false;
    if (text == "transparent" || text == "none") {
        out = colors::transparent;
        return true;
    }
    if (Color parsed; parse_hex_rgba(text, parsed)) {
        out = parsed;
        return true;
    }
    if (text == "bg") { out = th.bg; return true; }
    if (text == "surface") { out = th.surface; return true; }
    if (text == "surface_alt") { out = th.surface_alt; return true; }
    if (text == "fg") { out = th.fg; return true; }
    if (text == "fg_muted") { out = th.fg_muted; return true; }
    if (text == "border") { out = th.border; return true; }
    if (text == "primary") { out = th.primary; return true; }
    if (text == "primary_fg") { out = th.primary_fg; return true; }
    if (text == "danger") { out = th.danger; return true; }
    if (text == "success") { out = th.success; return true; }
    return false;
}

Color resolve_with_theme(std::string_view text, Color fallback, const Theme& th) {
    Color out{};
    if (resolve_optional_color(text, th, out)) return out;
    return fallback;
}

struct ResolvedStop {
    Color color{};
    float position = 0.0f;
};

// Gathers up to four valid stops, fills automatic positions, sorts them and
// pins the first/last stop to 0/1 (matching BorderGradient's contract).
int gather_gradient_stops(const GradientStyle& style, const Theme& theme,
                          ResolvedStop (&out)[4]) {
    ResolvedStop tmp[4]{};
    int n = 0;
    for (const GradientStopStyle& stop : style.stops) {
        if (n >= 4) break;
        Color color{};
        if (!resolve_optional_color(stop.color, theme, color)) continue;
        const int index = n;
        const float auto_pos = index == 0 ? 0.0f : -1.0f;
        tmp[n].color = color;
        tmp[n].position = stop.position >= 0.0f ? std::clamp(stop.position, 0.0f, 1.0f)
                                                : auto_pos;
        ++n;
    }
    if (n < 2) return 0;
    for (int i = 0; i < n; ++i) {
        if (tmp[i].position < 0.0f) {
            tmp[i].position = static_cast<float>(i) / static_cast<float>(n - 1);
        }
    }
    for (int i = 1; i < n; ++i) {
        ResolvedStop key = tmp[i];
        int j = i - 1;
        while (j >= 0 && tmp[j].position > key.position) {
            tmp[j + 1] = tmp[j];
            --j;
        }
        tmp[j + 1] = key;
    }
    tmp[0].position = 0.0f;
    tmp[n - 1].position = 1.0f;
    for (int i = 0; i < n; ++i) out[i] = tmp[i];
    return n;
}

bool resolve_border_gradient(const GradientStyle& style, const Theme& theme,
                             BorderGradient& out) {
    ResolvedStop stops[4]{};
    const int n = gather_gradient_stops(style, theme, stops);
    if (n < 2) return false;
    out = BorderGradient{};
    out.enabled = true;
    out.angle = style.angle;
    out.stop_count = n;
    for (int i = 0; i < n; ++i) {
        out.stops[i] = BorderGradientStop{stops[i].position, stops[i].color};
    }
    return true;
}

bool resolve_background_gradient(const GradientStyle& style, const Theme& theme,
                                 Gradient& out) {
    ResolvedStop stops[4]{};
    const int n = gather_gradient_stops(style, theme, stops);
    if (n < 2) return false;
    out = Gradient{};
    out.enabled = true;
    out.kind = GradientKind::Linear;
    out.angle = style.angle;
    out.stop_count = n;
    for (int i = 0; i < n; ++i) {
        out.stops[i].color = stops[i].color;
        out.stops[i].position = stops[i].position;
        out.stops[i].has_position = true;
    }
    out.from = stops[0].color;
    out.to = stops[n - 1].color;
    return true;
}

ShadowStack shadow_preset_stack(ShadowPreset preset, const Theme& theme) {
    ShadowStack stack{};
    if (preset == ShadowPreset::Sm) {
        stack.layers[0] = ShadowLayer{0.0f, theme.shadow_dy_sm, theme.shadow_blur_sm, 0.0f,
                                      colors::transparent};
        stack.count = 1;
    } else if (preset == ShadowPreset::Md) {
        stack.layers[0] = ShadowLayer{0.0f, theme.shadow_dy_md, theme.shadow_blur_md, 0.0f,
                                      colors::transparent};
        stack.count = 1;
    } else if (preset == ShadowPreset::Lg) {
        stack.layers[0] = ShadowLayer{0.0f, theme.shadow_dy_lg, theme.shadow_blur_lg, 0.0f,
                                      colors::transparent};
        stack.count = 1;
    }
    return stack;
}

ResolvedPartStyle resolve_part(const PartStyle& raw, const Theme& theme,
                               float uniform_radius, bool base_part,
                               bool legacy_shadow_enabled = false,
                               ShadowPreset legacy_preset = ShadowPreset::Off) {
    ResolvedPartStyle out{};
    out.corners = raw.corners;
    out.radius = Radius4{
        raw.corners.tl >= 0.0f ? raw.corners.tl : uniform_radius,
        raw.corners.tr >= 0.0f ? raw.corners.tr : uniform_radius,
        raw.corners.br >= 0.0f ? raw.corners.br : uniform_radius,
        raw.corners.bl >= 0.0f ? raw.corners.bl : uniform_radius,
    };

    if (raw.shadow_layers.has_value()) {
        out.has_shadow = true;
        const std::vector<ShadowLayer>& layers = *raw.shadow_layers;
        const int count = std::min<int>(static_cast<int>(layers.size()), kMaxShadowLayers);
        out.shadows.count = std::max(0, count);
        for (int i = 0; i < out.shadows.count; ++i) out.shadows.layers[i] = layers[i];
    } else if (raw.shadow.has_value()) {
        out.has_shadow = true;
        out.shadows.layers[0] = *raw.shadow;
        out.shadows.count = 1;
    } else if (raw.shadow_preset != ShadowPreset::Inherit) {
        out.has_shadow = true;
        out.shadows = raw.shadow_preset == ShadowPreset::Off
                          ? ShadowStack{}
                          : shadow_preset_stack(raw.shadow_preset, theme);
    } else if (base_part) {
        out.has_shadow = true;
        if (legacy_shadow_enabled) out.shadows = shadow_preset_stack(legacy_preset, theme);
    }

    resolve_border_gradient(raw.border_gradient, theme, out.border_gradient);
    if (raw.beam.has_value()) {
        out.has_beam = true;
        out.beam = *raw.beam;
    }
    if (!raw.background_gradient.empty()) {
        resolve_background_gradient(raw.background_gradient, theme, out.background_gradient);
    }
    if (raw.opacity.has_value()) {
        out.has_opacity = true;
        out.opacity = std::clamp(*raw.opacity, 0.0f, 1.0f);
    }
    if (raw.clip_path.has_value()) {
        out.has_clip_path = true;
        out.clip_path = *raw.clip_path;
    }
    return out;
}

} // namespace

Color resolve_color(std::string_view text, Color fallback) {
    return resolve_with_theme(text, fallback, Theme::current());
}

ResolvedStyle resolve_style(const ColorPickerStyle& style, const Theme& theme, bool compact) {
    ResolvedStyle r{};

    r.panel_background = resolve_with_theme(style.panel_background, theme.surface, theme);
    r.panel_border_color = resolve_with_theme(style.panel_border_color, theme.border, theme);
    r.panel_border_width = resolve_size(style.panel_border_width, 1.0f);
    r.panel_radius = resolve_size(style.panel_radius, compact ? theme.radius_sm : theme.radius_md);
    r.panel_padding = resolve_size(style.panel_padding, compact ? 8.0f : 14.0f);
    r.panel_gap = resolve_size(style.panel_gap, compact ? 5.0f : 11.0f);
    r.panel_shadow = style.panel_shadow;

    r.gradient_thumb_color = resolve_with_theme(style.gradient_thumb_color, theme.fg, theme);
    r.gradient_thumb_border_color =
        resolve_with_theme(style.gradient_thumb_border_color, theme.surface, theme);
    r.gradient_height = resolve_size(style.gradient_height, compact ? 64.0f : 150.0f);
    r.gradient_radius = resolve_size(style.gradient_radius, compact ? 6.0f : 10.0f);
    r.gradient_thumb_size = resolve_size(style.gradient_thumb_size, compact ? 11.0f : 13.0f);
    r.gradient_thumb_border_width = resolve_size(style.gradient_thumb_border_width, 2.0f);
    r.gradient_thumb_radius =
        resolve_size(style.gradient_thumb_radius, r.gradient_thumb_size * 0.5f);
    r.gradient_thumb_shadow = style.gradient_thumb_shadow;

    r.hue_track_background = resolve_with_theme(style.hue_track_background, theme.surface_alt, theme);
    r.hue_track_border_color = resolve_with_theme(style.hue_track_border_color, theme.border, theme);
    r.hue_thumb_color = resolve_with_theme(style.hue_thumb_color, theme.fg, theme);
    r.hue_thumb_border_color = resolve_with_theme(style.hue_thumb_border_color, theme.surface, theme);
    r.hue_height = resolve_size(style.hue_height, compact ? 14.0f : 20.0f);
    r.hue_track_height = resolve_size(style.hue_track_height, compact ? 10.0f : 14.0f);
    r.hue_track_radius = resolve_size(style.hue_track_radius, r.hue_track_height * 0.5f);
    r.hue_track_border_width = resolve_size(style.hue_track_border_width, 1.0f);
    r.hue_thumb_width = resolve_size(style.hue_thumb_width, compact ? 6.0f : 8.0f);
    r.hue_thumb_height = resolve_size(style.hue_thumb_height, r.hue_height);
    r.hue_thumb_border_width = resolve_size(style.hue_thumb_border_width, 1.0f);
    r.hue_thumb_radius =
        resolve_size(style.hue_thumb_radius, std::min(r.hue_thumb_width, r.hue_thumb_height) * 0.5f);
    r.hue_thumb_shadow = style.hue_thumb_shadow;

    r.alpha_track_background = resolve_with_theme(style.alpha_track_background, theme.surface_alt, theme);
    r.alpha_track_border_color = resolve_with_theme(style.alpha_track_border_color, theme.border, theme);
    r.alpha_checker_color_a = resolve_with_theme(style.alpha_checker_color_a, theme.surface, theme);
    r.alpha_checker_color_b = resolve_with_theme(style.alpha_checker_color_b, theme.surface_alt, theme);
    r.alpha_thumb_color = resolve_with_theme(style.alpha_thumb_color, theme.fg, theme);
    r.alpha_thumb_border_color = resolve_with_theme(style.alpha_thumb_border_color, theme.surface, theme);
    r.alpha_height = resolve_size(style.alpha_height, compact ? 14.0f : 20.0f);
    r.alpha_track_height = resolve_size(style.alpha_track_height, compact ? 10.0f : 14.0f);
    r.alpha_track_radius = resolve_size(style.alpha_track_radius, r.alpha_track_height * 0.5f);
    r.alpha_track_border_width = resolve_size(style.alpha_track_border_width, 1.0f);
    r.alpha_thumb_width = resolve_size(style.alpha_thumb_width, compact ? 6.0f : 8.0f);
    r.alpha_thumb_height = resolve_size(style.alpha_thumb_height, r.alpha_height);
    r.alpha_thumb_border_width = resolve_size(style.alpha_thumb_border_width, 1.0f);
    r.alpha_thumb_radius = resolve_size(
        style.alpha_thumb_radius, std::min(r.alpha_thumb_width, r.alpha_thumb_height) * 0.5f);
    r.alpha_thumb_shadow = style.alpha_thumb_shadow;

    r.input_background = resolve_with_theme(style.input_background, theme.surface_alt, theme);
    r.input_border_color = resolve_with_theme(style.input_border_color, theme.border, theme);
    r.input_text_color = resolve_with_theme(style.input_text_color, theme.fg, theme);
    r.input_prefix_color = resolve_with_theme(style.input_prefix_color, theme.fg_muted, theme);
    r.copy_icon_color = resolve_with_theme(style.copy_icon_color, theme.fg_muted, theme);
    r.copy_background = resolve_with_theme(style.copy_background, colors::transparent, theme);
    r.copy_hover_background = resolve_with_theme(style.copy_hover_background, theme.surface_alt, theme);
    r.input_height = resolve_size(style.input_height, compact ? 26.0f : 40.0f);
    r.input_padding_x = resolve_size(style.input_padding_x, compact ? 8.0f : 10.0f);
    r.input_gap = resolve_size(style.input_gap, compact ? 6.0f : 8.0f);
    r.input_radius = resolve_size(style.input_radius, compact ? 6.0f : 9.0f);
    r.input_border_width = resolve_size(style.input_border_width, compact ? 1.0f : 1.5f);
    r.input_font_size = resolve_size(style.input_font_size, compact ? 11.0f : 13.0f);
    r.copy_icon_size = resolve_size(style.copy_icon_size, compact ? 14.0f : 18.0f);
    r.copy_radius = resolve_size(style.copy_radius, theme.radius_xs);
    r.copy_button_size = resolve_size(style.copy_button_size, compact ? 24.0f : 28.0f);

    r.preset_border_color = resolve_with_theme(style.preset_border_color, theme.border, theme);
    r.preset_active_border_color = resolve_with_theme(style.preset_active_border_color, theme.primary, theme);
    r.preset_hover_border_color = resolve_with_theme(style.preset_hover_border_color, theme.fg_muted, theme);
    r.preset_swatch_size = resolve_size(style.preset_swatch_size, compact ? 20.0f : 26.0f);
    r.preset_swatch_radius = resolve_size(style.preset_swatch_radius, compact ? 5.0f : 8.0f);
    r.preset_gap = resolve_size(style.preset_gap, compact ? 5.0f : 8.0f);
    r.preset_border_width = resolve_size(style.preset_border_width, 1.0f);
    r.preset_active_border_width = resolve_size(style.preset_active_border_width, 2.0f);
    r.preset_columns = std::max(0, style.preset_columns);

    r.preview_border_color = resolve_with_theme(style.preview_border_color, theme.border, theme);
    r.preview_height = resolve_size(style.preview_height, compact ? 24.0f : 36.0f);
    r.preview_radius = resolve_size(style.preview_radius, compact ? 6.0f : 9.0f);
    r.preview_border_width = resolve_size(style.preview_border_width, 1.0f);

    r.gradient_border_color = resolve_with_theme(style.gradient_border_color, theme.border, theme);
    r.copy_border_color = resolve_with_theme(style.copy_border_color, theme.border, theme);

    // Extended per-part styling. Base parts resolve their full shadow stack
    // (preset/legacy/custom) and corner overrides; hover/active preset styles
    // only resolve explicit overrides so they layer on top of the base swatch.
    r.panel = resolve_part(style.panel, theme, r.panel_radius, true, style.panel_shadow,
                           compact ? ShadowPreset::Sm : ShadowPreset::Md);
    r.preview = resolve_part(style.preview, theme, r.preview_radius, true);
    r.gradient_field = resolve_part(style.gradient_field, theme, r.gradient_radius, true);
    r.gradient_thumb =
        resolve_part(style.gradient_thumb, theme, r.gradient_thumb_radius, true,
                     style.gradient_thumb_shadow, ShadowPreset::Sm);
    r.hue_track = resolve_part(style.hue_track, theme, r.hue_track_radius, true);
    r.hue_thumb = resolve_part(style.hue_thumb, theme, r.hue_thumb_radius, true,
                               style.hue_thumb_shadow, ShadowPreset::Sm);
    r.alpha_track = resolve_part(style.alpha_track, theme, r.alpha_track_radius, true);
    r.alpha_thumb = resolve_part(style.alpha_thumb, theme, r.alpha_thumb_radius, true,
                                 style.alpha_thumb_shadow, ShadowPreset::Sm);
    r.input = resolve_part(style.input, theme, r.input_radius, true);
    r.copy = resolve_part(style.copy, theme, r.copy_radius, true);
    r.preset = resolve_part(style.preset, theme, r.preset_swatch_radius, true);
    r.preset_hover = resolve_part(style.preset_hover, theme, r.preset_swatch_radius, false);
    r.preset_active = resolve_part(style.preset_active, theme, r.preset_swatch_radius, false);

    const bool field_gradient = r.gradient_field.border_gradient.enabled;
    r.gradient_border_width =
        style.gradient_border_width < 0.0f
            ? (field_gradient ? 1.0f : 0.0f)
            : style.gradient_border_width;
    const bool copy_gradient = r.copy.border_gradient.enabled;
    r.copy_border_width =
        style.copy_border_width < 0.0f ? (copy_gradient ? 1.0f : 0.0f)
                                       : style.copy_border_width;

    return r;
}

} // namespace bamboo::colorpicker::logic
