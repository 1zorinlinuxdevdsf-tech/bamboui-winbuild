#pragma once
#include <bamboo/components/resize/ResizeTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
}

namespace bamboo::resize {

// Builds only the split bar. Place it between two flow siblings in a row or
// column; dragging it rebalances those siblings and leaves the bar fixed.
Element build(const ResizeProps& props);
Element build(const ResizeProps& props, Ui& ui);

} // namespace bamboo::resize
