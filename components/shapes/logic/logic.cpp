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

#include <bamboo/components/shapes/ShapesLogic.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo::shapes::logic {

ShapesProps resolve(ShapesProps props) {
    props.width = std::max(0.0f, props.width);
    props.height = std::max(0.0f, props.height);
    props.thickness = std::max(0.0f, props.thickness);
    props.radius = std::max(0.0f, props.radius);
    props.sides = std::min(64, std::max(3, props.sides));

    // One turn is enough: 370 and 10 paint the same inclination.
    props.angle = std::fmod(props.angle, 360.0f);
    if (props.angle < 0.0f) props.angle += 360.0f;

    // A triangle is a polygon with three sides, whatever `sides` says.
    if (props.shape == Shape::Triangle) props.sides = 3;
    return props;
}

} // namespace bamboo::shapes::logic
