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

// Overlay card: a real modal. The scrim lives in a paint layer above the page
// and the container sits inside it, so the panel is always above the dimmer and
// the pointer never reaches what is behind.

#include "cards.hpp"

#include <bamboo/components/overlay/OverlayApi.hpp>

using namespace bamboo;

namespace text_example {

namespace {

constexpr const char* kOverlayOpen = "overlay_demo";
constexpr const char* kOverlayStyle = "overlay_demo_style";
constexpr const char* kOverlayLast = "overlay_demo_last";

} // namespace

// The modal itself is added at the window root by the view, not inside this
// card: a scrim is only as big as the box that owns it.
Element overlay_modal(Ui& ui) {
    const bool gradient = ui.state().get_string(kOverlayStyle, "soft") == "gradient";

    overlay::OverlayProps scrim;
    scrim.index = kOverlayIndex;
    scrim.background = gradient ? "#070707" : "#050505";
    scrim.gradient_to = gradient ? "#2b2b2b" : "";
    scrim.gradient_angle = 120.0f;
    scrim.opacity = gradient ? 0.82f : 0.62f;
    scrim.padding = 32.0f;
    scrim.state_key = kOverlayOpen;
    Element root = overlay::build(scrim);

    Element panel = ui.components().create(
        "containers", ui,
        Props{}
            .set("width", 420.0)
            .set("padding", 22.0)
            .set("gap", 12.0)
            .set("background", "#131313")
            .set("border", true)
            .set("border_width", 1.0)
            .set("border_color", "#2d2d2d")
            .set("radius", 16.0)
            .set("scroll", false));
    panel.shadow(44.0f, 18.0f, rgba(0x000000, 170));

    Element title = ui.components().create(
        "text", ui,
        Props{}.set("value", "Confirmar cambios").set("size", 19.0).set("weight",
                                                                        "semibold"));
    title.text_color(ui.theme().fg);
    panel.child(title);

    // One paragraph per node: the container measures a text node by its own
    // intrinsic height, so a wrapped paragraph is not counted twice.
    panel.child(ui.components().create(
        "text", ui,
        Props{}.set("value", "El scrim vive en la capa 1000 del layout.").set("size", 13.0)));
    panel.child(ui.components().create(
        "text", ui,
        Props{}
            .set("value", "El panel se pinta encima y el puntero no lo atraviesa.")
            .set("size", 13.0)));

    Element actions = div().flex().gap(8.0f).justify_end().w(pct(100.0f));

    Element cancel = ui.components().create(
        "button", ui,
        Props{}
            .set("value", "Cancelar")
            .set("compact", true)
            .set("border", false)
            .set("radius", 10.0)
            .set("background", "#242424")
            .set("text_color", "#e8e8e8")
            .set("hover_background", "#2e2e2e"));
    cancel.on_click([&ui] {
        ui.state().set_string(kOverlayLast, "Cancelado");
        overlay::hide(ui, kOverlayOpen);
    });
    actions.child(cancel);

    Element confirm = ui.components().create(
        "button", ui,
        Props{}
            .set("value", "Confirmar")
            .set("compact", true)
            .set("border", false)
            .set("radius", 10.0)
            .set("background", "#f2f2f2")
            .set("text_color", "#0b0b0b")
            .set("hover_background", "#ffffff"));
    confirm.on_click([&ui] {
        ui.state().set_string(kOverlayLast, "Confirmado");
        overlay::hide(ui, kOverlayOpen);
    });
    actions.child(confirm);

    panel.child(actions);

    // A press outside the panel (the scrim included) closes the modal; a press
    // anywhere inside it, even on blank space, does not.
    overlay::dismiss_on_outside(panel, ui, kOverlayOpen);
    root.child(panel);
    return root;
}

Element overlay_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Overlay · índice de capa, scrim y contenedor encima"));

    Element zone = div()
                       .flex_col()
                       .gap(10.0f)
                       .p(16.0f)
                       .w(pct(100.0f))
                       .bg(t.surface_alt)
                       .border(1.0f, t.border)
                       .rounded(10.0f);

    Element hint = ui.components().create(
        "text", ui,
        Props{}
            .set("value", "Se abre sobre toda la ventana, en la capa 1000.")
            .set("size", 12.0)
            .set("align", "center"));
    hint.text_color(t.fg_muted);
    zone.child(hint);

    Element row = div().flex().wrap().gap(8.0f).justify_center();

    Element soft = ui.components().create(
        "button", ui,
        Props{}
            .set("value", "Abrir modal")
            .set("compact", true)
            .set("radius", 10.0)
            .set("background", "#202020")
            .set("hover_background", "#2a2a2a"));
    soft.on_click([&ui] {
        ui.state().set_string(kOverlayStyle, "soft");
        overlay::show(ui, kOverlayOpen);
    });
    row.child(soft);

    Element gradient = ui.components().create(
        "button", ui,
        Props{}
            .set("value", "Scrim degradado")
            .set("compact", true)
            .set("radius", 10.0)
            .set("background", "#202020")
            .set("hover_background", "#2a2a2a"));
    gradient.on_click([&ui] {
        ui.state().set_string(kOverlayStyle, "gradient");
        overlay::show(ui, kOverlayOpen);
    });
    row.child(gradient);

    zone.child(row);
    card.child(zone);

    Element status = ui.components().create(
        "text", ui,
        Props{}
            .set("value", "Última acción: " +
                               ui.state().get_string(kOverlayLast, "ninguna"))
            .set("size", 11.0));
    status.text_color(t.fg_muted);
    card.child(status);

    return card;
}

} // namespace text_example
