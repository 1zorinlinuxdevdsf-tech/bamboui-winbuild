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
#include <bamboo/ui/style.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bamboo::colorpicker {

/// Shadow preset fallback for a part when no explicit ShadowLayer stack/layer
/// is supplied. \c Inherit keeps the legacy boolean behaviour documented per
/// part (panel_shadow, gradient_thumb_shadow, hue_thumb_shadow,
/// alpha_thumb_shadow); other parts have no legacy shadow. \c Off removes it.
enum class ShadowPreset : uint8_t { Inherit, Off, Sm, Md, Lg };

/// Per-corner radius overrides for one picker part. Negative values (default)
/// inherit the part's uniform radius field (for example panel_radius or
/// gradient_thumb_radius); 0 is a literal square corner.
struct CornerRadii {
    float tl = -1.0f;
    float tr = -1.0f;
    float br = -1.0f;
    float bl = -1.0f;
};

/// One stop of a theme-token aware gradient used by PartStyle. \c color is a
/// hex string (#rgb/#rrggbb/#rrggbbaa), a theme token (see ColorPickerStyle)
/// or "transparent"/"none". Empty or invalid stops are skipped. \c position
/// in 0..1; negative = evenly spaced automatically (endpoints 0 and 1).
struct GradientStopStyle {
    std::string color{};
    float position = -1.0f;
};

/// Reusable 2..4 stop linear gradient paint description (border or
/// background). Empty stops means "disabled / inherit base paint". The angle
/// matches BamboUI Style: 0 = left to right, 90 = top to bottom.
struct GradientStyle {
    std::vector<GradientStopStyle> stops{};
    float angle = 0.0f;

    [[nodiscard]] bool empty() const { return stops.empty(); }
};

/// Convenience stop factory for GradientStyle.
inline GradientStopStyle gradient_stop(std::string color, float position = -1.0f) {
    return GradientStopStyle{std::move(color), position};
}

/// Convenience factories for 2, 3 or 4 linear gradient stops. Stops use
/// automatic positions (0/1 for two, 0/0.5/1 for three, 0/1/3/2/3/1 for four)
/// unless you add explicit GradientStopStyle positions to GradientStyle::stops.
inline GradientStyle make_gradient(std::string from, std::string to, float angle = 0.0f) {
    GradientStyle g;
    g.angle = angle;
    g.stops.push_back(gradient_stop(std::move(from)));
    g.stops.push_back(gradient_stop(std::move(to)));
    return g;
}

inline GradientStyle make_gradient(std::string from, std::string mid, std::string to,
                                   float angle = 0.0f) {
    GradientStyle g;
    g.angle = angle;
    g.stops.push_back(gradient_stop(std::move(from)));
    g.stops.push_back(gradient_stop(std::move(mid)));
    g.stops.push_back(gradient_stop(std::move(to)));
    return g;
}

inline GradientStyle make_gradient(std::string s0, std::string s1, std::string s2,
                                   std::string s3, float angle = 0.0f) {
    GradientStyle g;
    g.angle = angle;
    g.stops.push_back(gradient_stop(std::move(s0)));
    g.stops.push_back(gradient_stop(std::move(s1)));
    g.stops.push_back(gradient_stop(std::move(s2)));
    g.stops.push_back(gradient_stop(std::move(s3)));
    return g;
}

/// Extended BamboUI Style capabilities shared by every picker part. All
/// fields are opt-in and layer on top of the flat legacy ColorPickerStyle
/// fields, so existing styles keep their exact behaviour.
///
/// Shadow precedence (highest first):
///   1. shadow_layers (engaged optional; empty vector = explicitly no shadow)
///   2. shadow (single ShadowLayer convenience)
///   3. shadow_preset != Inherit
///   4. legacy boolean (panel_shadow / *_thumb_shadow); Off/none if absent
///
/// Border precedence: border_gradient (when enabled) is painted instead of
/// the flat border colour; border_beam adds an animated conic ring + glow on
/// top. BamboUI has no CSS outline property; use border_gradient/border_beam
/// for an outline-like ring.
struct PartStyle {
    CornerRadii corners{};

    /// Full layer stack (far to near, up to kMaxShadowLayers = 4). Engaged
    /// optional overrides shadow/shadow_preset and the legacy boolean.
    std::optional<std::vector<ShadowLayer>> shadow_layers{};

    /// Single custom layer convenience (dx/dy/blur/spread/color). Used when
    /// shadow_layers is not engaged. Transparent Color = theme shadow color.
    std::optional<ShadowLayer> shadow{};

    ShadowPreset shadow_preset = ShadowPreset::Inherit;

    /// Theme-token aware border gradient (2..4 valid stops). Empty disables.
    GradientStyle border_gradient{};

    /// Animated conic border ring + glow; engaged optional applies
    /// Element::border_beam (BorderBeam fields: width, glow, speed, from/to...).
    std::optional<BorderBeam> beam{};

