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
#include <string>

namespace bamboo::resize {

// Horizontal splits place A and B side by side in a row; Vertical stacks them
// in a column. The bar itself is the only node this component creates.
enum class ResizeAxis : uint8_t { Horizontal, Vertical };

enum class ResizeHandle : uint8_t {
    Line,     // a full-length centered rule inside a grab lane
    Dots,     // three centered dots
    Capsule,  // a short centered rounded rule
    Hairline, // edge-to-edge thin line only: no extra lane beyond its own thickness
};

struct ResizeProps {
    ResizeAxis axis = ResizeAxis::Horizontal;
    ResizeHandle handle = ResizeHandle::Line;

    // Width (horizontal split) or height (vertical split) of the grab lane.
    // The lane is transparent; only the line/dots are painted. For Hairline
    // this is also the line's thickness, so the panels touch and the line is
    // the only separation between them.
    float thickness = 12.0f;

    // Painted thickness of the line for the Hairline handle. Zero (default)
    // reuses `thickness`, which keeps the single-knob "thin line" behaviour.
    float line_thickness = 0.0f;

    // Rotation of the Hairline line, in degrees, clockwise on screen. A
    // negative value (default) follows the separator: vertical for a
    // horizontal split, horizontal for a vertical split. Any other value,
    // including 45 or 135, draws a diagonal line; the shapes line primitive
    // supports the full circle.
    float angle = -1.0f;

    // Color of the Hairline line. Empty resolves to the theme border color.
    std::string line_color{};

    // Initial share of the free main-axis space owned by the preceding sibling.
    float ratio = 0.5f;
    float min_a = 40.0f;
    float min_b = 40.0f;

    // Applied to both adjacent siblings so the pair reads as matching rounded
    // containers with no border. < 0 asks the theme for radius_panel.
    float radius = -1.0f;

    bool disabled = false;
    // Opt out of the hover/press motion animations for this handle.
    bool animated = true;
    // Stable identity for the persisted ratio. Empty derives one from the node.
    std::string key{};
};

} // namespace bamboo::resize
