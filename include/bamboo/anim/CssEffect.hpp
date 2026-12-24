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
#include <bamboo/anim/CssAnimation.hpp>

#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace bamboo::anim {

// Phase of one CSS animation at a local time (milliseconds since the
// animation started, before delay). Follows the CSS / Web Animations model:
// delay, active duration, iteration progress, direction, fill and
// play-state. A paused animation must be sampled at a frozen local time.
struct CssPhase {
    bool applies = false;   // fill/active produce values at this instant
    bool active = false;    // inside the active interval (still running)
    bool finished = false;  // after the active interval
    float progress = 0.0f;  // directed progress 0..1 fed to the keyframes
    double active_time_ms = 0.0;
};

[[nodiscard]] CssPhase compute_css_phase(const AnimationSpec& spec,
                                         double local_time_ms,
                                         bool loop_override = false);
[[nodiscard]] CssPhase compute_css_phase(const CssAnimationData& data,
                                         double local_time_ms,
                                         bool loop_override = false);

// Interpolates the keyframes for one animation at a directed progress. The
// underlying map supplies implicit 0%/100% keyframe values for properties not
// declared at the endpoints. Per-keyframe timing functions apply from that
// keyframe to the next; the animation timing function is the default.
[[nodiscard]] std::map<CssProperty, CssValue> sample_css_keyframes(
    const CssAnimationData& data, float directed_progress,
    const std::map<CssProperty, CssValue>& underlying,
    const CssLengthContext* context = nullptr);
[[nodiscard]] std::map<CssProperty, CssValue> sample_css_keyframes(
    const CssAnimationData& data, const AnimationSpec& spec,
    float directed_progress, const std::map<CssProperty, CssValue>& underlying,
    const CssLengthContext* context = nullptr);

// One animation layer active on a node. Multiple layers compose in order.
struct CssLayer {
    const CssAnimationData* animation = nullptr;
    double local_time_ms = 0.0;
    bool loop_override = false;
    // Optional timing override (API play_css with custom timing). When null
    // the animation's own spec is used.
    const AnimationSpec* spec_override = nullptr;
    // Optional measured box context used to resolve auto width/height
    // keyframes ("interpolate-size: allow-keywords").
    const CssLengthContext* length_context = nullptr;
    // Scroll/view timeline override: when driven, progress comes from scroll
    // position instead of local_time_ms.
    bool timeline_driven = false;
    float timeline_progress = 0.0f;
};

struct CssLayerSample {
    CssPhase phase;
    bool applies = false;
    std::map<CssProperty, CssValue> values; // raw replace-level keyframe values
};

[[nodiscard]] CssLayerSample sample_css_layer(
    const CssLayer& layer, const std::map<CssProperty, CssValue>& underlying);

struct CssTimelineResult {
    Style style{};
    std::map<CssProperty, CssValue> values;
    bool any_active = false;
    bool any_applied = false;
};

// Applies a list of CSS animation layers to a base style, in order, honoring
// each animation's composition mode against the evolving underlying value.
[[nodiscard]] CssTimelineResult apply_css_layers(std::span<const CssLayer> layers,
                                                 const Style& base_style);
// Same composition but skips layout channels: used by the host's paint path
// after layout so a width/height keyframe cannot silently mutate the layout
// style without a relayout.
[[nodiscard]] CssTimelineResult apply_css_layers_paint_only(
    std::span<const CssLayer> layers, const Style& base_style);
// Zero-allocation paint-only path: writes the sampled paint properties in
// place. result.values is not materialized (no std::map/CssValue churn).
struct CssPaintSample {
    bool any_active = false;
    bool any_applied = false;
};
[[nodiscard]] CssPaintSample apply_css_layers_paint_only_into(
    std::span<const CssLayer> layers, Style& style);

} // namespace bamboo::anim
