#pragma once
#include <bamboo/components/input/InputTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::field::ui {

// Builds the field from typed props; kept separate so other components can
// compose an input without going through the registry.
Element build(const InputProps& props);

} // namespace bamboo::field::ui
