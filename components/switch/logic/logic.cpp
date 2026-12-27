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

#include <bamboo/components/switch/SwitchLogic.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::toggle::logic {

SwitchProps resolve(SwitchProps props) {
    if (props.width <= 0.0f) props.width = 40.0f;
    if (props.height <= 0.0f) props.height = 22.0f;

    // Negative radius means "follow the shape": a pill track and a circular
    // thumb. An explicit value is honored up to the half point.
    if (props.radius < 0.0f) props.radius = props.height * 0.5f;
    props.radius = std::clamp(props.radius, 0.0f, props.height * 0.5f);

    // The border is painted inside the track box, so the area available to the
    // thumb is the outer size minus both border edges. Measuring the thumb
    // against the outer box pushed it into the bottom border whenever the
    // switch had a border.
    const float max_border = std::min(props.width, props.height) * 0.5f;
    if (!(props.border_width > 0.0f)) props.border_width = 0.0f;
    props.border_width = std::min(props.border_width, max_border);
    const float inner_width = std::max(0.0f, props.width - props.border_width * 2.0f);
    const float inner_height = std::max(0.0f, props.height - props.border_width * 2.0f);

    props.inset = std::clamp(props.inset, 0.0f, inner_height * 0.5f);
    const float available = std::max(1.0f, inner_height - props.inset * 2.0f);

    if (props.thumb_size <= 0.0f) props.thumb_size = available;
    props.thumb_size = std::clamp(props.thumb_size, 1.0f, available);

    if (props.thumb_radius < 0.0f) props.thumb_radius = props.thumb_size * 0.5f;
    props.thumb_radius = std::clamp(props.thumb_radius, 0.0f, props.thumb_size * 0.5f);

    if (props.thumb_content_size <= 0.0f) {
        props.thumb_content_size = std::round(props.thumb_size * 0.6f);
    }
    props.thumb_content_size =
        std::clamp(props.thumb_content_size, 1.0f, props.thumb_size);
    return props;
}

float thumb_x(const SwitchProps& props, float t) {
    const float inner_width = std::max(0.0f, props.width - props.border_width * 2.0f);
    const float off = props.inset;
    const float on = std::max(off, inner_width - props.thumb_size - props.inset);
    return off + (on - off) * std::clamp(t, 0.0f, 1.0f);
}

float thumb_x(const SwitchProps& props) { return thumb_x(props, props.checked ? 1.0f : 0.0f); }

float thumb_y(const SwitchProps& props) {
    const float inner_height = std::max(0.0f, props.height - props.border_width * 2.0f);
    return std::max(0.0f, (inner_height - props.thumb_size) * 0.5f);
}

} // namespace bamboo::toggle::logic
