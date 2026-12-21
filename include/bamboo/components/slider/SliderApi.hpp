#pragma once
#include <bamboo/components/slider/SliderTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
}

namespace bamboo::slider {

// Builds a draggable horizontal or vertical slider.
Element build(const SliderProps& props);

// Host-aware form: the thumb glides with the manifest's "state" clip and
// plays the "hover_thumb"/"press_thumb" motion clips. Without Ui it is static.
Element build(const SliderProps& props, Ui& ui);

} // namespace bamboo::slider
