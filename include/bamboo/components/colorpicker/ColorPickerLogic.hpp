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

#pragma once
#include <bamboo/components/colorpicker/ColorPickerTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {
struct Theme;
}

namespace bamboo::colorpicker::logic {

// ── RGB / HSV conversion ────────────────────────────────────────────────────

struct Rgb { double r = 0.0; double g = 0.0; double b = 0.0; };
struct Hsv { double h = 0.0; double s = 1.0; double v = 1.0; };

inline std::string_view trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' ||
                              value.front() == '\r' || value.front() == '\n')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                              value.back() == '\r' || value.back() == '\n')) {
        value.remove_suffix(1);
    }
    return value;
}

inline int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/// Canonicalises #rgb / #rrggbb (case-insensitive, surrounding whitespace
/// ignored) to lowercase #rrggbb. Returns an empty string when invalid.
inline std::string normalize_hex(std::string_view hex) {
    hex = trim(hex);
    if (hex.empty() || hex.front() != '#') return {};
    hex.remove_prefix(1);
    if (hex.size() != 3 && hex.size() != 6) return {};
    for (char c : hex) {
        if (hex_digit(c) < 0) return {};
    }
    std::string out = "#";
    if (hex.size() == 3) {
        for (char c : hex) {
            const char lo = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            out.push_back(lo);
            out.push_back(lo);
        }
        return out;
    }
    out.reserve(7);
    for (char c : hex) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

inline bool is_valid_hex(std::string_view hex) { return !normalize_hex(hex).empty(); }

inline bool hex_to_rgb(std::string_view hex, Rgb& out) {
    const std::string norm = normalize_hex(hex);
    if (norm.empty()) return false;
    const auto byte = [&](size_t i) {
        return (hex_digit(norm[i]) * 16 + hex_digit(norm[i + 1])) / 255.0;
    };
    out.r = byte(1);
    out.g = byte(3);
    out.b = byte(5);
    return true;
}

inline std::string rgb_to_hex(const Rgb& c) {
    char buf[8];
    const auto channel = [](double v) {
        return static_cast<int>(std::lround(std::clamp(v, 0.0, 1.0) * 255.0));
    };
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", channel(c.r), channel(c.g),
                  channel(c.b));
    return std::string(buf);
}

/// Normalises a hue in degrees. 360 is kept as the right-hand end stop of the
/// hue slider; other out-of-range values wrap into [0, 360).
inline double normalize_hue(double h) {
    if (!std::isfinite(h)) return 0.0;
    if (h >= 360.0 && h < 360.000001) return 360.0;
    h = std::fmod(h, 360.0);
    if (h < 0.0) h += 360.0;
    if (h >= 360.0) return 0.0;
    return h;
}

inline bool hex_to_hsv(std::string_view hex, Hsv& out) {
    Rgb rgb;
    if (!hex_to_rgb(hex, rgb)) return false;
    const double max = std::max({rgb.r, rgb.g, rgb.b});
    const double min = std::min({rgb.r, rgb.g, rgb.b});
    const double delta = max - min;
    if (delta == 0) {
        out.h = 0;
    } else if (max == rgb.r) {
        out.h = normalize_hue(60.0 * ((rgb.g - rgb.b) / delta));
    } else if (max == rgb.g) {
        out.h = normalize_hue(60.0 * ((rgb.b - rgb.r) / delta) + 120.0);
    } else {
        out.h = normalize_hue(60.0 * ((rgb.r - rgb.g) / delta) + 240.0);
    }
    out.s = (max == 0.0) ? 0.0 : delta / max;
    out.v = max;
    return true;
}

