#pragma once
#include <bamboo/components/overlay/OverlayTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo::overlay::syntax {

void apply(Element& el, const OverlayProps& props);

// Theme tokens plus #rgb/#rgba/#rrggbb/#rrggbbaa, shared with the layout
// strings of the manifest.
Color parse_color(std::string_view text, Color fallback);

} // namespace bamboo::overlay::syntax
