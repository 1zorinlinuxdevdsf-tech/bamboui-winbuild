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

// Shadow card: one shadow system, five components, and every knob on show —
// direction, dispersion per axis, intensity, opacity and color. The geometry
// always comes from the component's own box and radii.

#include "cards.hpp"

#include <bamboo/components/button/ButtonApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/input/InputApi.hpp>
#include <bamboo/components/select/SelectApi.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <bamboo/components/tooltip/TooltipApi.hpp>

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>

using namespace bamboo;

namespace text_example {

Element shadows_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Sombras · dirección, dispersión, intensidad y opacidad"));

    const bool menu_open = ui.state().get_bool("shadow_menu_open", false);
    const float menu_dx = ui.state().get_float("shadow_menu_dx", 0.0f);
    const float menu_dy = ui.state().get_float("shadow_menu_dy", 10.0f);
    const float menu_intensity = ui.state().get_float("shadow_menu_intensity", 1.7f);
    const float menu_opacity = ui.state().get_float("shadow_menu_opacity", 0.85f);

    // 1 · Button host: a normal button, and a long-press button owned by it.
    // Both are separate components that share the shadow, the radius and the
    // darkness — the only difference is their own box.
    button::ButtonProps host;
    host.value = "Host";
    host.width = kCardInner;
    host.height = 40.0f;
    host.radius = 10.0f;
    card.child(button::build(host));

    // 2 · Input: upward. A negative dy lifts the halo over the field, and the
    // blur decides how far it reaches.
    field::InputProps above;
    above.name = "shadow_field";
    above.placeholder = "Arriba · dy -8, blur 18";
    above.height = 40.0f;
    above.shadow.enabled = true;
    above.shadow.dy = -8.0f;
    above.shadow.blur = 18.0f;
    card.child(field::build(above));

    // 3 · Select: the trigger keeps the small preset; the deployed panel pushes
    // its shadow down and out, which is what separates it from the page.
    select::SelectProps picker;
    picker.name = "shadow_picker";
    picker.value = ui.state().get_string("shadow_picker", "md");
    picker.width = kCardInner;
    picker.height = 40.0f;
    picker.radius = 10.0f;
    picker.shadow.enabled = true;
    picker.shadow.preset = "sm";
    picker.menu.width = kCardInner;
    picker.menu.shadow.enabled = true;
    picker.menu.shadow.dy = 12.0f;
    picker.menu.shadow.blur = 26.0f;
    picker.menu.shadow.spread = 2.0f;
    picker.menu.shadow.intensity = 1.3f;
    picker.on_change = [&ui](std::string value) {
        ui.state().set_string("shadow_picker", value);
    };
    for (const char* option : {"sm", "md", "lg"}) {
        menu::MenuItem item;
        item.label = std::string("Sombra ") + option;
        item.value = option;
        picker.menu.items.push_back(item);
    }
    card.child(select::build(ui, picker));

    // 4 · Context menu: a dense shadow with its own color and a lower opacity.
    constexpr float kZoneH = 128.0f;
    constexpr float kMenuH = 3.0f * 30.0f + 2.0f * 4.0f + 2.0f * 2.0f;

    Element zone = div()
                       .flex_col()
                       .justify_center()
                       .w(px(kCardInner))
                       .h(px(kZoneH))
                       .bg(t.surface_alt)
                       .border(1.0f, t.border)
                       .rounded(10.0f);

    char hint_values[128];
    std::snprintf(hint_values, sizeof hint_values,
                  "Click derecho · dx %.0f, dy %.0f, intensity %.2f, opacity %.2f",
                  menu_dx, menu_dy, menu_intensity, menu_opacity);
    Element hint = ui.components().create(
        "text", ui,
        Props{}.set("value", menu_open ? std::string("Menú abierto · ajusta los sliders")
                                       : std::string(hint_values))
                 .set("size", 12.0)
                 .set("align", "center"));
    hint.text_color(t.fg_muted);
    zone.child(hint);

