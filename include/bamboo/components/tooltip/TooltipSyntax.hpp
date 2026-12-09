#pragma once
#include <bamboo/components/tooltip/TooltipTypes.hpp>
#include <bamboo/ui/element.hpp>

#include <string_view>

namespace bamboo::tooltip::syntax {

FontWeight weight_from(std::string_view name);
void apply(Element& el, const TooltipProps& props);

} // namespace bamboo::tooltip::syntax
