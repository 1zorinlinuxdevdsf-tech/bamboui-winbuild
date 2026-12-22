#pragma once
#include <bamboo/components/shiny_text/ShinyTextTypes.hpp>
#include <bamboo/ui/element.hpp>
namespace bamboo {
class Ui;
}
namespace bamboo::shinytext {
// Port of React Bits ShinyText (https://reactbits.dev/text-animations/shiny-text).
// MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.
Element build(const ShinyTextProps& props, Ui* ui = nullptr);
}
