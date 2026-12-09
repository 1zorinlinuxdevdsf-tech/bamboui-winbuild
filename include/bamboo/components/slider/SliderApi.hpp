#pragma once
#include <bamboo/components/slider/SliderTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::slider {

// Builds a draggable horizontal or vertical slider.
Element build(const SliderProps& props);

} // namespace bamboo::slider
