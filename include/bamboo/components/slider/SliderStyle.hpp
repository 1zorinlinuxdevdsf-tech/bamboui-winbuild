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
#include <bamboo/ui/clip_path.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/style.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::slider {

/// Shadow preset fallback for a part when no explicit ShadowLayer stack/layer
/// is supplied. \c Inherit keeps any default (sliders have none by default);
/// \c Off explicitly removes a shadow; Sm/Md/Lg use Theme shadow tokens.
enum class ShadowPreset : uint8_t { Inherit, Off, Sm, Md, Lg };

/// Per-corner radius overrides for one slider part. Negative values (default)
/// inherit the part's uniform radius field; 0 is a literal square corner.
struct CornerRadii {
    float tl = -1.0f;
    float tr = -1.0f;
    float br = -1.0f;
    float bl = -1.0f;
};

/// One stop of a theme-token aware gradient used by PartPaint. \c color is a
/// hex string (#rgb/#rrggbb/#rrggbbaa), a theme token (bg, surface,
/// surface_alt, fg, fg_muted, border, primary, primary_fg, danger, success) or
/// "transparent"/"none". Empty or invalid stops are skipped. \c position is
/// 0..1; negative means evenly spaced automatically.
struct GradientStopStyle {
    std::string color{};
    float position = -1.0f;
};

/// Reusable 2..4 stop linear gradient paint description. Empty stops means
/// disabled / inherit base paint. Angle matches BamboUI Style: 0 = left to
/// right, 90 = top to bottom.
struct GradientStyle {
    std::vector<GradientStopStyle> stops{};
    float angle = 0.0f;

    [[nodiscard]] bool empty() const { return stops.empty(); }
};

inline GradientStopStyle gradient_stop(std::string color, float position = -1.0f) {
    return GradientStopStyle{std::move(color), position};
}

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

/// Paint description shared by a part's base style and each interaction state.
/// - Empty colour strings mean "inherit" for state paints and "theme default"
///   for base paints.
/// - Numeric sentinels: border_width < 0 = inherit/default; radius < 0 =
///   inherit/default. corners.tl/tr/br/bl < 0 inherit the materialised radius.
/// Shadow precedence: shadow_layers (engaged optional; empty vector = no
/// shadow) > shadow (single ShadowLayer) > shadow_preset != Inherit > default
/// (none for slider parts). Border gradient (valid >= 2 stops) paints instead
/// of the solid border colour. beam sets Style::effect.kind = BorderBeam.
/// background_gradient replaces the solid background when valid. opacity
/// clamps to 0..1. clip_path assigns Style::clip_path.
struct PartPaint {
    std::string background{};
    std::string border_color{};
    std::string text_color{};
    float border_width = -1.0f;
    float radius = -1.0f;
    CornerRadii corners{};

    std::optional<std::vector<ShadowLayer>> shadow_layers{};
    std::optional<ShadowLayer> shadow{};
    ShadowPreset shadow_preset = ShadowPreset::Inherit;

    GradientStyle border_gradient{};
    GradientStyle background_gradient{};
    std::optional<BorderBeam> beam{};
    std::optional<float> opacity{};
    std::optional<ClipPath> clip_path{};
};

/// A slider part plus its interaction overrides. States layer on top of the
/// base paint only for fields explicitly set in that state. Slider precedence:
/// disabled > press > focus (while building) and hover is supplied separately
/// as BamboUI hover_style (press layers above hover when both are active).
struct PartStyle : PartPaint {
    PartPaint hover{};
    PartPaint press{};
    PartPaint disabled{};
    PartPaint focus{};
};

