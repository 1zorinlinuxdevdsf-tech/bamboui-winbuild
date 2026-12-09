#pragma once
#include <bamboo/components/button/ButtonTypes.hpp>
#include <bamboo/components/select/SelectTypes.hpp>
#include <bamboo/ui/color.hpp>

#include <string_view>

namespace bamboo::select::syntax {

// Parses "#rrggbb", "#rgb", theme tokens ("surface", "primary", ...) or an
// empty string, which resolves to `fallback`.
Color color(std::string_view value, Color fallback);

// The trigger is a button, so it keeps the button's hover paint and outline.
button::ButtonProps trigger_button(const SelectProps& props);

} // namespace bamboo::select::syntax
