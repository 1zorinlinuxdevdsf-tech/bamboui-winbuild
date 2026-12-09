#pragma once
#include <bamboo/components/containers/ContainersTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::containers {

// Returns a normal Element container, so callers can chain .child(...).
Element build(const ContainersProps& props);

} // namespace bamboo::containers
