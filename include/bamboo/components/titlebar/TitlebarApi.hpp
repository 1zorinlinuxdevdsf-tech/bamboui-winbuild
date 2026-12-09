#pragma once
#include <bamboo/components/titlebar/TitlebarTypes.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::titlebar {

Element build(const TitlebarProps& props);
Element build(const TitlebarProps& props, Ui& ui);

} // namespace bamboo::titlebar