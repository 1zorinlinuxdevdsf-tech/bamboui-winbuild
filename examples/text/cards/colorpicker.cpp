// Color picker card: advanced HSV selector, hex input and presets.

#include "cards.hpp"

#include <bamboo/components/colorpicker/ColorPickerApi.hpp>

using namespace bamboo;

namespace text_example {

Element colorpicker_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);

    card.child(caption(ui, t, "Color Picker · HSV, hex, alpha y presets"));

    colorpicker::ColorPickerProps props;
    props.value = ui.state().get_string("colorpicker_demo", "#808080");
    props.width = 320;
    props.show_alpha = true;
    props.show_presets = true;
    props.state_key = "colorpicker_demo";

    card.child(colorpicker::build(ui, props));
    return card;
}

} // namespace text_example
