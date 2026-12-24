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

namespace bamboo {

constexpr float kAuto = -1.0e30f;

struct Length {
    // Auto lets the parent decide (stretch/fill) and falls back to content
    // sizing; Fit is the explicit shrink-to-content intent (Element::fit_content)
    // and never stretches in a parent's cross axis; Px/Percent are definite.
    enum class Unit : uint8_t { Auto, Px, Percent, Fit };

    float value = 0.0f;
    Unit unit = Unit::Auto;

    constexpr Length() = default;
    constexpr Length(float v, Unit u) : value(v), unit(u) {}

    [[nodiscard]] constexpr bool is_auto() const { return unit == Unit::Auto; }
    [[nodiscard]] constexpr bool is_fit() const { return unit == Unit::Fit; }
    [[nodiscard]] constexpr bool is_definite() const {
        return unit == Unit::Px || unit == Unit::Percent;
    }
};

constexpr Length px(float v) { return {v, Length::Unit::Px}; }
constexpr Length pct(float v) { return {v, Length::Unit::Percent}; }
constexpr Length auto_length() { return {}; }
constexpr Length fit_length() { return {0.0f, Length::Unit::Fit}; }

struct Edges {
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
    float left = 0.0f;
};

constexpr Edges all(float v) { return {v, v, v, v}; }
constexpr Edges xy(float x, float y) { return {y, x, y, x}; }
constexpr Edges trbl(float t, float r, float b, float l) { return {t, r, b, l}; }

struct Radius4 {
    float tl = 0.0f;
    float tr = 0.0f;
    float br = 0.0f;
    float bl = 0.0f;
};

} // namespace bamboo