inline std::string hsv_to_hex(const Hsv& in) {
    const double h = normalize_hue(in.h);
    const double s = std::clamp(in.s, 0.0, 1.0);
    const double v = std::clamp(in.v, 0.0, 1.0);
    const double hh = (h >= 360.0 ? 0.0 : h) / 60.0;
    const double c = v * s;
    const double x = c * (1.0 - std::fabs(std::fmod(hh, 2.0) - 1.0));
    const double m = v - c;
    double r1 = 0.0, g1 = 0.0, b1 = 0.0;
    if (hh >= 0.0 && hh < 1.0) { r1 = c; g1 = x; b1 = 0.0; }
    else if (hh >= 1.0 && hh < 2.0) { r1 = x; g1 = c; b1 = 0.0; }
    else if (hh >= 2.0 && hh < 3.0) { r1 = 0.0; g1 = c; b1 = x; }
    else if (hh >= 3.0 && hh < 4.0) { r1 = 0.0; g1 = x; b1 = c; }
    else if (hh >= 4.0 && hh < 5.0) { r1 = x; g1 = 0.0; b1 = c; }
    else { r1 = c; g1 = 0.0; b1 = x; }
    return rgb_to_hex(Rgb{r1 + m, g1 + m, b1 + m});
}

// ── Colour resolution (hex / theme tokens) ─────────────────────────────────

/// Parses #rgb, #rrggbb or #rrggbbaa into a Color. Unlike normalize_hex this
/// is for paint/style strings and keeps the alpha byte.
bool parse_hex_rgba(std::string_view text, Color& out);

/// Resolves a style colour: empty/invalid -> fallback, "transparent"/"none"
/// -> transparent, #rgb/#rrggbb/#rrggbbaa -> hex, or a Theme token (bg,
/// surface, surface_alt, fg, fg_muted, border, primary, primary_fg, danger,
/// success).
Color resolve_color(std::string_view text, Color fallback);

// ── Default preset palette ──────────────────────────────────────────────────

/// Neutral, warm and olive swatches; no Discord/Tailwind blue defaults.
inline std::vector<std::string> default_presets() {
    return {
        "#ffffff", "#e7e5e4", "#a8a29e", "#57534e", "#1c1917", "#000000",
        "#f5ebe0", "#d4b499", "#8c6a4f", "#d9c9a3", "#8a9a6b", "#4f5d3a"
    };
}

/// Parses a comma-separated manifest list (e.g. "#fff,#000"). Invalid tokens
/// are skipped; order is preserved.
inline std::vector<std::string> parse_presets_csv(std::string_view csv) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= csv.size()) {
        const size_t comma = csv.find(',', start);
        const std::string_view part =
            comma == std::string_view::npos ? csv.substr(start) : csv.substr(start, comma - start);
        const std::string norm = normalize_hex(part);
        if (!norm.empty()) out.push_back(norm);
        if (comma == std::string_view::npos) break;
        start = comma + 1;
    }
    return out;
}

/// Validates/normalises custom presets and falls back to default_presets()
/// when the resulting list is empty.
inline std::vector<std::string> resolve_presets(const std::vector<std::string>& custom) {
    std::vector<std::string> out;
    out.reserve(custom.size());
    for (const std::string& item : custom) {
        const std::string norm = normalize_hex(item);
        if (!norm.empty()) out.push_back(norm);
    }
    if (out.empty()) return default_presets();
    return out;
}

// ── Resolved style (Theme + compact + explicit overrides) ──────────────────

/// Resolved extended PartStyle for one part. Corner overrides keep -1 for
/// "inherit"; \c radius is the materialised Radius4 (uniform + overrides).
/// \c has_shadow is true for base parts (even when \c shadows.count == 0,
/// meaning explicitly no shadow) and for preset_hover/active only when they
/// actually override the copied base shadow.
struct ResolvedPartStyle {
    CornerRadii corners{};
    Radius4 radius{};
    bool has_shadow = false;
    ShadowStack shadows{};
    BorderGradient border_gradient{};
    bool has_beam = false;
    BorderBeam beam{};
    Gradient background_gradient{};
    bool has_opacity = false;
    float opacity = 1.0f;
    bool has_clip_path = false;
    ClipPath clip_path{};
};

