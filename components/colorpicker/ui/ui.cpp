#include <bamboo/component/entry.hpp>
#include <bamboo/components/colorpicker/ColorPickerApi.hpp>

namespace {

using namespace bamboo;

colorpicker::ColorPickerProps to_colorpicker_props(const Props& props) {
    colorpicker::ColorPickerProps out;
    out.value = props.string("value", out.value);
    out.width = static_cast<int>(props.number("width", static_cast<double>(out.width)));
    out.show_alpha = props.boolean("show_alpha", out.show_alpha);
    out.show_presets = props.boolean("show_presets", out.show_presets);
    out.compact = props.boolean("compact", out.compact);
    out.alpha = props.number("alpha", out.alpha);
    out.state_key = props.string("state_key", out.state_key);
    return out;
}

Element build_colorpicker(Ui& ui, const Props& props) {
    return colorpicker::build(ui, to_colorpicker_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(colorpicker, build_colorpicker)
