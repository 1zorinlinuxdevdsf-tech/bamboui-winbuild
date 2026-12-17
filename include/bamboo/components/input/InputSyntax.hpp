#pragma once
#include <bamboo/components/input/InputTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::field::syntax {

// Applies the field surface to `root` and the single-line text style and
// padding to the editable `editor` child.
void apply(Element& root, Element& editor, const InputProps& props);

} // namespace bamboo::field::syntax
