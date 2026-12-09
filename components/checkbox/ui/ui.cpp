#include "CheckboxUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/checkbox/CheckboxApi.hpp>

namespace bamboo::checkbox::ui {

Element build(const CheckboxProps& props) { return ::bamboo::checkbox::build(props); }

Element build(const CheckboxProps& props, Ui& ui) {
    return ::bamboo::checkbox::build(props, ui);
}

} // namespace bamboo::checkbox::ui

namespace {

using namespace bamboo;

checkbox::CheckboxProps to_checkbox_props(const Props& props) {
    checkbox::CheckboxProps out;
    out.checked = props.boolean("checked", out.checked);
    out.size = static_cast<float>(props.number("size", out.size));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.background = props.string("background", out.background);
    out.check = props.string("check", out.check);
    out.check_size = static_cast<float>(props.number("check_size", out.check_size));
    out.check_scale = static_cast<float>(props.number("check_scale", out.check_scale));
    out.check_color = props.string("check_color", out.check_color);
    out.disabled = props.boolean("disabled", out.disabled);
    return out;
}

Element build_checkbox(Ui& ui, const Props& props) {
    return checkbox::ui::build(to_checkbox_props(props), ui);
}

} // namespace

BAMBOO_COMPONENT_ENTRY(checkbox, build_checkbox)
