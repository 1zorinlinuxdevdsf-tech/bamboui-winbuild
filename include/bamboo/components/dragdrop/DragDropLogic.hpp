#pragma once
#include <bamboo/components/dragdrop/DragDropTypes.hpp>

namespace bamboo::dragdrop::logic {

// Normalizes mode/key/group: trims the strings, drops an empty key and turns an
// unknown mode into "both".
DragDropProps resolve(DragDropProps props);

// True when the resolved props make the box a draggable item.
bool is_source(const DragDropProps& props);
// True when the resolved props make the box a drop target.
bool is_target(const DragDropProps& props);

} // namespace bamboo::dragdrop::logic
