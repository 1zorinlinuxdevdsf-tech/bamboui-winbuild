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

// Panel card: a container holding inputs, a scroll view and tooltip buttons.

#include "cards.hpp"

#include <bamboo/components/tooltip/TooltipApi.hpp>

#include <string>

using namespace bamboo;

namespace text_example {

Element panel_card(Ui& ui) {
    const Theme& t = ui.theme();

    // A container is a normal Element: it can host inputs, buttons and
    // even another container. radius_tl/br override the uniform radius.
    Element panel = ui.components().create(
        "containers", ui,
        Props{}
            .set("padding", 12.0)
            .set("gap", 8.0)
            .set("background", "#0f0f0f")
            .set("border", false)
            .set("radius", 14.0)
            .set("radius_tl", 0.0)
            .set("radius_br", 0.0));
    panel.w(pct(100.0f));
    panel.child(ui.components().create(
        "input", ui,
        Props{}.set("name", "inside_panel").set("value", "Dentro del container")));
    panel.child(ui.components().create(
        "text", ui,
        Props{}.set("value", "Scroll interno · thumb 3 → 7 px").set("size", 11)));

    // Standalone scroll component: fixed viewport, left capsule bar, and
    // five rows that do not fit. The bar appears only because it overflows.
    Element scroll_demo = ui.components().create(
        "scroll", ui,
        Props{}
            .set("width", 220.0)
            .set("height", 82.0)
            .set("padding", 8.0)
            .set("gap", 6.0)
            .set("scrollbar_side", "left")
            .set("scrollbar_width", 3.0)
            .set("scrollbar_hover_width", 7.0)
            .set("scrollbar_color", "#ffffff")
            .set("scrollbar_track_color", "#2a2a2a"));
    for (int row = 0; row < 5; ++row) {
        scroll_demo.child(ui.components().create(
            "text", ui,
            Props{}
                .set("value", "Fila " + std::to_string(row + 1) +
                                  " · contenido que no cabe")
                .set("size", 12.0)));
    }
    panel.child(scroll_demo);

    Element panel_actions = ui.components().create(
        "containers", ui,
        Props{}
            .set("direction", "row")
            .set("gap", 8.0)
            .set("padding", 8.0)
            .set("background", "#1a1a1a")
            .set("radius", 8.0));
    panel_actions.wrap();
    const auto add_tooltip_button = [&](const char* label,
                                        tooltip::TooltipProps tip) {
        Element button = ui.components().create(
            "button", ui,
            Props{}
                .set("value", label)
                .set("height", 32.0)
                .set("border", false)
                .set("radius", 8.0));
        tooltip::attach(ui, button, tip, 0.0f, 8.0f);
        panel_actions.child(button);
    };

    tooltip::TooltipProps compact_tip;
    compact_tip.compact = true;
    compact_tip.value = "Tooltip compacto · borde suave";
    compact_tip.background = "#1a1a1a";
    compact_tip.border_color = "#3f3f3f";
    compact_tip.radius = 7.0f;
    add_tooltip_button("Pasa el ratón", compact_tip);

    tooltip::TooltipProps wide_tip;
    wide_tip.value = "Tooltip ancho · borde suave";
    wide_tip.width = 220.0f;
    wide_tip.size = 13.0f;
    wide_tip.padding_x = 12.0f;
    wide_tip.padding_y = 8.0f;
    wide_tip.background = "#1e1e1e";
    wide_tip.border_color = "#3f3f3f";
    wide_tip.radius = 10.0f;
    add_tooltip_button("Tooltip ancho", wide_tip);

    tooltip::TooltipProps capsule_tip;
    capsule_tip.compact = true;
    capsule_tip.value = "Tooltip cápsula";
    capsule_tip.background = "#181818";
    capsule_tip.border_color = "#444444";
    capsule_tip.radius = 999.0f;
    add_tooltip_button("Cápsula", capsule_tip);
    panel.child(panel_actions);

    Element card = card_surface(t);
    card.child(panel);
    return card;
}

} // namespace text_example
