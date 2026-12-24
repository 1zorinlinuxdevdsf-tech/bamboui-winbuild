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

// Context menu card: the panel chrome (outline, per-corner radius), rows drawn
// by the button component with an SVG anywhere inside them, and selects that
// deploy that same panel from a trigger.

#include "cards.hpp"

#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/select/SelectApi.hpp>

#include <node_modules/@proicons/react>

#include <algorithm>

using namespace bamboo;

namespace text_example {

Element contextmenu_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Menú contextual · contorno, radio y botones con SVG"));

    const bool menu_open = ui.state().get_bool("ctx_open", false);
    const float menu_x = ui.state().get_float("ctx_x", 0.0f);
    const float menu_y = ui.state().get_float("ctx_y", 0.0f);
    const std::string last_action = ui.state().get_string("menu_last", "ninguna");
    const std::string preset = ui.state().get_string("select_preset", "home");
    const std::string density = ui.state().get_string("select_density", "compact");

    // The real thing: a right click on the zone below opens this menu where the
    // pointer is. Thin outline, small radius (rounded, not a pill, not square).
    menu::ContextMenuProps panel;
    panel.width = 196.0f;
    panel.padding = 4.0f;
    panel.gap = 2.0f;
    panel.radius = 7.0f;
    panel.border_width = 1.0f;
    panel.border_color = "#3c3c3c";
    panel.item_height = 30.0f;
    panel.item_padding = 6.0f;
    panel.item_radius = 5.0f;
    panel.item_icon_size = 14.0f;
    panel.item_icon_gap = 8.0f;
    panel.item_hover_background = "#2a2a2a";

    menu::MenuItem new_file;
    new_file.label = "Nuevo archivo";
    new_file.value = "new";
    new_file.icon = icons::read_svg(icons::proicons::folder.path);
    new_file.on_select = [&ui] {
        ui.state().set_string("menu_last", "Nuevo archivo");
        ui.state().set_bool("ctx_open", false);
    };
    panel.items.push_back(new_file);

    // The SVG goes wherever the row asks for it, not only at the start.
    menu::MenuItem favourite;
    favourite.label = "Favorito";
    favourite.value = "favourite";
    favourite.icon = icons::read_svg(icons::proicons::heart.path);
    favourite.icon_position = "end";
    favourite.on_select = [&ui] {
        ui.state().set_string("menu_last", "Favorito");
        ui.state().set_bool("ctx_open", false);
    };
    panel.items.push_back(favourite);

    menu::MenuItem more;
    more.label = "Más acciones";
    more.value = "more";
    more.icon = icons::read_svg(icons::proicons::grid_dots.path);
    more.on_select = [&ui] {
        ui.state().set_string("menu_last", "Más acciones");
        ui.state().set_bool("ctx_open", false);
    };
    panel.items.push_back(more);

    // Grouping hairline and a danger row: the two things a Scrakk menu uses
    // to separate "Eliminar" from the safe actions.
    menu::MenuItem separator;
    separator.separator = true;
    panel.items.push_back(separator);

    menu::MenuItem remove;
    remove.label = "Eliminar";
    remove.value = "delete";
    remove.danger = true;
    remove.enabled = false;
    panel.items.push_back(remove);

    // The zone owns the gesture and reserves the height the panel needs, so an
    // open menu is never cut by the card's edge.
    constexpr float kZoneH = 200.0f;
    constexpr float kMenuH = 145.0f; // 4 * 30 + 9 + 2 * 4 + 4 * 2
    Element zone = div()
                       .flex_col()
                       .justify_center()
                       .w(px(kCardInner))
                       .h(px(kZoneH))
                       .bg(t.surface_alt)
                       .border(1.0f, t.border)
                       .rounded(10.0f);

    Element hint = ui.components().create(
        "text", ui,
        Props{}
            .set("value", menu_open ? "Menú abierto · elige una opción"
                                    : "Click derecho en esta zona")
            .set("size", 12.0)
            .set("align", "center"));
    hint.text_color(t.fg_muted);
    zone.child(hint);

