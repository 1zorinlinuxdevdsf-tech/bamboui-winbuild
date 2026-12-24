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
#include <string>

namespace bamboo::checkbox {

// A square checkmark control. Colors are strings so the manifest stays
// renderer-agnostic; empty means "use the theme". `check` accepts an icon-pack
// name ("lucide:check"), a raw "<svg ...>" string, or an empty value for the
// built-in tick.
struct CheckboxProps {
    bool checked = false;

    // Side of the square box, in logical px.
    float size = 18.0f;
    // Corner radius. < 0 asks the theme for radius_xs; 0 keeps the box
    // square. Clamped to half the size either way.
    float radius = -1.0f;

    float border_width = 1.0f;
    std::string border_color{};
    std::string background{};

    std::string check{};
    // Side of the tick inside the box. 0 derives it from `size` and
    // `check_scale`; a positive value wins over the scale. Clamped to the box.
    float check_size = 0.0f;
    // Tick side as a fraction of the box, used when `check_size` is 0. 0.68 by
    // default, so 1.0 reaches the box edge.
    float check_scale = 0.68f;
    std::string check_color{};

    bool disabled = false;

    // Called with the next value when the box is clicked. The control is
    // controlled: rebuild it with `checked` set to the reported value.
    std::function<void(bool)> on_change{};
};

} // namespace bamboo::checkbox