    /// Linear background gradient replacing the solid part background.
    GradientStyle background_gradient{};

    /// Part opacity (0..1); unset keeps the base/default opacity. The panel
    /// also multiplies disabled dimming (x0.55) when disabled is true.
    std::optional<float> opacity{};

    /// Arbitrary Style::clip_path (inset/circle/ellipse/polygon). Unset = none.
    std::optional<ClipPath> clip_path{};
};

/// Appearance overrides for every part of the colour picker.
///
/// Sentinel rules:
/// - Empty colour strings ("") defer to a Theme token (documented per field in
///   ColorPickerLogic / the component docs). Hex strings (#rgb/#rrggbb/
///   #rrggbbaa) and theme tokens (bg, surface, surface_alt, fg, fg_muted,
///   border, primary, primary_fg, danger, success) are accepted. Invalid
///   strings fall back to the same theme default.
/// - Numeric sizes/radii/widths default to -1 = derive from the compact flag
///   and/or the theme (exact resolved values live in logic::resolve_style).
///   0 is a literal zero (for example border width 0 removes a border).
/// - preset_columns defaults to 0 = auto-fill; positive values request an
///   explicit number of grid columns.
struct ColorPickerStyle {
    // ── Panel ──────────────────────────────────────────────────────────────
    std::string panel_background{};     // "" -> theme.surface
    std::string panel_border_color{};   // "" -> theme.border
    float panel_border_width = -1.0f;   // <0 -> 1
    float panel_radius = -1.0f;         // <0 -> compact ? radius_sm : radius_md
    float panel_padding = -1.0f;        // <0 -> compact ? 8 : 14
    float panel_gap = -1.0f;            // <0 -> compact ? 5 : 11
    bool panel_shadow = true;           // false removes the panel shadow

    // ── Saturation / value gradient field ──────────────────────────────────
    std::string gradient_thumb_color{};         // "" -> theme.fg
    std::string gradient_thumb_border_color{};  // "" -> theme.surface
    float gradient_height = -1.0f;              // <0 -> compact ? 64 : 150
    float gradient_radius = -1.0f;              // <0 -> compact ? 6 : 10
    float gradient_thumb_size = -1.0f;          // <0 -> compact ? 11 : 13
    float gradient_thumb_border_width = -1.0f;  // <0 -> 2
    float gradient_thumb_radius = -1.0f;        // <0 -> thumb_size / 2
    bool gradient_thumb_shadow = true;

    // ── Hue slider ─────────────────────────────────────────────────────────
    std::string hue_track_background{};   // "" -> theme.surface_alt
    std::string hue_track_border_color{}; // "" -> theme.border
    std::string hue_thumb_color{};        // "" -> theme.fg
    std::string hue_thumb_border_color{}; // "" -> theme.surface
    float hue_height = -1.0f;             // <0 -> compact ? 14 : 20 (lane height)
    float hue_track_height = -1.0f;       // <0 -> compact ? 10 : 14
    float hue_track_radius = -1.0f;       // <0 -> hue_track_height / 2
    float hue_track_border_width = -1.0f; // <0 -> 1
    float hue_thumb_width = -1.0f;        // <0 -> compact ? 6 : 8
    float hue_thumb_height = -1.0f;       // <0 -> hue_height
    float hue_thumb_border_width = -1.0f; // <0 -> 1
    float hue_thumb_radius = -1.0f;       // <0 -> min(width, height) / 2
    bool hue_thumb_shadow = true;

    // ── Alpha slider ───────────────────────────────────────────────────────
    std::string alpha_track_background{};   // "" -> theme.surface_alt
    std::string alpha_track_border_color{}; // "" -> theme.border
    std::string alpha_checker_color_a{};    // "" -> theme.surface
    std::string alpha_checker_color_b{};    // "" -> theme.surface_alt
    std::string alpha_thumb_color{};        // "" -> theme.fg
    std::string alpha_thumb_border_color{}; // "" -> theme.surface
    float alpha_height = -1.0f;             // <0 -> compact ? 14 : 20 (lane height)
    float alpha_track_height = -1.0f;       // <0 -> compact ? 10 : 14
    float alpha_track_radius = -1.0f;       // <0 -> alpha_track_height / 2
    float alpha_track_border_width = -1.0f; // <0 -> 1
    float alpha_thumb_width = -1.0f;        // <0 -> compact ? 6 : 8
    float alpha_thumb_height = -1.0f;       // <0 -> alpha_height
    float alpha_thumb_border_width = -1.0f; // <0 -> 1
    float alpha_thumb_radius = -1.0f;       // <0 -> min(width, height) / 2
    bool alpha_thumb_shadow = true;