    zone.on_right_click([&ui](float x, float y) {
        ui.state().set_float("ctx_x", x);
        ui.state().set_float("ctx_y", y);
        ui.state().set_bool("ctx_open", true);
    });

    if (menu_open) {
        // Keep the panel inside the zone: it opens at the pointer unless that
        // would push it out of the reserved space.
        const float x = std::clamp(menu_x, 0.0f, kCardInner - panel.width);
        const float y = std::clamp(menu_y, 0.0f, kZoneH - kMenuH);
        Element panel_el = menu::build(panel);
        panel_el.absolute().left(x).top(y).index(kOverlayIndex);
        // A press anywhere else drops the menu, and the press still reaches the
        // target under the pointer.
        panel_el.on_click_outside([&ui] {
            ui.state().set_bool("ctx_open", false);
            ui.request_repaint();
        });
        zone.child(panel_el);
    }

    card.child(zone);

    Element status = ui.components().create(
        "text", ui,
        Props{}.set("value", "Última acción: " + last_action).set("size", 11.0));
    status.text_color(t.fg_muted);
    card.child(status);

    // A select is that same menu behind a button.
    select::SelectProps presets;
    presets.name = "preset";
    presets.value = preset;
    presets.placeholder = "Elige un preset";
    presets.width = 236.0f;
    presets.radius = 10.0f;
    presets.chevron = icons::read_svg(icons::proicons::chevron_down.path);
    presets.chevron_color = "fg_muted";
    presets.menu.width = 236.0f;
    presets.menu.radius = 12.0f;
    presets.menu.item_icon_size = 16.0f;
    presets.menu.item_icon_gap = 10.0f;
    presets.on_change = [&ui](std::string value) {
        ui.state().set_string("select_preset", value);
    };

    menu::MenuItem home_option;
    home_option.label = "Casa";
    home_option.value = "home";
    home_option.icon = icons::read_svg(icons::proicons::home.path);
    presets.menu.items.push_back(home_option);

    menu::MenuItem work_option;
    work_option.label = "Trabajo";
    work_option.value = "work";
    work_option.icon = icons::read_svg(icons::proicons::person.path);
    presets.menu.items.push_back(work_option);

    menu::MenuItem favourite_option;
    favourite_option.label = "Favoritos";
    favourite_option.value = "favourite";
    favourite_option.icon = icons::read_svg(icons::proicons::heart.path);
    presets.menu.items.push_back(favourite_option);

    card.child(select::build(ui, presets));

    // The same control with a square, borderless panel and outlined rows: the
    // trigger and the menu are configured independently.
    select::SelectProps flat;
    flat.name = "density";
    flat.value = density;
    flat.placeholder = "Densidad";
    flat.width = 236.0f;
    flat.height = 36.0f;
    flat.radius = 0.0f;
    flat.border_width = 2.0f;
    flat.border_color = "#4a4a4a";
    flat.menu.radius = 0.0f;
    flat.menu.border = false;
    flat.menu.padding = 0.0f;
    flat.menu.gap = 0.0f;
    flat.menu.item_radius = 0.0f;
    flat.menu.item_border = true;
    flat.menu.item_border_width = 1.0f;
    flat.selected_background = "#2a2a2a";
    flat.on_change = [&ui](std::string value) {
        ui.state().set_string("select_density", value);
    };

    menu::MenuItem compact_option;
    compact_option.label = "Compacto";
    compact_option.value = "compact";
    flat.menu.items.push_back(compact_option);

    menu::MenuItem roomy_option;
    roomy_option.label = "Cómodo";
    roomy_option.value = "roomy";
    flat.menu.items.push_back(roomy_option);

    card.child(select::build(ui, flat));

    // Room under the card so nothing opened near its edge is clipped.
    card.child(div().h(px(24.0f)));

    return card;
}

} // namespace text_example
