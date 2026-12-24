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
#include <bamboo/ui/color.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo {

// CSS <filter-function> chain (Filter Effects Level 1). One fixed POD list so
// sampled styles copy into the frame arena without allocations.
enum class FilterKind : uint8_t {
    Blur,
    Brightness,
    Contrast,
    Saturate,
    Grayscale,
    Sepia,
    HueRotate,
    Invert,
    Opacity,
    DropShadow,
};

// Non-finite amounts are clamped/rejected by the parser. For color filters
// amount follows CSS: multiplier for brightness/contrast/saturate, ratio 0..1
// for grayscale/sepia/invert/opacity, degrees for hue-rotate, px for blur and
// drop-shadow geometry (dx, dy, blur) plus color.
struct FilterOp {
    FilterKind kind = FilterKind::Blur;
    float amount = 0.0f;
    float dx = 0.0f;
    float dy = 0.0f;
    float blur = 0.0f;
    Color color = colors::black;
};

inline constexpr int kMaxFilterOps = 7;

struct FilterList {
    int count = 0;
    FilterOp ops[kMaxFilterOps]{};

    [[nodiscard]] bool empty() const { return count <= 0; }
};

// Parses a CSS filter chain ("blur(3px) brightness(1.2) drop-shadow(...)"),
// "none", or an empty string. Reports unsupported/malformed functions through
// error and actionable limits through warnings.
std::optional<FilterList> parse_filter_list(std::string_view text,
                                            std::string* error = nullptr,
                                            std::vector<std::string>* warnings = nullptr);
[[nodiscard]] std::string filter_list_to_css(const FilterList& list);

// Interpolates two chains. Equal-length chains interpolate per function; on a
// kind mismatch or different lengths the missing slot uses that function's
// identity value (CSS filter interpolation rule).
[[nodiscard]] FilterList interpolate_filter_list(const FilterList& from,
                                                 const FilterList& to, float t);
[[nodiscard]] bool filter_lists_equal(const FilterList& a, const FilterList& b);

// CPU reference of the color-only stages (blur/drop-shadow need the texture
// pass). Used by paint paths that emit solid colours and by unit tests.
[[nodiscard]] Color apply_filter_color(const FilterList& list, Color color);
[[nodiscard]] float filter_total_blur(const FilterList& list);

} // namespace bamboo
