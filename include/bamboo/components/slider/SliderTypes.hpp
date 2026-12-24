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
#include <functional>

namespace bamboo::slider {

enum class SliderShape {
    Oval, // fully rounded track and thumb (default)
    Cube, // rectangular track and thumb; radius controls their corners
};

enum class SliderOrientation {
    Horizontal,
    Vertical,
};

// Range control. The typed API accepts an on_change callback; the
// registry/Props path still renders the same track and thumb. For a vertical
// slider `width` is the control thickness and `height` is the travel length.
struct SliderProps {
    float value = 0.0f;
    float min = 0.0f;
    float max = 100.0f;
    // 0 makes the slider continuous; otherwise values snap to this increment.
    float step = 1.0f;

    // Width of the whole control, including the track and thumb travel.
    float width = 240.0f;
    float height = 28.0f;
    float track_height = 4.0f;
    float thumb_size = 16.0f;

    SliderShape shape = SliderShape::Oval;
    // Corner radius used by SliderShape::Cube. Ignored by the oval shape.
    // < 0 asks the theme for radius_xs.
    float radius = -1.0f;

    bool disabled = false;
    std::function<void(float)> on_change{};
    SliderOrientation orientation = SliderOrientation::Horizontal;
};

} // namespace bamboo::slider
