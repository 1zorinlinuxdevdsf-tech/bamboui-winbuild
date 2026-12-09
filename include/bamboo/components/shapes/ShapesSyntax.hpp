#pragma once
#include <bamboo/components/shapes/ShapesTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::shapes::syntax {

// Writes size, radius and the shape paint into the element.
void apply(Element& el, const ShapesProps& props);

} // namespace bamboo::shapes::syntax
