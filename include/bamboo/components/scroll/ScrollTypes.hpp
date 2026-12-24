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
#include <bamboo/ui/scroll.hpp>
#include <string>

namespace bamboo::scroll {

// High-level options exposed by the scroll component and reused by base and
// containers. The registry accepts the same names without the `scroll.` prefix.
struct ScrollProps {
    bool enabled = true;
    ScrollbarMode mode = ScrollbarMode::Auto;
    // Optional horizontal bar mode (Hidden/Always/Auto/Hover, Inherit = mode).
    ScrollbarMode mode_x = ScrollbarMode::Inherit;
    ScrollbarSide side = ScrollbarSide::Right;
    // Vertical by default. Horizontal adds a bar at the bottom, so wide content
    // inside a fixed-width panel stays reachable instead of being clipped.
    ScrollAxis axis = ScrollAxis::Vertical;

    float width = 4.0f;
    float hover_width = 8.0f;
    float inset = 2.0f;
    float radius = -1.0f; // negative = capsule
    float min_thumb = 20.0f;
    bool reserve_space = true;
    bool auto_bottom = false; // logs: follow the newest line
    ScrollbarReveal reveal = ScrollbarReveal::Inherit;

    // Fully customizable appearance (fill/gradient/opacity/liquid glass,
    // with hover overrides). Kept in sync with the legacy flat colors below.
    ScrollbarStyle thumb{};
    ScrollbarStyle track{};

    Color thumb_color = colors::transparent;
    Color track_color = colors::transparent;

    // Stable identity for the viewport offset. Empty uses a structural path.
    std::string key{};

    // Optional viewport sizing for the standalone scroll component. Base and
    // containers leave these at zero and keep their own layout dimensions.
    float viewport_width = 0.0f;
    float viewport_height = 0.0f;
    float padding = 0.0f;
    float gap = 0.0f;
};

} // namespace bamboo::scroll
