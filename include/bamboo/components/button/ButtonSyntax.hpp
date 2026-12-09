#pragma once
#include <bamboo/components/button/ButtonTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::button::syntax {

// Applies the button surface, label alignment/offset and hover paint.
void apply(Element& el, const ButtonProps& props);

} // namespace bamboo::button::syntax
