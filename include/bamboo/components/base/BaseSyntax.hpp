#pragma once
#include <bamboo/components/base/BaseTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::base::syntax {

// Applies the surface style (theme background, full size, column layout,
// padding, gap) onto an element. Presets stay inside the component.
void apply(Element& el, const BaseProps& props);

} // namespace bamboo::base::syntax
