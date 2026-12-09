#pragma once
#include <bamboo/components/button/ButtonTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::button {

// Builds a single-node button. Callers attach behaviour with Element::on_click.
Element build(const ButtonProps& props);

} // namespace bamboo::button
