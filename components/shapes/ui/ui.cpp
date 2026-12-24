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

#include "ShapesUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/shapes/ShapesApi.hpp>

namespace bamboo::shapes::ui {

Element build(const ShapesProps& props) { return ::bamboo::shapes::build(props); }

} // namespace bamboo::shapes::ui

namespace {

using namespace bamboo;

shapes::Shape shape_from(std::string_view name) {
    if (name == "rect") return shapes::Shape::Rect;
    if (name == "line") return shapes::Shape::Line;
    if (name == "triangle") return shapes::Shape::Triangle;
    if (name == "polygon") return shapes::Shape::Polygon;
    if (name == "circle") return shapes::Shape::Circle;
    return shapes::Shape::Square;
}

shapes::ShapesProps to_shapes_props(const Props& props) {
    shapes::ShapesProps out;
    out.shape = shape_from(props.string("shape", "square"));
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.angle = static_cast<float>(props.number("angle", out.angle));
    out.thickness = static_cast<float>(props.number("thickness", out.thickness));
    out.sides = static_cast<int>(props.number("sides", out.sides));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.fill = props.string("fill", out.fill);
    out.stroke = props.string("stroke", out.stroke);
    return out;
}

Element build_shapes(Ui&, const Props& props) {
    return shapes::ui::build(to_shapes_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(shapes, build_shapes)
