#pragma once
#include <bamboo/component/props.hpp>
#include <bamboo/components/contextmenu/ContextMenuTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string>
#include <string_view>

namespace bamboo::menu {

// Builds the panel. Position it yourself with Element::absolute()/index(), or
// let select::build() place it under a trigger.
Element build(const ContextMenuProps& props);

// Resolves `icon` like the icon component: a raw "<svg ...>" string wins, then
// an icon-pack name, then an empty string.
std::string icon_svg(std::string_view icon);

// Generic Props form used by ComponentRegistry. Items are typed C++ data, so a
// registry-built panel carries the chrome and no rows.
Props to_props(const ContextMenuProps& props);

} // namespace bamboo::menu
