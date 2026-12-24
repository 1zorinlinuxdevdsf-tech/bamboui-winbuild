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

#include <bamboo/components/overlay/OverlayLogic.hpp>

#include <algorithm>

namespace bamboo::overlay::logic {

OverlayProps resolve(OverlayProps props) {
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    props.opacity = std::clamp(props.opacity, 0.0f, 1.0f);
    props.border_width = std::max(0.0f, props.border_width);

    // A scrim is a whole-window surface: it must never collapse to nothing, and
    // an inset large enough to invert the box is a typo, not a design.
    props.inset = std::clamp(props.inset, -4096.0f, 4096.0f);

    // -1 is the "uniform radius" sentinel for the per-corner values.
    props.radius = std::max(-1.0f, props.radius);
    props.radius_tl = std::max(-1.0f, props.radius_tl);
    props.radius_tr = std::max(-1.0f, props.radius_tr);
    props.radius_br = std::max(-1.0f, props.radius_br);
    props.radius_bl = std::max(-1.0f, props.radius_bl);

    if (props.index < 0) props.index = 0;
    return props;
}

} // namespace bamboo::overlay::logic
