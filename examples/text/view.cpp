// BamboUI · text example · root view
//
// Everything inside the window lives here. App owns the window and calls this
// function every frame; it is a plain function so the UI can be rebuilt from
// source while the window stays open, without the app knowing how.
//
// Each card is built by its own translation unit (see cards/), so saving one
// card recompiles that file only. This one is the frame around them: the
// header, the search field and the composition of whatever survives the filter.

#include "view.hpp"

#include "cards/cards.hpp"

#include <bamboo/components/overlay/OverlayApi.hpp>

#include <algorithm>
#include <cctype>
#include <string>

using namespace bamboo;

namespace {

std::string lower_ascii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    return value;
}

} // namespace

Element bamboo_app_view(Ui& ui) {
    const Theme& t = ui.theme();

    // Host-owned values: the window keeps them across a reload, and every
    // write repaints on its own.
    const std::string search_query = ui.state().get_string("search", "");

    // Root surface: full window, themed background, column + padding.
    Element surface = ui.components().create(
        "base", ui, Props{}.set("padding", 32.0).set("gap", 12.0));

    // Only the props this window wants to override; everything else comes
    // from components/text/data/component.json.
    Element title = ui.components().create(
        "text", ui,
        Props{}.set("value", "**BamboUI**").set("size", 38.0).set("align", "center"));
    title.text_color(t.fg);

    Element subtitle = ui.components().create(
        "text", ui,
        Props{}
            .set("value",
                 "Markdown Basico\n"
                 "**negrita**, *cursiva*, ***ambas***, ~~tachado~~\n"
                 "`codigó` y [un enlace](https://bamboo.dev).")
            .set("align", "center")
            .set("line_height", 1.6));
    subtitle.text_color(t.fg_muted);

    // Search is app state: the component only edits text, while the filter
    // below is plain C++ over the demo card metadata.
    Element search_bar = ui.components().create(
        "input", ui,
        Props{}
            .set("name", "search")
            .set("placeholder", "Buscar componente…")
            .set("height", 44.0)
            .set("background", "#101010"));
    search_bar.on_text_change([&ui](const std::string& value) {
        ui.state().set_string("search", value);
    });

    // Inputs are discovered components too: the host only passes data.
    Element form = div().flex().justify_center().w(pct(100.0f));
    // Cards flow left-to-right and wrap into rows instead of growing an
    // endless column. 402 px cards fit two per row in the 900 px window.
    // Cards stretch to their line height, so a short card fills the row
    // instead of leaving a hole next to a taller sibling.
    Element fields = div()
                         .flex()
                         .wrap()
                         .items_stretch()
                         .justify_center()
                         .gap(16.0f)
                         .w(pct(100.0f));

    const std::string query = lower_ascii(search_query);
    const auto matches = [&query](const char* text) {
        if (query.empty()) return true;
        return lower_ascii(text).find(query) != std::string::npos;
    };

    struct DemoCard {
        Element card;
        const char* title;
        const char* keywords;
    };
    const DemoCard demos[] = {
        {text_example::media_card(ui), "Media",
         "imagen image png jpeg webp gif galeria gallery"},
        {text_example::inputs_card(ui), "Inputs",
         "input campo texto multiline multilinea"},
        {text_example::slider_card(ui), "Sliders",
         "slider rango volumen vertical horizontal"},
        {text_example::panel_card(ui), "Panel",
         "container contenedor panel scroll tooltip"},
        {text_example::buttons_card(ui), "Botones",
         "boton button borde border hover tipografia"},
        {text_example::split_card(ui), "Resize",
         "resize split panel division capsula"},
        {text_example::shapes_card(ui), "Shapes",
         "forma shapes raya linea diagonal triangulo poligono cuadrado circulo grosor"},
        {text_example::checkbox_card(ui), "Checkbox",
         "check checkmark checkbox casilla marca tick svg radio"},
        {text_example::switch_card(ui), "Switch",
         "switch toggle interruptor palanca track thumb circulo svg"},
        {text_example::contextmenu_card(ui), "Menú contextual",
         "menu contextual contextmenu select desplegable opciones svg borde"},
        {text_example::shadows_card(ui), "Sombras",
         "sombra shadow elevation profundidad contexto tooltip select boton input"},
        {text_example::icons_card(ui), "Iconos",
         "icon icono svg proicons tamano tinte color escala paquete"},
        {text_example::lift_card(ui), "Levantamiento",
         "animacion anim lift levantamiento hover click motion paint"},
        {text_example::colorpicker_card(ui), "Color Picker",
         "color picker colorpicker hsv rgb hex selector paleta saturacion brillo alpha opacidad"},
        {text_example::overlay_card(ui), "Overlay",
         "overlay scrim modal dialogo popup capa index zindex fondo oscurecer"},
        {text_example::dragdrop_card(ui), "Drag & Drop",
         "drag drop arrastrar soltar dragdrop grupo destino origen handler mover"},
    };

    int visible_cards = 0;
    for (const DemoCard& demo : demos) {
        if (!matches(demo.title) && !matches(demo.keywords)) continue;
        fields.child(demo.card);
        ++visible_cards;
    }

    if (visible_cards == 0) {
        Element no_results = ui.components().create(
            "text", ui,
            Props{}
                .set("value", "Sin resultados para \"" + search_query + "\"")
                .set("size", 13.0)
                .set("align", "center"));
        no_results.text_color(t.fg_muted).w(pct(100.0f));
        fields.child(no_results);
    }

    form.child(fields);

    surface.child(title).child(subtitle).child(search_bar).child(form);

    // The window root owns the paint layers: the surface scrolls, while a modal
    // scrim is its sibling, so it covers the whole window instead of one card.
    Element root = div().flex_col().size_full();
    root.child(surface);
    if (overlay::open(ui, "overlay_demo")) {
        root.child(text_example::overlay_modal(ui));
    }
    return root;
}
