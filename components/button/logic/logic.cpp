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

#include <bamboo/components/button/ButtonLogic.hpp>

#include <algorithm>

namespace bamboo::button::logic {

ButtonProps resolve(ButtonProps props) {
    props.size = std::clamp(props.size, 1.0f, 512.0f);
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.padding_x = std::max(0.0f, props.padding_x);
    const auto side = [](float value) { return value < 0.0f ? -1.0f : value; };
    props.padding_left = side(props.padding_left);
    props.padding_right = side(props.padding_right);
    props.border_width = std::max(0.0f, props.border_width);
    if (props.radius < -1.0f) props.radius = -1.0f;
    return props;
}

} // namespace bamboo::button::logic
