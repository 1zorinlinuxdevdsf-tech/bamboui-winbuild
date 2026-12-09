#include "InputUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/input/InputApi.hpp>

namespace bamboo::field::ui {

Element build(const InputProps& props) { return field::build(props); }

} // namespace bamboo::field::ui

namespace {

using namespace bamboo;

field::InputProps to_input_props(const Props& props) {
    field::InputProps out;
    out.name = props.string("name", out.name);
    out.value = props.string("value", out.value);
    out.placeholder = props.string("placeholder", out.placeholder);
    out.size = static_cast<float>(props.number("size", out.size));
    out.weight = props.string("weight", out.weight);
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.padding_x = static_cast<float>(props.number("padding_x", out.padding_x));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.border = static_cast<float>(props.number("border", out.border));
    out.border_width =
        static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.background = props.string("background", out.background);
    out.text_color = props.string("text_color", out.text_color);
    out.placeholder_color = props.string("placeholder_color", out.placeholder_color);
    out.focused = props.boolean("focused", out.focused);
    out.disabled = props.boolean("disabled", out.disabled);
    out.enable_select_all = props.boolean("enable_select_all", out.enable_select_all);
    out.enable_copy = props.boolean("enable_copy", out.enable_copy);
    out.enable_cut = props.boolean("enable_cut", out.enable_cut);
    out.enable_paste = props.boolean("enable_paste", out.enable_paste);
    out.shadow = shadow::from_props(props);
    return out;
}

Element build_input(Ui&, const Props& props) {
    return field::ui::build(to_input_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(input, build_input)
