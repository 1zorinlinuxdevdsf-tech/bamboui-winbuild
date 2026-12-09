#pragma once
#include <bamboo/components/titlebar/TitlebarApi.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::titlebar::ui {

Element build(Ui& ui, const TitlebarProps& props);

} // namespace bamboo::titlebar::ui