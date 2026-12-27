// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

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
    props.show_preview = true;
    // Neutral default presets in a tidy 6-column grid; every part is optional.
    props.style.preset_columns = 6;
    props.style.preset_swatch_size = 22.0f;
    // Native BamboUI styling: per-corner radii, border gradient and a layered
    // shadow stack on the panel, plus a tighter shadow stack on the field thumb.
    props.style.panel.corners.tl = 16.0f;
    props.style.panel.corners.tr = 16.0f;
    props.style.panel.corners.br = 12.0f;
    props.style.panel.corners.bl = 12.0f;
    props.style.panel.border_gradient =
        colorpicker::make_gradient("primary", "#8a9a6b", 135.0f);
    ShadowLayer soft;
    soft.dy = 8.0f;
    soft.blur = 22.0f;
    soft.spread = -2.0f;
    ShadowLayer crisp;
    crisp.dy = 2.0f;
    crisp.blur = 4.0f;
    crisp.intensity = 0.8f;
    props.style.panel.shadow_layers = std::vector<ShadowLayer>{soft, crisp};
    props.style.gradient_thumb.shadow_layers = std::vector<ShadowLayer>{crisp};
    props.state_key = "colorpicker_demo";

    card.child(colorpicker::build(ui, props));
    return card;
}

} // namespace text_example