    // ── Hex input row + copy button ────────────────────────────────────────
    std::string input_background{};         // "" -> theme.surface_alt
    std::string input_border_color{};       // "" -> theme.border
    std::string input_text_color{};         // "" -> theme.fg
    std::string input_prefix_color{};       // "" -> theme.fg_muted ('#', muted text)
    std::string copy_icon_color{};          // "" -> theme.fg_muted
    std::string copy_background{};          // "" -> transparent
    std::string copy_hover_background{};    // "" -> theme.surface_alt
    float input_height = -1.0f;             // <0 -> compact ? 26 : 40
    float input_padding_x = -1.0f;          // <0 -> compact ? 8 : 10
    float input_gap = -1.0f;                // <0 -> compact ? 6 : 8
    float input_radius = -1.0f;             // <0 -> compact ? 6 : 9
    float input_border_width = -1.0f;       // <0 -> compact ? 1 : 1.5
    float input_font_size = -1.0f;          // <0 -> compact ? 11 : 13
    float copy_icon_size = -1.0f;           // <0 -> compact ? 14 : 18
    float copy_radius = -1.0f;              // <0 -> theme.radius_xs
    float copy_button_size = -1.0f;         // <0 -> compact ? 24 : 28

    // ── Presets ────────────────────────────────────────────────────────────
    std::string preset_border_color{};        // "" -> theme.border
    std::string preset_active_border_color{}; // "" -> theme.primary
    std::string preset_hover_border_color{};  // "" -> theme.fg_muted
    float preset_swatch_size = -1.0f;         // <0 -> compact ? 20 : 26 (height/min width)
    float preset_swatch_radius = -1.0f;       // <0 -> compact ? 5 : 8
    float preset_gap = -1.0f;                 // <0 -> compact ? 5 : 8
    float preset_border_width = -1.0f;        // <0 -> 1
    float preset_active_border_width = -1.0f; // <0 -> 2
    int preset_columns = 0;                   // 0 = auto-fill; >0 explicit columns

    // ── Preview strip (only shown with show_preview) ───────────────────────
    std::string preview_border_color{}; // "" -> theme.border
    float preview_height = -1.0f;       // <0 -> compact ? 24 : 36
    float preview_radius = -1.0f;       // <0 -> compact ? 6 : 9
    float preview_border_width = -1.0f; // <0 -> 1

    // ── Solid borders for parts that previously had none ───────────────────
    std::string gradient_border_color{};  // field border; "" -> theme.border
    float gradient_border_width = -1.0f;  // <0 -> 0 (1 when a field border_gradient is set)
    std::string copy_border_color{};      // "" -> theme.border
    float copy_border_width = -1.0f;      // <0 -> 0 (1 when a copy border_gradient is set)

    // ── Extended per-part styling ──────────────────────────────────────────
    // Each PartStyle adds per-corner radii, arbitrary ShadowLayer stacks /
    // single layer / preset fallback, border gradients, BorderBeam, background
    // gradients, opacity and ClipPath on top of the flat fields above.
    // gradient_field styles the saturation/value field node (key ".field");
    // gradient_thumb its thumb (key ".field_thumb"). preset_hover/preset_active
    // layer on top of preset for inactive hovered / active preset swatches.
    PartStyle panel{};
    PartStyle preview{};
    PartStyle gradient_field{};
    PartStyle gradient_thumb{};
    PartStyle hue_track{};
    PartStyle hue_thumb{};
    PartStyle alpha_track{};
    PartStyle alpha_thumb{};
    PartStyle input{};
    PartStyle copy{};
    PartStyle preset{};
    PartStyle preset_hover{};
    PartStyle preset_active{};
};

/// Encapsulates the data the colour-picker component understands.
struct ColorPickerProps {
    // ── Backwards-compatible original fields ───────────────────────────────
    std::string value = "#808080"; // current hex "#RRGGBB" / "#RGB" (initial or controlled-ish)
    int width = 280;               // control width in logical pixels
    bool show_alpha = false;       // show alpha channel slider
    bool show_presets = true;      // show preset colour swatches
    bool compact = false;          // tighter padding/fields; explicit style wins
    double alpha = 1.0;            // initial alpha (0..1) when state has none
    std::string state_key{};       // host state key; empty -> "colorpicker"

    // ── Visibility / behaviour toggles ─────────────────────────────────────
    bool show_gradient = true;     // saturation/value gradient canvas
    bool show_hue_slider = true;   // hue ramp slider
    bool show_hex = true;          // hex input row (including '#' prefix)
    bool show_copy = true;         // copy-to-clipboard button
    bool show_preview = false;     // optional current-colour preview strip
    bool disabled = false;         // disables pointer editing and dims the panel

    // ── Custom presets (empty = built-in neutral palette) ──────────────────
    std::vector<std::string> presets{};

    // ── Appearance overrides ───────────────────────────────────────────────
    ColorPickerStyle style{};
};

} // namespace bamboo::colorpicker
