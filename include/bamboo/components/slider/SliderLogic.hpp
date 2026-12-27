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
#include <bamboo/components/slider/SliderTypes.hpp>
#include <bamboo/ui/color.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace bamboo {
struct Theme;
}

namespace bamboo::slider::logic {

/// Resolved pair for range mode (always ordered lower <= upper).
struct SliderRange {
    float lower = 0.0f;
    float upper = 0.0f;
};

// ── Values, geometry mapping and formatting ─────────────────────────────────

SliderProps resolve(SliderProps props);
float fraction(const SliderProps& props);
float value_at(const SliderProps& props, float normalized_x);

float clamp_value(const SliderProps& props, float value);
float snap_value(const SliderProps& props, float value);
float fraction_of(const SliderProps& props, float value);
float step_value(const SliderProps& props, float current, int steps);

/// Axis fraction [0,1] from left (horizontal) or top (vertical) of the full
/// control box where a value's thumb centre sits. Includes thumb-end inset and
/// inverted/rtl direction.
float visual_fraction(const SliderProps& props, float value);
/// Pointer mapping: core normalized input (x left-right or 1-y bottom-up) to a
/// value fraction [0,1] in min..max space, accounting for thumb inset and
/// inverted/rtl direction. No step snapping.
float pointer_fraction(const SliderProps& props, float normalized_input);
float pointer_value(const SliderProps& props, float normalized_input);

SliderRange range_of(const SliderProps& props);
SliderRange normalize_range(const SliderProps& props, float lower, float upper);
SliderRange set_range_lower(const SliderProps& props, SliderRange current,
                            float requested);
SliderRange set_range_upper(const SliderProps& props, SliderRange current,
                            float requested);

float reset_value(const SliderProps& props);
SliderRange reset_range(const SliderProps& props);

int value_decimals(const SliderProps& props);
std::string format_value(const SliderProps& props, float value);
std::string format_tick_label(const SliderProps& props, const SliderTick& tick);
std::vector<SliderTick> parse_ticks_csv(std::string_view csv);
std::vector<SliderTick> resolve_ticks(const SliderProps& props);

// ── Style resolution (theme tokens + compact + flat + PartStyle) ───────────

/// Materialised paint for one part or state. State overrides only set flags
/// for fields explicitly provided; base paints set every relevant flag.
struct ResolvedPaint {
    bool has_background = false;
    Color background{};
    bool has_border_color = false;
    Color border_color{};
    bool has_text_color = false;
    Color text_color{};
    bool has_border_width = false;
    float border_width = 0.0f;
    bool has_radius = false;
    Radius4 radius{};
    bool has_shadow = false;
    ShadowStack shadows{};
    bool has_border_gradient = false;
    BorderGradient border_gradient{};
    bool has_background_gradient = false;
    Gradient background_gradient{};
    bool has_beam = false;
    BorderBeam beam{};
    bool has_opacity = false;
    float opacity = 1.0f;
    bool has_clip_path = false;
    ClipPath clip_path{};

    [[nodiscard]] bool any() const {
        return has_background || has_border_color || has_text_color ||
               has_border_width || has_radius || has_shadow ||
               has_border_gradient || has_background_gradient || has_beam ||
               has_opacity || has_clip_path;
    }
    /// Layer another resolved paint on top of this one (explicit flags win).
    void overlay(const ResolvedPaint& other);
};

struct ResolvedPartStyle {
    ResolvedPaint base{};
    ResolvedPaint hover{};
    ResolvedPaint press{};
    ResolvedPaint disabled{};
    ResolvedPaint focus{};
};

struct ResolvedStyle {
    float disabled_opacity = 0.55f;
    float label_font_size = 13.0f;
    float label_gap = 4.0f;
    float description_font_size = 11.0f;
    float description_gap = 3.0f;
    float value_font_size = 12.0f;
    float value_gap = 8.0f;
    float tick_thickness = 2.0f;
    float tick_length = 6.0f;
    float tick_gap = 3.0f;
    float tick_label_font_size = 11.0f;
    float tick_label_gap = 3.0f;
    float bubble_font_size = 12.0f;
    float bubble_padding_x = 8.0f;
    float bubble_padding_y = 4.0f;
    float bubble_border_width = 1.0f;
    float bubble_radius = 5.0f;
    float bubble_gap = 6.0f;
    float focus_ring_offset = 3.0f;
    float focus_ring_width = 2.0f;

    ResolvedPartStyle root{};
    ResolvedPartStyle track{};
    ResolvedPartStyle fill{};
    ResolvedPartStyle thumb{};
    ResolvedPartStyle thumb_upper{};
    ResolvedPartStyle ticks{};
    ResolvedPartStyle tick_labels{};
    ResolvedPartStyle label{};
    ResolvedPartStyle description{};
    ResolvedPartStyle value{};
    ResolvedPartStyle bubble{};
    ResolvedPartStyle focus_ring{};
};

/// Resolves a colour string against a Theme: empty/invalid -> fallback,
/// "transparent"/"none" -> transparent, #rgb/#rrggbb/#rrggbbaa -> hex, or a
/// theme token (bg, surface, surface_alt, fg, fg_muted, border, primary,
/// primary_fg, danger, success, editor_bg).
Color resolve_color(std::string_view text, Color fallback);
Color resolve_color(std::string_view text, Color fallback, const Theme& theme);
bool parse_hex_rgba(std::string_view text, Color& out);

/// Resolves the full SliderStyle against the active theme and compact flag.
/// track_height/thumb_size/shape/cube_radius supply the shape-derived radius
/// defaults (matching the resolved SliderProps passed to build()).
ResolvedStyle resolve_style(const SliderStyle& style, const Theme& theme, bool compact,
                            float track_height = 4.0f, float thumb_size = 16.0f,
                            SliderShape shape = SliderShape::Oval,
                            float cube_radius = -1.0f);

} // namespace bamboo::slider::logic
