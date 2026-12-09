#pragma once
#include <bamboo/components/select/SelectTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo {
class Ui;
} // namespace bamboo

namespace bamboo::select::ui {

Element build(Ui& ui, const SelectProps& props);

} // namespace bamboo::select::ui
