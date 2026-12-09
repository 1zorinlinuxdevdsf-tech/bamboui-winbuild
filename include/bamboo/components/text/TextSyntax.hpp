#pragma once
#include <bamboo/components/text/TextTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::txt::syntax {

// Applies every TextProps field onto an element's style block. The text
// component owns this mapping; the core only exposes generic style setters
// (`text_size`, `font_weight`, `text_wrap`, ...) on Element.
void apply(Element& el, const TextProps& props);

} // namespace bamboo::txt::syntax
