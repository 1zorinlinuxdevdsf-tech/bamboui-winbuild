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

// Buttons card: every manifest prop of the button component, once.

#include "cards.hpp"

using namespace bamboo;

namespace text_example {

Element buttons_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element actions = div().flex_col().gap(8.0f).w(pct(100.0f));

    // Buttons: every manifest prop appears at least once. `compact` only
    // reduces the chrome (height and horizontal padding); `size` is always
    // the typography size, so labels stay legible in shorter buttons.
    const auto add_section = [&](const char* title) {
        Element heading = ui.components().create(
            "text", ui,
            Props{}.set("value", title).set("size", 11.0).set("weight", "semibold"));
        heading.text_color(t.fg_muted);
        actions.child(heading);
    };
    const auto add_row = [&]() {
        Element row = div().flex().wrap().gap(6.0f).justify_center();
        actions.child(row);
        return row;
    };
    const auto add_action = [&ui](Element& row, const char* label, Props props) {
        props.set("value", label);
        row.child(ui.components().create("button", ui, props));
    };

    add_section("Borde y superficie");
    Element border_row_one = add_row();
    add_action(border_row_one, "Sin borde",
               Props{}
                   .set("compact", true)
                   .set("border", false)
                   .set("background", "#202020"));
    add_action(border_row_one, "Borde 1", Props{}.set("compact", true));
    add_action(border_row_one, "Borde 2",
               Props{}
                   .set("compact", true)
                   .set("border_width", 2.0)
                   .set("border_color", "#ffffff")
                   .set("radius", 8.0));
    Element border_row_two = add_row();
    add_action(border_row_two, "Borde 3",
               Props{}
                   .set("compact", true)
                   .set("border_width", 3.0)
                   .set("border_color", "#ffffff")
                   .set("radius", 12.0));
    add_action(border_row_two, "Fantasma",
               Props{}
                   .set("compact", true)
                   .set("border", false)
                   .set("background", "transparent")
                   .set("hover_background", "#242424"));
    add_action(border_row_two, "Outline",
               Props{}
                   .set("compact", true)
                   .set("background", "transparent")
                   .set("border_width", 1.0)
                   .set("border_color", "#ffffff")
                   .set("radius", 8.0));

    add_section("Forma y énfasis");
    Element shape_row = add_row();
    add_action(shape_row, "Cuadrado", Props{}.set("compact", true).set("radius", 0.0));
    add_action(shape_row, "Redondeado", Props{}.set("compact", true).set("radius", 8.0));
    add_action(shape_row, "Píldora",
               Props{}.set("compact", true).set("radius", 999.0));
    add_action(shape_row, "Cápsula",
               Props{}
                   .set("radius", 999.0)
                   .set("padding_x", 14.0));
    add_action(shape_row, "Énfasis",
               Props{}
                   .set("compact", true)
                   .set("border", false)
                   .set("background", "#f5f5f5")
                   .set("text_color", "#0b0b0b")
                   .set("hover_background", "#d4d4d4")
                   .set("radius", 6.0));

    Element borderless_shape_row = add_row();
    add_action(borderless_shape_row, "Redondeado sin borde",
               Props{}
                   .set("compact", true)
                   .set("border", false)
                   .set("background", "#202020")
                   .set("radius", 8.0));
    add_action(borderless_shape_row, "Píldora sin borde",
               Props{}
                   .set("compact", true)
                   .set("border", false)
                   .set("background", "#202020")
                   .set("radius", 999.0));
    add_action(borderless_shape_row, "Cápsula sin borde",
               Props{}
                   .set("border", false)
                   .set("background", "#202020")
                   .set("padding_x", 18.0)
                   .set("radius", 999.0));

    add_section("Tamaño y densidad");
    Element size_row = add_row();
    add_action(size_row, "Normal", Props{});
    add_action(size_row, "Compacto", Props{}.set("compact", true));
    add_action(size_row, "24 px",
               Props{}.set("compact", true).set("height", 24.0));
    add_action(size_row, "Natural",
               Props{}.set("compact", true).set("height", 0.0));
    Element width_row = add_row();
    add_action(width_row, "Fijo 120",
               Props{}.set("compact", true).set("width", 120.0).set("radius", 8.0));
    add_action(width_row, "Ancho 180",
               Props{}
                   .set("width", 180.0)
                   .set("padding_x", 24.0)
                   .set("radius", 8.0));
    add_action(width_row, "Aire 28",
               Props{}
                   .set("padding_x", 28.0)
                   .set("radius", 8.0));

    Element shape_row_two = add_row();
    add_action(shape_row_two, "Radio tema",
               Props{}.set("compact", true).set("radius", -1.0));

    add_section("Alineación y tipografía");
    Element align_row = add_row();
    add_action(align_row, "Izquierda",
               Props{}
                   .set("compact", true)
                   .set("align", "left")
                   .set("text_x", 10.0)
                   .set("width", 120.0)
                   .set("radius", 8.0));
    add_action(align_row, "Derecha",
               Props{}
                   .set("compact", true)
                   .set("align", "right")
                   .set("text_x", -10.0)
                   .set("width", 120.0)
                   .set("radius", 8.0));
    add_action(align_row, "Arriba",
               Props{}
                   .set("align", "top")
                   .set("height", 44.0)
                   .set("width", 84.0)
                   .set("text_y", 2.0)
                   .set("radius", 8.0));
    add_action(align_row, "Abajo",
               Props{}
                   .set("align", "bottom")
                   .set("height", 44.0)
                   .set("width", 84.0)
                   .set("text_y", -2.0)
                   .set("radius", 8.0));

    Element type_row = add_row();
    add_action(type_row, "Texto 17",
               Props{}.set("compact", true).set("size", 17.0).set("radius", 8.0));
    add_action(type_row, "Texto 13",
               Props{}
                   .set("compact", true)
                   .set("size", 13.0)
                   .set("weight", "regular")
                   .set("radius", 8.0));
    add_action(type_row, "Bold 15",
               Props{}
                   .set("compact", true)
                   .set("size", 15.0)
                   .set("weight", "bold")
                   .set("radius", 8.0));
    add_action(type_row, "Medium 15",
               Props{}
                   .set("compact", true)
                   .set("size", 15.0)
                   .set("weight", "medium")
                   .set("radius", 8.0));

    add_section("Hover");
    Element hover_row = add_row();
    add_action(hover_row, "Hover custom",
               Props{}
                   .set("compact", true)
                   .set("background", "#202020")
                   .set("border_color", "#555555")
                   .set("hover_background", "#f5f5f5")
                   .set("hover_text_color", "#0b0b0b")
                   .set("hover_border_color", "#ffffff")
                   .set("radius", 8.0));
    add_action(hover_row, "Sin hover",
               Props{}
                   .set("compact", true)
                   .set("hover", false)
                   .set("background", "#202020")
                   .set("border_color", "#555555")
                   .set("radius", 8.0));
    add_action(hover_row, "Primary",
               Props{}
                   .set("compact", true)
                   .set("border", false)
                   .set("background", "primary")
                   .set("text_color", "primary_fg")
                   .set("radius", 8.0));
    add_action(hover_row, "Danger",
               Props{}
                   .set("compact", true)
                   .set("border", false)
                   .set("background", "danger")
                   .set("text_color", "bg")
                   .set("radius", 8.0));
    add_action(hover_row, "Success",
               Props{}
                   .set("compact", true)
                   .set("border", false)
                   .set("background", "success")
                   .set("text_color", "bg")
                   .set("radius", 8.0));

    Element card = card_surface(t);
    card.child(actions);
    return card;
}

} // namespace text_example
