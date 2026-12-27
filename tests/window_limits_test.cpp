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

// Pure window size limit/clamp tests (no GLFW/window needed).

#include <bamboo/core/window_limits.hpp>

#include <cstdio>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

void check_size(bamboo::WindowSize got, int w, int h, const char* what) {
    if (got.width != w || got.height != h) {
        ++g_failures;
        std::printf("FAIL: %s (got %dx%d, expected %dx%d)\n", what, got.width,
                    got.height, w, h);
    }
}

} // namespace

int main() {
    using namespace bamboo;

    const WindowSizeLimits defaults = WindowSizeLimits::defaults();
    check(defaults.min_width == 320 && defaults.min_height == 200, "default min is 320x200");
    check(defaults.max_width == 0 && defaults.max_height == 0, "default has no maximum");
    check_size(clamp_window_size(100, 50, defaults), 320, 200, "below default min clamps up");
    check_size(clamp_window_size(900, 600, defaults), 900, 600, "above default min is unchanged");

    const WindowSizeLimits unlimited = WindowSizeLimits::unlimited();
    check_size(clamp_window_size(1, 1, unlimited), 1, 1, "unlimited allows 1x1");
    check_size(clamp_window_size(10000, 9000, unlimited), 10000, 9000,
               "unlimited allows large sizes");

    const WindowSizeLimits box{400, 300, 800, 600};
    check_size(clamp_window_size(100, 100, box), 400, 300, "clamps both minimums");
    check_size(clamp_window_size(1000, 800, box), 800, 600, "clamps both maximums");
    check_size(clamp_window_size(600, 450, box), 600, 450, "inside range is unchanged");
    check_size(clamp_window_size(1000, 100, box), 800, 300, "axes clamp independently");

    const WindowSizeLimits fixed = WindowSizeLimits::fixed(640, 480);
    check_size(clamp_window_size(100, 100, fixed), 640, 480, "fixed clamps small sizes");
    check_size(clamp_window_size(1000, 800, fixed), 640, 480, "fixed clamps large sizes");

    // A maximum-only config leaves small sizes alone and only caps the top.
    const WindowSizeLimits max_only{0, 0, 500, 400};
    check_size(clamp_window_size(1, 1, max_only), 1, 1, "max-only allows tiny sizes");
    check_size(clamp_window_size(900, 700, max_only), 500, 400, "max-only caps large sizes");

    // Negative fields are normalized to "no limit".
    const WindowSizeLimits negatives{-10, -20, -30, -40};
    const WindowSizeLimits normalized = negatives.normalized();
    check(normalized == WindowSizeLimits::unlimited(), "negative fields normalize to unlimited");
    check_size(clamp_window_size(5, 7, negatives), 5, 7, "negative limits do not clamp");

    // Invalid min > max: min wins, so the range is non-empty.
    const WindowSizeLimits inverted{500, 400, 300, 200};
    const WindowSizeLimits fixed_inverted = inverted.normalized();
    check(fixed_inverted.max_width == 500 && fixed_inverted.max_height == 400,
          "max below min is raised to min");
    check_size(clamp_window_size(10, 10, inverted), 500, 400, "inverted range clamps to min");
    check_size(clamp_window_size(900, 900, inverted), 500, 400, "inverted range caps at min");

    const WindowSizeLimits mixed{100, 0, 0, 500};
    check_size(clamp_window_size(50, 900, mixed), 100, 500, "mixed per-axis limits");

    if (g_failures == 0) std::printf("all window limits tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