/// Every ColorPickerStyle field resolved to concrete paint/layout values.
struct ResolvedStyle {
    Color panel_background{};
    Color panel_border_color{};
    float panel_border_width = 1.0f;
    float panel_radius = 0.0f;
    float panel_padding = 0.0f;
    float panel_gap = 0.0f;
    bool panel_shadow = true;

    Color gradient_thumb_color{};
    Color gradient_thumb_border_color{};
    float gradient_height = 0.0f;
    float gradient_radius = 0.0f;
    float gradient_thumb_size = 0.0f;
    float gradient_thumb_border_width = 0.0f;
    float gradient_thumb_radius = 0.0f;
    bool gradient_thumb_shadow = true;

    Color hue_track_background{};
    Color hue_track_border_color{};
    Color hue_thumb_color{};
    Color hue_thumb_border_color{};
    float hue_height = 0.0f;
    float hue_track_height = 0.0f;
    float hue_track_radius = 0.0f;
    float hue_track_border_width = 0.0f;
    float hue_thumb_width = 0.0f;
    float hue_thumb_height = 0.0f;
    float hue_thumb_border_width = 0.0f;
    float hue_thumb_radius = 0.0f;
    bool hue_thumb_shadow = true;

    Color alpha_track_background{};
    Color alpha_track_border_color{};
    Color alpha_checker_color_a{};
    Color alpha_checker_color_b{};
    Color alpha_thumb_color{};
    Color alpha_thumb_border_color{};
    float alpha_height = 0.0f;
    float alpha_track_height = 0.0f;
    float alpha_track_radius = 0.0f;
    float alpha_track_border_width = 0.0f;
    float alpha_thumb_width = 0.0f;
    float alpha_thumb_height = 0.0f;
    float alpha_thumb_border_width = 0.0f;
    float alpha_thumb_radius = 0.0f;
    bool alpha_thumb_shadow = true;

    Color input_background{};
    Color input_border_color{};
    Color input_text_color{};
    Color input_prefix_color{};
    Color copy_icon_color{};
    Color copy_background{};
    Color copy_hover_background{};
    float input_height = 0.0f;
    float input_padding_x = 0.0f;
    float input_gap = 0.0f;
    float input_radius = 0.0f;
    float input_border_width = 0.0f;
    float input_font_size = 0.0f;
    float copy_icon_size = 0.0f;
    float copy_radius = 0.0f;
    float copy_button_size = 0.0f;

    Color preset_border_color{};
    Color preset_active_border_color{};
    Color preset_hover_border_color{};
    float preset_swatch_size = 0.0f;
    float preset_swatch_radius = 0.0f;
    float preset_gap = 0.0f;
    float preset_border_width = 0.0f;
    float preset_active_border_width = 0.0f;
    int preset_columns = 0;

    Color preview_border_color{};
    float preview_height = 0.0f;
    float preview_radius = 0.0f;
    float preview_border_width = 0.0f;

    Color gradient_border_color{};
    float gradient_border_width = 0.0f;
    Color copy_border_color{};
    float copy_border_width = 0.0f;

    // Extended per-part styling (corners, shadow stacks, border gradients,
    // beams, background gradients, opacity, clip-path).
    ResolvedPartStyle panel{};
    ResolvedPartStyle preview{};
    ResolvedPartStyle gradient_field{};
    ResolvedPartStyle gradient_thumb{};
    ResolvedPartStyle hue_track{};
    ResolvedPartStyle hue_thumb{};
    ResolvedPartStyle alpha_track{};
    ResolvedPartStyle alpha_thumb{};
    ResolvedPartStyle input{};
    ResolvedPartStyle copy{};
    ResolvedPartStyle preset{};
    ResolvedPartStyle preset_hover{};
    ResolvedPartStyle preset_active{};
};

/// Resolves every style field against the active Theme and compact preset.
/// Explicit values always win over compact-derived defaults.
ResolvedStyle resolve_style(const ColorPickerStyle& style, const Theme& theme, bool compact);

} // namespace bamboo::colorpicker::logic
