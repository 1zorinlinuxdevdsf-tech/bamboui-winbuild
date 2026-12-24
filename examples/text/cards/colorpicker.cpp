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
    props.state_key = "colorpicker_demo";

    card.child(colorpicker::build(ui, props));
    return card;
}

} // namespace text_example
