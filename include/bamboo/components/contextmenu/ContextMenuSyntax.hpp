#pragma once
#include <bamboo/components/button/ButtonTypes.hpp>
#include <bamboo/components/contextmenu/ContextMenuTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo::menu::syntax {

// Parses "#rrggbb", "#rgb", theme tokens ("surface", "primary", ...) or an
// empty string, which resolves to `fallback`.
Color color(std::string_view value, Color fallback);

// Panel chrome: box, padding, gap, background, outline and radius.
void apply(Element& el, const ContextMenuProps& props);

// The internal button of one row. Rows are real buttons, so they keep the
// component's outline, radius and hover paint.
button::ButtonProps item_button(const ContextMenuProps& menu, const ResolvedItem& item,
                                float width);

} // namespace bamboo::menu::syntax
