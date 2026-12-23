#pragma once
#include <bamboo/components/shiny_text/ShinyTextLogic.hpp>
#include <bamboo/components/shiny_text/ShinyTextTypes.hpp>
#include <bamboo/ui/element.hpp>
namespace bamboo {
class Ui;
}
namespace bamboo::shinytext {
// Initial gradient (entry position, or solid when disabled) used before the
// timer advances and for static/headless use.
Gradient initial_gradient(const ShinyTextProps& props);
Element build(const ShinyTextProps& props, Ui* ui = nullptr);
}