/// Theme-derived appearance overrides for every part of the slider. All colour
/// strings empty = theme token default (listed on each field). Numeric size
/// fields use -1 sentinel = compact/theme/prop-derived default. Flat fields
/// layer below the nested PartStyle fields, so PartStyle always wins.
struct SliderStyle {
    // ── Geometry / text defaults ───────────────────────────────────────────
    float track_border_width = -1.0f;  // <0 -> 0 (1 when track border_gradient set)
    float fill_border_width = -1.0f;   // <0 -> 0 (1 when fill border_gradient set)
    float thumb_border_width = -1.0f;  // <0 -> 1
    float track_radius = -1.0f;        // <0 -> shape-derived
    float fill_radius = -1.0f;         // <0 -> track radius
    float thumb_radius = -1.0f;        // <0 -> shape-derived

    float focus_ring_width = -1.0f;    // <0 -> compact ? 1.5 : 2
    float focus_ring_offset = -1.0f;   // <0 -> compact ? 2 : 3
    float focus_ring_radius = -1.0f;   // <0 -> thumb radius + offset

    float tick_thickness = -1.0f;      // <0 -> compact ? 1.5 : 2
    float tick_length = -1.0f;         // <0 -> compact ? 4 : 6
    float tick_gap = -1.0f;            // <0 -> compact ? 2 : 3
    float tick_label_font_size = -1.0f;// <0 -> compact ? 9 : 11
    float tick_label_gap = -1.0f;      // <0 -> compact ? 2 : 3

    float label_font_size = -1.0f;     // <0 -> compact ? 11 : 13
    float label_gap = -1.0f;           // <0 -> compact ? 3 : 4
    float description_font_size = -1.0f; // <0 -> compact ? 10 : 11
    float description_gap = -1.0f;     // <0 -> compact ? 2 : 3

    float value_font_size = -1.0f;     // <0 -> compact ? 11 : 12
    float value_gap = -1.0f;           // <0 -> compact ? 6 : 8

    float bubble_font_size = -1.0f;    // <0 -> compact ? 10 : 12
    float bubble_padding_x = -1.0f;    // <0 -> compact ? 6 : 8
    float bubble_padding_y = -1.0f;    // <0 -> compact ? 3 : 4
    float bubble_border_width = -1.0f; // <0 -> 1
    float bubble_radius = -1.0f;       // <0 -> theme.radius_xs
    float bubble_gap = -1.0f;          // <0 -> compact ? 4 : 6

    float disabled_opacity = -1.0f;    // <0 -> 0.55

    // ── Flat colours (theme token or hex; "" = theme default) ──────────────
    std::string track_background{};        // "" -> theme.surface_alt
    std::string track_border_color{};      // "" -> theme.border
    std::string fill_background{};         // "" -> theme.primary
    std::string fill_border_color{};       // "" -> transparent
    std::string thumb_background{};        // "" -> theme.fg
    std::string thumb_border_color{};      // "" -> theme.border
    std::string thumb_hover_background{};  // "" -> inherit base
    std::string thumb_hover_border_color{};// "" -> theme.primary
    std::string thumb_press_background{};  // "" -> theme.primary
    std::string thumb_press_border_color{};// "" -> theme.primary
    std::string focus_ring_border_color{}; // "" -> theme.primary
    std::string tick_color{};              // "" -> theme.fg_muted
    std::string tick_label_color{};        // "" -> theme.fg_muted
    std::string label_color{};             // "" -> theme.fg
    std::string description_color{};       // "" -> theme.fg_muted
    std::string value_color{};             // "" -> theme.fg
    std::string bubble_background{};       // "" -> theme.surface
    std::string bubble_border_color{};     // "" -> theme.border
    std::string bubble_text_color{};       // "" -> theme.fg

    // ── Extended per-part styling (typed + manifest where simple) ──────────
    PartStyle root{};
    PartStyle track{};
    PartStyle fill{};
    PartStyle thumb{};
    PartStyle thumb_upper{};
    PartStyle ticks{};
    PartStyle tick_labels{};
    PartStyle label{};
    PartStyle description{};
    PartStyle value{};
    PartStyle bubble{};
    PartStyle focus_ring{};
};

} // namespace bamboo::slider
