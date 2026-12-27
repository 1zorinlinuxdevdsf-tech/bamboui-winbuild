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
#include <bamboo/components/slider/SliderStyle.hpp>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace bamboo::slider {

enum class SliderShape {
    Oval, // fully rounded track and thumb (default)
    Cube, // rectangular track and thumb; radius controls their corners
};

enum class SliderOrientation {
    Horizontal,
    Vertical,
};

/// One custom tick/mark on the slider. Set \c value in the slider's range and
/// an optional label; labels are drawn when non-empty (or all ticks get
/// formatted labels with SliderProps::show_tick_labels).
struct SliderTick {
    float value = 0.0f;
    std::string label{};

    SliderTick() = default;
    explicit SliderTick(float v) : value(v) {}
    SliderTick(float v, std::string text) : value(v), label(std::move(text)) {}
};

/// Range control. The typed API accepts on_change (single) or on_range_change
/// (range mode); the registry/Props path persists values in Ui::state() under
/// state_key. For a vertical slider `width` is the control thickness and
/// `height` is the travel length.
///
/// Backwards compatibility: the original fields (value..orientation) keep
/// their names, defaults and single-slider semantics. New fields are additive.
struct SliderProps {
    float value = 0.0f;
    float min = 0.0f;
    float max = 100.0f;
    // 0 makes the slider continuous; otherwise values snap to this increment.
    float step = 1.0f;

    // Width of the whole control, including the track and thumb travel.
    float width = 240.0f;
    float height = 28.0f;
    float track_height = 4.0f;
    float thumb_size = 16.0f;

    SliderShape shape = SliderShape::Oval;
    // Corner radius used by SliderShape::Cube. Ignored by the oval shape.
    // < 0 asks the theme for radius_xs.
    float radius = -1.0f;

    bool disabled = false;
    std::function<void(float)> on_change{};
    SliderOrientation orientation = SliderOrientation::Horizontal;

    // ── Range (two-thumb) mode ─────────────────────────────────────────────
    // When true, `value` is the lower thumb and `upper_value` is the upper
    // thumb. Thumbs can never cross; min_separation enforces a gap.
    bool range = false;
    float upper_value = 100.0f;
    float min_separation = 0.0f;
    // Range callbacks receive (lower, upper). When a range callback is set it
    // replaces the corresponding single callback (no duplicate changes); when
    // absent the single callback receives `lower`.
    std::function<void(float, float)> on_range_change{};
    std::function<void(float, float)> on_range_change_start{};
    std::function<void(float, float)> on_range_change_end{};
    std::function<void(float, float)> on_range_commit{};

    // ── Interaction callbacks (single mode) ────────────────────────────────
    // start fires on press/begin of an interaction (with the pre-change value),
    // change on every distinct value, end and commit when the gesture finishes
    // (pointer release, key/wheel/reset step). Single-step interactions fire
    // start -> change -> end -> commit synchronously.
    std::function<void(float)> on_change_start{};
    std::function<void(float)> on_change_end{};
    std::function<void(float)> on_commit{};

    // ── Identity / state ───────────────────────────────────────────────────
    // Host state key. Single mode stores a float at state_key; range mode
    // stores lower at state_key and upper at state_key + ".upper". Empty means
    // "slider". Internal interaction flags use the node key namespace.
    std::string state_key{};
    // Explicit stable node key (root key + part suffixes). Empty derives from
    // state_key (or "slider") and disambiguates duplicates in the same frame.
    std::string key{};

    // ── Direction / geometry ───────────────────────────────────────────────
    // inverted flips the value direction (min at right/top instead of
    // left/bottom). rtl mirrors horizontal sliders (ignored for vertical).
    bool inverted = false;
    bool rtl = false;
    // Compact scales the legacy default geometry (240x28, track 4, thumb 16)
    // and text/tick/bubble defaults; explicit non-default values still win.
    bool compact = false;

    // ── Ticks, labels and value display ────────────────────────────────────
    bool show_ticks = false;
    // Custom marks. Non-empty draws marks even without show_ticks. Manifest
    // accepts a CSV string: "0,25,50,75,100" or "0:Min,50:Mid,100:Max".
    std::vector<SliderTick> ticks{};
    // Auto-tick count when ticks is empty and show_ticks is true (0 -> 5).
    int tick_count = 0;
    bool show_tick_labels = false;
    std::string label{};
    std::string description{};
    bool show_value = false;        // static formatted value readout
    bool show_value_bubble = false; // bubble tracking the thumb(s)
    std::string aria_label{};       // semantic metadata for hosts (not rendered)

    // ── Formatting ─────────────────────────────────────────────────────────
    // Priority: format_value callback > value_format (printf-style, e.g.
    // "%.1f") > decimals (-1 auto from step, 0..9 explicit). prefix/suffix wrap
    // the formatted number.
    std::function<std::string(float)> format_value{};
    std::string value_format{};
    int decimals = -1;
    std::string prefix{};
    std::string suffix{};

    // ── Reset / wheel / keyboard ───────────────────────────────────────────
    // Double-click resets single sliders to reset_value or the midpoint; range
    // sliders reset to [reset_value (min), reset_upper_value (max)].
    std::optional<float> reset_value{};
    std::optional<float> reset_upper_value{};
    bool reset_on_double_click = true;
    bool wheel_enabled = true;
    // 0 -> step (or range/100 when continuous).
    float wheel_step = 0.0f;
    // PageUp/PageDown amount; 0 -> 10% range (stepped sliders round to step).
    float page_step = 0.0f;
    // Keyboard focusability (when not disabled). Arrows step, Shift+Arrow is
    // 10x coarse, PageUp/Down page_step, Home/End min/max, Tab switches active
    // thumb in range mode.
    bool focusable = true;

    // ── Appearance ─────────────────────────────────────────────────────────
    SliderStyle style{};
};

} // namespace bamboo::slider
