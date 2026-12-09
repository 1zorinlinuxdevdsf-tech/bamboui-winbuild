#pragma once
#include <bamboo/components/dragdrop/DragDropTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo::dragdrop::syntax {

// Applies the box (padding, paint, radius) and the drag/drop flags.
void apply(Element& el, const DragDropProps& props);

// Only the flags: no box, no paint. This is what decorates an existing
// component without touching the layout its author chose.
void attach(Element& el, const DragDropProps& props);

// Theme tokens plus #rgb/#rgba/#rrggbb/#rrggbbaa, shared with the layout
// strings of the manifest.
Color parse_color(std::string_view text, Color fallback);

} // namespace bamboo::dragdrop::syntax
