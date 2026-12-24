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

// Shapes card: squares, lines at any angle, triangles and polygons, all with a
// custom thickness. The typed API builds most of them; the last one goes
// through the registry to show the same component as plain props.

#include "cards.hpp"

#include <bamboo/components/shapes/ShapesApi.hpp>

using namespace bamboo;

namespace text_example {

namespace {

Element shape_row() {
    return div().flex().wrap().items_center().gap(8.0f).w(pct(100.0f));
}

shapes::ShapesProps block(shapes::Shape shape, float width, float height) {
    shapes::ShapesProps props;
    props.shape = shape;
    props.width = width;
    props.height = height;
    return props;
}

} // namespace

Element shapes_card(Ui& ui) {
    const Theme& t = ui.theme();

    Element card = card_surface(t);
    card.child(caption(
        ui, t, "Cuadrados, rayas con ángulo libre, triángulos y polígonos con grosor"));

    // Solid and outlined geometries, side by side.
    Element solids = shape_row();

    shapes::ShapesProps square = block(shapes::Shape::Square, 50.0f, 50.0f);
    square.radius = 8.0f;
    square.fill = "primary";
    solids.child(shapes::build(square));

    shapes::ShapesProps outline = block(shapes::Shape::Square, 50.0f, 50.0f);
    outline.radius = 8.0f;
    outline.fill = "none";
    outline.thickness = 3.0f;
    outline.stroke = "primary";
    solids.child(shapes::build(outline));

    shapes::ShapesProps triangle = block(shapes::Shape::Triangle, 56.0f, 50.0f);
    triangle.fill = "success";
    solids.child(shapes::build(triangle));

    shapes::ShapesProps triangle_line = block(shapes::Shape::Triangle, 56.0f, 50.0f);
    triangle_line.fill = "none";
    triangle_line.thickness = 2.0f;
    triangle_line.stroke = "success";
    solids.child(shapes::build(triangle_line));

    shapes::ShapesProps hexagon = block(shapes::Shape::Polygon, 54.0f, 54.0f);
    hexagon.sides = 6;
    hexagon.angle = 15.0f;
    hexagon.fill = "none";
    hexagon.thickness = 2.5f;
    hexagon.stroke = "fg";
    solids.child(shapes::build(hexagon));

    shapes::ShapesProps circle = block(shapes::Shape::Circle, 50.0f, 50.0f);
    circle.fill = "surface_alt";
    circle.thickness = 1.5f;
    circle.stroke = "border";
    solids.child(shapes::build(circle));

    card.child(solids);

    // One line per angle: horizontal, 25°, -20° and a thick diagonal.
    Element lines = shape_row();
    for (const float angle : {0.0f, 25.0f, -20.0f}) {
        shapes::ShapesProps line = block(shapes::Shape::Line, 112.0f, 34.0f);
        line.angle = angle;
        line.thickness = 3.0f;
        line.stroke = "fg";
        lines.child(shapes::build(line));
    }

    shapes::ShapesProps thick = block(shapes::Shape::Line, 112.0f, 34.0f);
    thick.angle = 32.0f;
    thick.thickness = 8.0f;
    thick.stroke = "primary";
    lines.child(shapes::build(thick));
    card.child(lines);

    // The registry path: same component, data only.
    Element registry_row = div().flex().items_center().gap(12.0f).w(pct(100.0f));
    registry_row.child(ui.components().create(
        "shapes", ui,
        Props{}
            .set("shape", "polygon")
            .set("sides", 8)
            .set("width", 64.0)
            .set("height", 64.0)
            .set("angle", 22.5)
            .set("thickness", 3.0)
            .set("fill", "none")
            .set("stroke", "primary")));
    registry_row.child(ui.components().create(
        "shapes", ui,
        Props{}
            .set("shape", "line")
            .set("width", 150.0)
            .set("height", 24.0)
            .set("angle", 12.0)
            .set("thickness", 2.0)
            .set("stroke", "success")));
    card.child(registry_row);

    return card;
}

} // namespace text_example
