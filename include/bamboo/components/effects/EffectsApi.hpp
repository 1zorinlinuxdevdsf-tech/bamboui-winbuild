#pragma once
#include <bamboo/ui/element.hpp>

namespace bamboo::effects {

// Applies a backdrop blur to an element: everything painted behind it is
// blurred and blended back before its own content. `sigma` is the gaussian
// standard deviation in logical px; the mask fades the effect out vertically
// between `mask_top` and `mask_bottom` (0..1 of the element height). Equal
// mask stops disable the mask.
Element& blur(Element& element, float sigma, float mask_top = 0.0f,
              float mask_bottom = 1.0f);

} // namespace bamboo::effects
