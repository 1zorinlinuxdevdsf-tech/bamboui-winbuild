#pragma once
#include <bamboo/components/multilineinput/MultiLineInputTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::multilineinput::syntax {

// Applies the shared input surface to `root`, the wrapping text style to
// `editor`, and the small diagonal grip style to `grip`.
void apply(Element& root, Element& editor, Element& grip,
           const MultilineInputProps& props);

} // namespace bamboo::multilineinput::syntax
