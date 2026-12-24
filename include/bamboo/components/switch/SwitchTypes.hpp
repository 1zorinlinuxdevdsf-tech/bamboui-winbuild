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

// `switch` is a C++ keyword, so the C++ surface lives under `toggle`; the
// component keeps its own id, folder and manifest name.
namespace bamboo::toggle {

// A track with a sliding thumb. Colors are strings so the manifest stays
// renderer-agnostic; empty means "use the theme".
struct SwitchProps {
    bool checked = false;

    float width = 40.0f;
    float height = 22.0f;
    // Track corners. Negative is automatic: half the height, a pill. 0 keeps a
    // square track. Always clamped to half the height.
    float radius = -1.0f;

    std::string track_color{};    // empty -> surface_alt
    std::string track_on_color{}; // empty -> primary
    float border_width = 0.0f;
    std::string border_color{};

    // Gap between the track edge and the thumb.
    float inset = 2.0f;
    // Thumb side. 0 derives it from the height minus the inset on both sides.
    float thumb_size = 0.0f;
    // Thumb corners. Negative is automatic: a circle. Anything else rounds the
    // thumb, so 0 turns it into a square and 4 into a squircle. Clamped to half
    // the thumb.
    float thumb_radius = -1.0f;
    std::string thumb_color{};    // empty -> fg
    std::string thumb_on_color{}; // empty -> primary_fg

    // Content inside the thumb: an icon-pack name ("proicons:checkmark"), a raw
    // "<svg ...>" string, or empty for a plain thumb. `build(props, element)`
    // puts an arbitrary element there instead.
    std::string thumb{};
    // Side of that SVG. 0 derives it from the thumb.
    float thumb_content_size = 0.0f;
    // Empty tints the content with the track color, so it reads as a cutout.
    std::string thumb_content_color{};

    bool disabled = false;

    // Called with the next value when the track is clicked. The control is
    // controlled: rebuild it with `checked` set to the reported value.
    std::function<void(bool)> on_change{};
};

} // namespace bamboo::toggle
