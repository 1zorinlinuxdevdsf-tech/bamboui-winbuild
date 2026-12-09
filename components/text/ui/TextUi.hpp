#pragma once
#include <bamboo/components/text/TextTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::txt::ui {

// Builds a text node from data (used by the factory and by other components).
Element build(const TextProps& props);

} // namespace bamboo::txt::ui
