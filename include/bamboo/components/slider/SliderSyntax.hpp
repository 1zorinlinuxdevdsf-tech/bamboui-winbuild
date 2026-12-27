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
#include <bamboo/component/props.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <bamboo/components/slider/SliderLogic.hpp>
#include <bamboo/components/slider/SliderTypes.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/element.hpp>

#include <string>
#include <string_view>
#include <utility>

namespace bamboo::slider::syntax {

/// Applies the root control box (width/height/shrink/disabled opacity) using
/// the legacy defaults. build() uses apply_layout with the resolved total size.
void apply(Element& el, const SliderProps& props);

/// Applies explicit root layout: width, height, shrink 0 and the base opacity
/// (before the disabled multiplier). Kept in syntax so build() stays a pure
/// composition layer.
void apply_layout(Element& el, float width, float height, float opacity = 1.0f);

/// Layers one resolved paint onto an existing Style (only flagged fields).
void apply_paint(Style& s, const logic::ResolvedPaint& paint);

/// Layers a part's base paint and optional state override onto a Style.
void apply_paint(Style& s, const logic::ResolvedPartStyle& part,
                 const logic::ResolvedPaint* state = nullptr);

} // namespace bamboo::slider::syntax

namespace bamboo::slider {

// ── Fluent Props helpers (manifest/registry surface) ───────────────────────
inline Props slider_start(float value = 0.0f) {
    Props p;
    p.set("value", double(value));
    return p;
}
inline Props slider_range(Props p, float lower, float upper) {
    p.set("range", true);
    p.set("value", double(lower));
    p.set("upper_value", double(upper));
    return p;
}
inline Props slider_state(Props p, std::string_view key) {
    p.set("state_key", std::string(key));
    return p;
}
inline Props slider_vertical(Props p, bool on = true) {
    p.set("orientation", std::string(on ? "vertical" : "horizontal"));
    return p;
}
inline Props slider_inverted(Props p, bool on = true) {
    p.set("inverted", on);
    return p;
}
inline Props slider_compact(Props p, bool on = true) {
    p.set("compact", on);
    return p;
}
inline Props slider_disabled(Props p, bool on = true) {
    p.set("disabled", on);
    return p;
}

// ── Host state readers (aligned with the component state layout) ───────────
/// Reads the slider's current single value (or range lower) from Ui::state().
inline float slider_state_value(const Ui& ui, std::string_view state_key = "slider",
                                float fallback = 0.0f) {
    const std::string key(state_key.empty() ? "slider" : state_key);
    return const_cast<Ui&>(ui).state().get_float(key, fallback);
}
/// Reads a range slider's (lower, upper) pair from Ui::state().
inline std::pair<float, float> slider_state_range(const Ui& ui,
                                                  std::string_view state_key = "slider",
                                                  float fallback_lower = 0.0f,
                                                  float fallback_upper = 100.0f) {
    const std::string key(state_key.empty() ? "slider" : state_key);
    const State& state = const_cast<Ui&>(ui).state();
    return {state.get_float(key, fallback_lower),
            state.get_float(key + ".upper", fallback_upper)};
}

} // namespace bamboo::slider
