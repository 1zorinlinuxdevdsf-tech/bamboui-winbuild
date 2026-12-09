#pragma once
#include <bamboo/components/checkbox/CheckboxTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
}

namespace bamboo::checkbox::ui {

Element build(const CheckboxProps& props);
Element build(const CheckboxProps& props, Ui& ui);

} // namespace bamboo::checkbox::ui
