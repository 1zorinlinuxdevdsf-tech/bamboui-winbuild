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
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::anim {

// Legacy v1 easing vocabulary. It stays closed so old clips keep their exact
// baked values; CSS timing functions live in TimingFunction below.
enum class Easing : uint8_t {
    Linear,
    InQuad, OutQuad, InOutQuad,
    InCubic, OutCubic, InOutCubic,
    InQuart, OutQuart, InOutQuart,
    InQuint, OutQuint, InOutQuint,
    InSine, OutSine, InOutSine,
    InExpo, OutExpo, InOutExpo,
    InCirc, OutCirc, InOutCirc,
    InBack, OutBack, InOutBack,
    InElastic, OutElastic, InOutElastic,
    InBounce, OutBounce, InOutBounce,
    SpringSoft, SpringSnappy,
};

enum class TimingKind : uint8_t { Linear, CubicBezier, Steps, LinearStops, Legacy, Spring };
enum class StepPosition : uint8_t { JumpStart, JumpEnd, JumpNone, JumpBoth };

// One stop of linear(): output value plus its input progress (0..1).
struct LinearStop {
    float output = 0.0f;
    float input = 0.0f;
};

// A timing function as CSS defines it: keywords, cubic-bezier(), steps(),
// linear() with stops, plus the legacy v1 easings and springs. Every field is
// data: evaluating a timing function never branches on a clip name.
struct TimingFunction {
    TimingKind kind = TimingKind::Linear;
    Easing easing = Easing::Linear; // Legacy / Spring
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 1.0f;
    float y2 = 1.0f;
    int steps = 1;
    StepPosition step_position = StepPosition::JumpEnd;
    std::vector<LinearStop> stops;

    [[nodiscard]] static TimingFunction linear();
    [[nodiscard]] static TimingFunction ease();
    [[nodiscard]] static TimingFunction cubic(float x1, float y1, float x2, float y2);
    [[nodiscard]] static TimingFunction step(int count, StepPosition position);
    [[nodiscard]] static TimingFunction legacy(std::string_view name);
    [[nodiscard]] static TimingFunction spring(float damping, float frequency);

    [[nodiscard]] float evaluate(float u) const;
    [[nodiscard]] bool valid(std::string* error = nullptr) const;
    // Canonical CSS text, e.g. cubic-bezier(0.25, 0.1, 0.25, 1).
    [[nodiscard]] std::string to_css() const;
};

std::optional<Easing> parse_easing_name(std::string_view name);
[[nodiscard]] const char* easing_name(Easing easing);
[[nodiscard]] float evaluate_easing(Easing easing, float u);

// Parses any CSS timing function keyword or functional notation, and also
// accepts the legacy v1 names (in_cubic, out_back, spring_soft, ...) so v1
// clips and v2 keyframes share one evaluator. Returns nullopt and fills
// error on malformed input.
std::optional<TimingFunction> parse_timing_function(std::string_view text,
                                                    std::string* error = nullptr);

// Legacy v1 lookup: unknown names fall back to identity (linear), matching the
// historical behaviour of the clip baker.
[[nodiscard]] TimingFunction legacy_timing(std::string_view name);

} // namespace bamboo::anim
