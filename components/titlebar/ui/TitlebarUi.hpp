#pragma once
#include <bamboo/components/titlebar/TitlebarApi.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::titlebar::ui {

Element build(const TitlebarProps& props);
Element build(Ui& ui, const TitlebarProps& props);

} // namespace bamboo::titlebar::ui