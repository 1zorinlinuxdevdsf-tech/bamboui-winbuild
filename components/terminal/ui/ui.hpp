#pragma once
#include <bamboo/components/terminal/TerminalTypes.hpp>

namespace bamboo {
class Ui;
class Element;
}

namespace bamboo::terminal::ui {

Element build(Ui& ui, const Props& props);

} // namespace bamboo::terminal::ui