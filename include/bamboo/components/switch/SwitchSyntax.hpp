#pragma once
#include <bamboo/components/switch/SwitchTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo::toggle::syntax {

// Parses "#rrggbb", "#rgb", theme tokens ("surface", "primary", ...) or an
// empty string, which resolves to `fallback`.
Color color(std::string_view value, Color fallback);

// Applies the track chrome: size, radius, background, border and the dimmed
// look of a disabled control.
void apply(Element& el, const SwitchProps& props);

// Colors of the thumb and of the content inside it, resolved against `checked`.
Color thumb_color(const SwitchProps& props);
Color content_color(const SwitchProps& props);

} // namespace bamboo::toggle::syntax
