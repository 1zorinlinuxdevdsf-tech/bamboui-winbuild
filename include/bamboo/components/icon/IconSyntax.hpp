#pragma once
#include <bamboo/components/icon/IconTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::icon::syntax {

// Applies size and tint. The SVG itself is attached by the API layer.
void apply(Element& el, const IconProps& props);

} // namespace bamboo::icon::syntax
