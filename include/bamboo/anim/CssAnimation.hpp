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
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/anim/Timing.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace bamboo::anim {

enum class AnimationDirection : uint8_t { Normal, Reverse, Alternate, AlternateReverse };
enum class FillMode : uint8_t { None, Forwards, Backwards, Both };
enum class PlayState : uint8_t { Running, Paused };
enum class Composition : uint8_t { Replace, Add, Accumulate };

// Scroll/view timeline declaration (CSS Scroll-driven Animations Level 1).
enum class TimelineType : uint8_t { Time, Scroll, View };
enum class ScrollScroller : uint8_t { Nearest, Root, Self };
enum class ScrollAxis : uint8_t { Block, Inline };

struct TimelineSpec {
    TimelineType type = TimelineType::Time;
    ScrollScroller scroller = ScrollScroller::Nearest;
    ScrollAxis axis = ScrollAxis::Block;
};

// CSS animation timing spec. Defaults follow CSS Animations Level 1:
// duration 0, delay 0, timing ease, one iteration, normal direction,
// fill none, running, composition replace.
struct AnimationSpec {
    double duration_ms = 0.0;
    double delay_ms = 0.0;
    TimingFunction timing = TimingFunction::ease();
    double iterations = 1.0;
    bool infinite = false;
    AnimationDirection direction = AnimationDirection::Normal;
    FillMode fill = FillMode::None;
    PlayState play_state = PlayState::Running;
    Composition composition = Composition::Replace;
    // Scroll-driven timeline and normalized animation-range (0..1 along the
    // timeline). Time is the default and keeps the clock path untouched.
    TimelineSpec timeline{};
    float range_start = 0.0f;
    float range_end = 1.0f;
    // "interpolate-size: allow-keywords": auto width/height keyframes resolve
    // to the measured intrinsic size instead of snapping.
    bool allow_keywords = false;
};

// One resolved keyframe: offset is 0..1 (from/to/percent selectors are
// expanded by the parser), values are typed CSS values and timing is the
// optional per-keyframe animation-timing-function applied from this keyframe
// to the next.
struct Keyframe {
    float offset = 0.0f;
    std::map<CssProperty, CssValue> values;
    std::optional<TimingFunction> timing;
};

// Parsed schema v2 payload attached to a clip: CSS keyframes plus the timing
// spec that plays them. Data only; the runtime never names a clip.
struct CssAnimationData {
    std::vector<Keyframe> keyframes;
    AnimationSpec spec;

    [[nodiscard]] bool valid(std::string* error = nullptr) const;
    [[nodiscard]] std::vector<CssProperty> properties() const;
};

[[nodiscard]] const char* animation_direction_name(AnimationDirection direction);
[[nodiscard]] const char* fill_mode_name(FillMode fill);
[[nodiscard]] const char* play_state_name(PlayState state);
[[nodiscard]] const char* composition_name(Composition composition);
std::optional<AnimationDirection> parse_animation_direction(std::string_view text);
std::optional<FillMode> parse_fill_mode(std::string_view text);
std::optional<PlayState> parse_play_state(std::string_view text);
std::optional<Composition> parse_composition(std::string_view text);

// Parses one CSS animation shorthand value (name duration timing delay
// iteration-count direction fill-mode play-state composition, in any order).
// The optional name token is stored in *name when non-null.
std::optional<AnimationSpec> parse_animation_shorthand(
    std::string_view text, std::string* name = nullptr, std::string* error = nullptr,
    std::vector<std::string>* warnings = nullptr);

// Parses a CSS time ("300ms", "0.3s", "0") into milliseconds.
std::optional<double> parse_css_time_ms(std::string_view text);

} // namespace bamboo::anim
