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

namespace bamboo {

// Window size constraints, in logical window units (the same units as
// WindowOptions::width/height and glfwSetWindowSize).
//
// Convention: 0 means "no limit" on any field; negative values are normalized
// to 0. That maps directly to GLFW_DONT_CARE when the desktop host forwards
// the limits to GLFW/the window manager. If both a minimum and a maximum are
// set on the same axis and max < min, the maximum is raised to the minimum in
// normalized() so the valid interval is never empty.
struct WindowSizeLimits {
    int min_width = 0;  // 0 = no minimum width
    int min_height = 0; // 0 = no minimum height
    int max_width = 0;  // 0 = no maximum width
    int max_height = 0; // 0 = no maximum height

    // Compatibility default: 320x200 minimum, no maximum. This is the same
    // floor the frameless manual resize used to hardcode.
    [[nodiscard]] static constexpr WindowSizeLimits defaults() noexcept {
        return {320, 200, 0, 0};
    }

    [[nodiscard]] static constexpr WindowSizeLimits unlimited() noexcept {
        return {};
    }

    // Fixed-size window (min == max on both axes). Dimensions must be > 0.
    [[nodiscard]] static constexpr WindowSizeLimits fixed(int width, int height) noexcept {
        return {width, height, width, height};
    }

    // Copy with negative fields treated as "no limit" and max >= min.
    [[nodiscard]] constexpr WindowSizeLimits normalized() const noexcept {
        WindowSizeLimits out{};
        out.min_width = min_width > 0 ? min_width : 0;
        out.min_height = min_height > 0 ? min_height : 0;
        out.max_width = max_width > 0 ? max_width : 0;
        out.max_height = max_height > 0 ? max_height : 0;
        if (out.max_width > 0 && out.max_width < out.min_width) {
            out.max_width = out.min_width;
        }
        if (out.max_height > 0 && out.max_height < out.min_height) {
            out.max_height = out.min_height;
        }
        return out;
    }

    [[nodiscard]] constexpr bool operator==(const WindowSizeLimits&) const noexcept = default;
};

struct WindowSize {
    int width = 0;
    int height = 0;

    [[nodiscard]] constexpr bool operator==(const WindowSize&) const noexcept = default;
};

// Clamps one dimension. 0 (or negative) min/max means no bound on that side.
[[nodiscard]] constexpr int clamp_window_dimension(int value, int min_value,
                                                   int max_value) noexcept {
    const int lo = min_value > 0 ? min_value : 0;
    int hi = max_value > 0 ? max_value : 0;
    if (hi > 0 && hi < lo) hi = lo;
    int out = value;
    if (lo > 0 && out < lo) out = lo;
    if (hi > 0 && out > hi) out = hi;
    return out;
}

[[nodiscard]] constexpr WindowSize clamp_window_size(int width, int height,
                                                     const WindowSizeLimits& limits) noexcept {
    const WindowSizeLimits n = limits.normalized();
    return {clamp_window_dimension(width, n.min_width, n.max_width),
            clamp_window_dimension(height, n.min_height, n.max_height)};
}

[[nodiscard]] constexpr WindowSize clamp_window_size(WindowSize size,
                                                     const WindowSizeLimits& limits) noexcept {
    return clamp_window_size(size.width, size.height, limits);
}

} // namespace bamboo
