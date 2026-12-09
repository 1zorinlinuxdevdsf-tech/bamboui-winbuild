#pragma once
#include <bamboo/component/props.hpp>
#include <bamboo/components/dragdrop/DragDropTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <functional>

namespace bamboo::dragdrop {

// A transparent box with the drag/drop behavior attached. Add whatever should
// travel with `.child(...)`.
Element build(const DragDropProps& props);

// The same behavior on an element that already exists, which is how any
// component — a button, a card, a whole panel — becomes a source or a target
// without being rebuilt or wrapped.
Element& apply(Element& node, const DragDropProps& props);

// Generic Props form, for the component registry.
Props to_props(const DragDropProps& props);

// Binds the drop callback on an element that already has the target configured
// (by `apply`, `build` or `Element::drop_target`).
Element& on_drop(Element& node, std::function<void(const DropEvent&)> handler);

} // namespace bamboo::dragdrop
