#pragma once
#include <bamboo/components/switch/SwitchTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
}

namespace bamboo::toggle::ui {

Element build(const SwitchProps& props);
Element build(const SwitchProps& props, Ui& ui);

} // namespace bamboo::toggle::ui
