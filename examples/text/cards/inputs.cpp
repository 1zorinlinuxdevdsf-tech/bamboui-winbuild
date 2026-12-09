// Inputs card: text fields, a custom border, a flat field and multiline edits.

#include "cards.hpp"

using namespace bamboo;

namespace text_example {

Element inputs_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);

    card.child(ui.components().create(
        "input", ui,
        Props{}.set("name", "nombre").set("placeholder", "Escribe tu nombre…")));
    card.child(ui.components().create(
        "input", ui,
        Props{}
            .set("name", "custom")
            .set("value", "Radio 0 + borde blanco")
            .set("radius", 0.0)
            .set("border_width", 2.0)
            .set("border_color", "#ffffff")));
    card.child(ui.components().create(
        "input", ui,
        Props{}
            .set("name", "flat")
            .set("value", "Sin borde · Ctrl+A off")
            .set("border", 0.0)
            .set("enable_select_all", false)));

    card.child(caption(
        ui, t, "Multiline Input · scroll compartido · resize abajo-derecha"));
    card.child(ui.components().create(
        "multilineinput", ui,
        Props{}
            .set("name", "mensaje")
            .set("placeholder", "Escribe un mensaje…\nEnter crea otra línea.")
            .set("height", 124.0)));
    card.child(ui.components().create(
        "multilineinput", ui,
        Props{}
            .set("name", "mensaje_disabled")
            .set("value", "Multilínea deshabilitado")
            .set("height", 72.0)
            .set("disabled", true)));
    return card;
}

} // namespace text_example
