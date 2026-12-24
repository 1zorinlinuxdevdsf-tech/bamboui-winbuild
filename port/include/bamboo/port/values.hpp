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
// CSS value parsing shared by the cascade and the emitter.

#include <bamboo/port/ir.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace bamboo::port {

bool is_space(char c);
std::string trim(std::string_view text);
std::string lower_ascii(std::string_view text);

std::optional<Rgba> parse_color(std::string_view raw);

// Base used to resolve em/rem at port time. The document's `html { font-size }`
// overrides the 16px default, so utilities sized in em land at the same scale
// the browser uses.
void set_root_font_px(float px);
[[nodiscard]] float root_font_px();

// Viewport used to resolve vw/vh/vmin/vmax at port time. The porter targets a
// concrete window size, so those units are not guesses: they fold to px like
// rem does.
void set_viewport_px(float width, float height);
[[nodiscard]] float viewport_width_px();
[[nodiscard]] float viewport_height_px();

struct Length {
    std::string unit;  // "px" | "%" | "num"
    float value = 0.0f;
};
std::optional<Length> parse_length(std::string_view raw);

// Evaluates a CSS calc() expression into one token ("24px", "50%"), or
// nullopt when it mixes units that cannot be resolved without a layout
// (100% - 20px) or is malformed. Non-calc input is returned unchanged.
std::optional<std::string> evaluate_calc(std::string_view raw);

// 12.0 -> "12", 0.5 -> "0.5" (deterministic for golden output).
std::string format_float(float value);

} // namespace bamboo::port
