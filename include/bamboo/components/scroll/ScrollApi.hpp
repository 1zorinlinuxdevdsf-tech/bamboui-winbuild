#pragma once
#include <bamboo/component/props.hpp>
#include <bamboo/components/scroll/ScrollTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::scroll {

// Applies scroll behavior/options to any layout element (base, container, div).
void apply(Element& el, const ScrollProps& props);

// Builds a standalone vertical scrolling viewport. Add children with .child().
Element build(const ScrollProps& props);

// Parses the flat registry props shared by base, containers and scroll.
ScrollProps from_props(const Props& props, ScrollProps fallback = {});

} // namespace bamboo::scroll
