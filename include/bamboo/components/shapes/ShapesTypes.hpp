#pragma once
#include <string>

namespace bamboo::shapes {

// Geometry the component knows how to paint. Every one of them is drawn by the
// same analytic pass, so none of them is more expensive than another.
enum class Shape {
    Square,   // equal sides, optional corner radius
    Rect,     // width x height, optional corner radius
    Line,     // straight or diagonal, any angle
    Triangle, // regular polygon with three sides
    Polygon,  // regular polygon with `sides` sides
    Circle,
};

struct ShapesProps {
    Shape shape = Shape::Square;
    float width = 96.0f;
    float height = 96.0f;
    // Degrees, clockwise on screen. Inclination for lines, rotation for
    // polygons and circles' bounding box.
    float angle = 0.0f;
    // Stroke width. Lines use it as their own width; anything else paints it as
    // a ring inside the outline. Zero fills the shape completely.
    float thickness = 0.0f;
    // Regular polygons only; a triangle is always 3.
    int sides = 5;
    // Corner radius for squares and rects; ignored by the other shapes.
    float radius = 0.0f;
    // Empty means the theme's foreground color. "none" leaves no interior, which
    // is how an outline-only shape is expressed.
    std::string fill{};
    // Empty means the theme's primary color. Only painted when thickness > 0.
    std::string stroke{};
};

} // namespace bamboo::shapes
