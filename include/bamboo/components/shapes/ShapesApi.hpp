#pragma once
#include <bamboo/components/shapes/ShapesTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::shapes {

// Returns a normal Element, so callers can chain layout helpers on top. The
// node paints itself through Element::shape, which the core renderer knows how
// to draw without extra geometry.
Element build(const ShapesProps& props);

} // namespace bamboo::shapes
