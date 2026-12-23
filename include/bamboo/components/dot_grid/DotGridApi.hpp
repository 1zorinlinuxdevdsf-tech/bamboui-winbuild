#pragma once
#include <bamboo/components/dot_grid/DotGridLogic.hpp>
#include <bamboo/components/dot_grid/DotGridTypes.hpp>
#include <bamboo/ui/element.hpp>
#include <memory>

namespace bamboo::dotgrid {

struct DotGridBuild {
    Element element;
    std::shared_ptr<DotGridState> state;
};

// Builds a Canvas2D background that renders the DotGrid state each tick.
// Pointer/callbacks (hover/click) are wired on the returned element.
DotGridBuild build_with_state(const DotGridProps& props);
Element build(const DotGridProps& props);

} // namespace bamboo::dotgrid
