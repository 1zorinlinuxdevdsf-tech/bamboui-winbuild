#pragma once
#include <bamboo/components/checkbox/CheckboxTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo::checkbox::syntax {

// Parses "#rrggbb", "#rgb", theme tokens ("surface", "primary", ...) or an
// empty string, which resolves to `fallback`.
Color color(std::string_view value, Color fallback);

// Applies the box chrome: square size, radius, background, border and the
// dimmed look of a disabled control.
void apply(Element& el, const CheckboxProps& props);

} // namespace bamboo::checkbox::syntax
