#pragma once
#include <bamboo/components/input/InputTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::field::syntax {

// Applies the field surface and its single-line text style.
void apply(Element& el, const InputProps& props);

} // namespace bamboo::field::syntax
