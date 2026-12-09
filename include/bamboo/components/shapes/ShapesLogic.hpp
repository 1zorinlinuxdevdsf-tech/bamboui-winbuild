#pragma once
#include <bamboo/components/shapes/ShapesTypes.hpp>

namespace bamboo::shapes::logic {

// Clamps sizes and thickness, keeps the angle inside one turn and pins the
// triangle to three sides. Pure: no GPU, no frame access.
ShapesProps resolve(ShapesProps props);

} // namespace bamboo::shapes::logic
