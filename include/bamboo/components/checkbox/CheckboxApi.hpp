#pragma once
#include <bamboo/component/props.hpp>
#include <bamboo/components/checkbox/CheckboxTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string>
#include <string_view>

namespace bamboo {
class Ui;
}

namespace bamboo::checkbox {

// Builds a square checkmark box. The tick is a child node rendered through the
// icon atlas, so it keeps its resolution at any scale and accepts any SVG.
Element build(const CheckboxProps& props);

// Host-aware form: the tick plays the clip the component binds to its "state"
// role in data/component.json. Without a Ui the tick appears instantly.
Element build(const CheckboxProps& props, Ui& ui);

// Resolves `check` the same way the icon component does: a raw "<svg ...>"
// string wins, then an icon-pack name, then the built-in tick.
std::string check_svg(std::string_view check);

// Generic Props form used by ComponentRegistry.
Props to_props(const CheckboxProps& props);

} // namespace bamboo::checkbox
