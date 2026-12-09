#include "IconUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/icon/IconApi.hpp>

namespace bamboo::icon::ui {

Element build(const IconProps& props) { return ::bamboo::icon::build(props); }

} // namespace bamboo::icon::ui

namespace {

using namespace bamboo;

icon::IconProps to_icon_props(const Props& props) {
    icon::IconProps out;
    out.name = props.string("name", out.name);
    out.size = static_cast<float>(props.number("size", out.size));
    out.color = props.string("color", out.color);
    return out;
}

Element build_icon(Ui&, const Props& props) {
    return icon::ui::build(to_icon_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(icon, build_icon)
