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

#include <bamboo/components/slider/SliderLogic.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::slider::logic {

SliderProps resolve(SliderProps props) {
    if (props.max < props.min) std::swap(props.min, props.max);
    if (props.max == props.min) props.max = props.min + 1.0f;
    props.step = std::max(0.0f, props.step);
    props.value = std::clamp(props.value, props.min, props.max);

    props.width = std::max(1.0f, props.width);
    props.height = std::max(1.0f, props.height);
    props.track_height = std::clamp(props.track_height, 1.0f, props.height);
    const float thumb_limit = std::max(1.0f, std::min(props.width, props.height));
    props.thumb_size = std::clamp(props.thumb_size, std::min(4.0f, thumb_limit), thumb_limit);
    if (props.radius >= 0.0f) {
        props.radius = std::clamp(props.radius, 0.0f, props.thumb_size * 0.5f);
    }
    return props;
}

float fraction(const SliderProps& props) {
    const float range = props.max - props.min;
    if (range <= 0.0f) return 0.0f;
    return std::clamp((props.value - props.min) / range, 0.0f, 1.0f);
}

float value_at(const SliderProps& props, float normalized_x) {
    const float range = props.max - props.min;
    float value = props.min + std::clamp(normalized_x, 0.0f, 1.0f) * range;
    if (props.step > 0.0f) {
        value = props.min + std::round((value - props.min) / props.step) * props.step;
    }
    return std::clamp(value, props.min, props.max);
}

} // namespace bamboo::slider::logic