    menu::ContextMenuProps panel;
    panel.width = 200.0f;
    panel.padding = 4.0f;
    panel.gap = 2.0f;
    panel.radius = 8.0f;
    panel.border_width = 1.0f;
    panel.item_height = 30.0f;
    panel.item_padding = 6.0f;
    panel.item_radius = 5.0f;
    panel.shadow.enabled = true;
    // The sliders at the bottom of the card are the spec of this panel: read
    // them every build so dragging one rewrites the shadow on the next frame.
    panel.shadow.dx = menu_dx;
    panel.shadow.dy = menu_dy;
    panel.shadow.blur = 22.0f;
    panel.shadow.spread = 2.0f;
    panel.shadow.intensity = menu_intensity;
    panel.shadow.opacity = menu_opacity;
    panel.shadow.color = "#050505";
    for (const char* label : {"Duplicar", "Renombrar", "Eliminar"}) {
        menu::MenuItem item;
        item.label = label;
        item.value = label;
        item.enabled = std::string_view(label) != "Eliminar";
        item.on_select = [&ui, name = std::string(label)] {
            ui.state().set_string("shadow_menu_last", name);
            ui.state().set_bool("shadow_menu_open", false);
        };
        panel.items.push_back(item);
    }

    if (menu_open) {
        const float x = std::clamp(ui.state().get_float("shadow_menu_x", 8.0f), 0.0f,
                                   kCardInner - panel.width);
        const float y = std::clamp(ui.state().get_float("shadow_menu_y", 8.0f),
                                   0.0f, kZoneH - kMenuH);
        Element panel_el = menu::build(panel);
        panel_el.absolute().left(x).top(y).index(kOverlayIndex);
        zone.child(panel_el);
    }

    zone.on_right_click([&ui](float x, float y) {
        ui.state().set_float("shadow_menu_x", x);
        ui.state().set_float("shadow_menu_y", y);
        ui.state().set_bool("shadow_menu_open", true);
    });

    // The zone and the sliders below form one preview: while the menu is open,
    // pressing a slider is not an "outside" press, so it keeps the panel on
    // screen and the drag updates the shadow in place.
    Element demo = div().flex_col().gap(10.0f).w(pct(100.0f));
    demo.child(zone);

    // 5 · Tooltip: the large preset, then dimmed and softened so it stays a
    // hint instead of a hole in the page.
    tooltip::TooltipProps tip;
    tip.value = "Suave · preset lg, intensity 0.7, opacity 0.55";
    tip.shadow.enabled = true;
    tip.shadow.preset = "lg";
    tip.shadow.intensity = 0.7f;
    tip.shadow.opacity = 0.55f;
    demo.child(tooltip::build(tip));

    // 6 · Sliders for the context-menu shadow: the four knobs the user can
    // drag to change its falloff. They are the spec of the panel, so every
    // drag rewrites the same geometry the right-click already laid out.
    slider::SliderProps intensity;
    intensity.value = menu_intensity;
    intensity.width = 180.0f;
    intensity.step = 0.05f;
    intensity.min = 0.2f;
    intensity.max = 3.0f;
    intensity.on_change = [&ui](float next) {
        ui.state().set_float("shadow_menu_intensity", next);
        ui.request_repaint();
    };
    demo.child(slider::build(intensity));

    slider::SliderProps opacity;
    opacity.value = menu_opacity;
    opacity.width = 180.0f;
    opacity.step = 0.05f;
    opacity.min = 0.05f;
    opacity.max = 1.0f;
    opacity.on_change = [&ui](float next) {
        ui.state().set_float("shadow_menu_opacity", next);
        ui.request_repaint();
    };
    demo.child(slider::build(opacity));

    slider::SliderProps dx;
    dx.value = menu_dx;
    dx.width = 180.0f;
    dx.step = 1.0f;
    dx.min = -28.0f;
    dx.max = 28.0f;
    dx.on_change = [&ui](float next) {
        ui.state().set_float("shadow_menu_dx", next);
        ui.request_repaint();
    };
    demo.child(slider::build(dx));

    slider::SliderProps dy;
    dy.value = menu_dy;
    dy.width = 180.0f;
    dy.step = 1.0f;
    dy.min = -24.0f;
    dy.max = 32.0f;
    dy.on_change = [&ui](float next) {
        ui.state().set_float("shadow_menu_dy", next);
        ui.request_repaint();
    };
    demo.child(slider::build(dy));

    if (menu_open) {
        // The sliders sit inside this subtree, so a press on one keeps the
        // panel alive; a press outside the preview dismisses it.
        demo.on_click_outside([&ui] {
            ui.state().set_bool("shadow_menu_open", false);
            ui.request_repaint();
        });
    }
    card.child(demo);

    card.child(div().h(px(24.0f)));
    return card;
}

} // namespace text_example
