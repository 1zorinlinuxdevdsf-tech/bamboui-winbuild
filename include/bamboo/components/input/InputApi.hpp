#pragma once
#include <bamboo/components/input/InputTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::field {

// Builds a default input field. The default styling belongs to this component;
// callers only provide values and optional style overrides.
Element build(const InputProps& props);

} // namespace bamboo::field
