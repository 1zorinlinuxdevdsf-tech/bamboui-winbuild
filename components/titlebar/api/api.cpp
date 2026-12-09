#include <bamboo/components/titlebar/TitlebarApi.hpp>
#include <bamboo/components/titlebar/TitlebarLogic.hpp>
#include <bamboo/components/titlebar/TitlebarTypes.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::titlebar {

namespace logic { TitlebarProps resolve(TitlebarProps props); }
namespace ui { Element build(const TitlebarProps& props); Element build(Ui& ui, const TitlebarProps& props); }

Element build(const TitlebarProps& props) {
    return ui::build(logic::resolve(props));
}

Element build(const TitlebarProps& props, Ui& ui) {
    return ui::build(ui, logic::resolve(props));
}

} // namespace bamboo::titlebar