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

// Markdown cards. Three views over the same component:
//   1 · The reading renderer with every block and inline kind on show.
//   2 · A live stream built chunk by chunk with markdown::Stream (only the
//       tail is parsed again), with the caret the streaming mode draws.
//   3 · An outline that scrolls the document to a heading (anchors).
// Everything is plain markdown source: the card only sets typography and a key.

#include "cards.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/ui/cursor.hpp>

#include <algorithm>
#include <string>

using namespace bamboo;
using namespace bamboo::markdown;

namespace text_example {
namespace {

constexpr const char* kRich = R"md(---
title: BamboUI Markdown
version: 2.0
tags: [engine, ui]
---

# Markdown, completo

Texto con **negrita**, *cursiva*, ***ambas***, ~~tachado~~, ==resaltado==,
`código inline`, una [nota wiki](wiki:Notas/Atajos) y un #tag. Teclas:
<kbd>Ctrl</kbd> + <kbd>K</kbd>. Matemática inline $E = mc^2$ y una flecha →.

## Listas

- [x] Parser CommonMark + GFM
- [ ] Escribir la documentación
  - anidada, con [enlace](https://bamboo.dev)
- viñeta normal

1. primero
2. segundo

> Una cita normal con **énfasis** dentro.

> [!tip] Callout
> Los callouts se pliegan con el marcador `+`.

## Tabla

| Pieza | Estado | Peso |
| :--- | :--: | ---: |
| Parser | listo | 12 |
| Renderer | listo | 9 |

## Código

```cpp
int main() {
    return 0; // hola
}
```

---

<details open>
<summary>Detalles plegables</summary>

El cuerpo se puede plegar, con una nota al pie[^n].

</details>

[^n]: El texto de la nota, al final del documento.

![Bambú](images/bamboo-garden.jpg)
)md";

constexpr const char* kStream = R"md(# Respuesta en vivo

El texto llega por partes y el markdown se cierra solo: **las marcas
abiertas se reparan** al final mientras esperan su cierre.

- [x] Una lista que aparece
- [ ] Otra que se completa

```cpp
stream.append(chunk);
```

> [!note] Sin parpadeos
> Solo se reparsea el último bloque.

Listo: el caret sigue al final.
)md";

constexpr const char* kEditable = R"md(# Edita este documento

Clic en **cualquier bloque** y el markdown crudo aparece en su lugar.
Escribe, y el resto del documento se actualiza en vivo.

- Una lista que puedes tocar
- Otra línea con `código`

> [!tip] Esc
> Pulsa Esc para volver a la vista renderizada.

```cpp
int main() { return 0; }
```
)md";

constexpr const char* kOutlineDoc = R"md(# Guía

## Instalación

Añade el componente y ya está.

## Primeros pasos

Un párrafo con **formato** y `código`.

### Detalle

Texto dentro del tercer nivel.

## Referencia

La API completa está en la documentación.

## Preguntas

### ¿Y el streaming?

También: el caret se dibuja solo.
)md";

void stream_tick(Ui& ui, int gen) {
    const int total = int(std::char_traits<char>::length(kStream));
    if (ui.state().get_int("md_stream_gen", 0) != gen) return;
    const int shown = ui.state().get_int("md_stream_shown", 0);
    if (shown >= total) return; // done; Replay bumps the generation
    // Irregular chunks, like a model's tokens.
    const int step = 5 + (shown * 7) % 13;
    ui.state().set_int("md_stream_shown", std::min(total, shown + step));
    ui.request_repaint();
    ui.schedule_after(0.035f, [&ui, gen]() { stream_tick(ui, gen); });
}

Element replay_button(Ui& ui, const Theme& t) {
    Element button = div().px(10.0f).py(5.0f).rounded(8.0f)
                         .bg(with_alpha(t.primary, 0.16f)).cursor(Cursor::Hand)
                         .on_click([&ui]() {
                             ui.state().set_int("md_stream_gen",
                                                ui.state().get_int("md_stream_gen", 0) + 1);
                             ui.state().set_int("md_stream_shown", 0);
                             ui.state().set_int("md_stream_started", 0);
                             ui.request_repaint();
                         });
    Element label = text("Replay");
    label.text_size(11.5f).font_weight(FontWeight::SemiBold).text_color(t.primary)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    button.child(std::move(label));
    return button;
}

} // namespace

Element markdown_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Markdown · GFM + Obsidian, tablas, callouts y math"));
    ViewProps p;
    p.source = kRich;
    p.key = "md_rich";
    p.base_path = "assets";
    p.scroll = true;
    p.typography.size = 12.5f;
    p.typography.line_height = 1.55f;
    p.typography.code_scale = 0.86f;
    p.typography.block_gap = 9.0f;
    p.typography.max_width = 0.0f;
    Element doc = view(ui, p);
    doc.h(px(262.0f));
    card.child(std::move(doc));
    return card;
}

Element markdown_stream_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    Element head = row().w(pct(100.0f)).items_center().justify_between();
    head.child(caption(ui, t, "Streaming · solo se reparsea el último bloque"));
    head.child(replay_button(ui, t));
    card.child(std::move(head));

    const int gen = ui.state().get_int("md_stream_gen", 0);
    int shown = ui.state().get_int("md_stream_shown", 0);
    const int total = int(std::char_traits<char>::length(kStream));
    const bool fresh = ui.state().get_int("md_stream_started", 0) == 0;

    // One Stream per generation. Appends feed it the new slice; the document
    // it returns keeps every settled block and only reparses the tail.
    struct Slot {
        Stream stream;
        int shown = 0;
        int gen = -1;
    };
    static Slot slot;
    if (slot.gen != gen || shown < slot.shown) {
        slot.stream.reset();
        slot.shown = 0;
        slot.gen = gen;
    }
    if (shown > slot.shown) {
        slot.stream.append(std::string_view(kStream).substr(size_t(slot.shown),
                                                            size_t(shown - slot.shown)));
        slot.shown = shown;
    }

    if (fresh) {
        ui.state().set_int("md_stream_started", 1);
        const int start_gen = gen;
        ui.schedule_after(0.2f, [&ui, start_gen]() { stream_tick(ui, start_gen); });
    }

    ViewProps p;
    p.document = slot.stream.document();
    p.key = "md_stream";
    p.streaming = true;
    p.scroll = true;
    p.typography.size = 13.0f;
    p.typography.line_height = 1.55f;
    p.typography.block_gap = 9.0f;
    Element doc = view(ui, p);
    doc.h(px(228.0f));
    card.child(std::move(doc));
    (void)total;
    return card;
}

Element markdown_long_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Documento largo · 1000 secciones, solo se monta la ventana"));

    if (!ui.state().get_bool("md_long_loaded", false)) {
        Element note = text("2000 bloques. El primer frame mide cada bloque; después solo se monta la ventana visible.");
        note.text_size(12.0f).text_color(t.fg_muted).leading(1.5f)
            .text_selectable(false).disable_cursor(Cursor::IBeam);
        card.child(std::move(note));
        Element button = div().px(12.0f).py(7.0f).rounded(8.0f)
                             .bg(with_alpha(t.primary, 0.16f)).cursor(Cursor::Hand)
                             .on_click([&ui]() {
                                 ui.state().set_bool("md_long_loaded", true);
                                 ui.request_repaint();
                             });
        Element label = text("Cargar documento");
        label.text_size(12.5f).font_weight(FontWeight::SemiBold).text_color(t.primary)
            .text_selectable(false).disable_cursor(Cursor::IBeam);
        button.child(std::move(label));
        card.child(std::move(button));
        return card;
    }

    // 800 top-level blocks. The first build measures them; from then on the
    // scroller mounts only the blocks around the viewport.
    static const std::string document = [] {
        std::string out = "# Documento largo\n\n";
        for (int i = 1; i <= 1000; ++i) {
            out += "## Sección " + std::to_string(i) + "\n\n";
            out += "Párrafo con **negrita**, `código` y un [enlace](https://bamboo.dev) "
                   "para que cada bloque tenga varias líneas al envolver.\n\n";
        }
        return out;
    }();

    ViewProps p;
    p.source = document;
    p.key = "md_long";
    p.scroll = true;
    p.virtualize = true;
    p.virtual_width = kCardInner;
    p.virtual_height = 244.0f;
    p.virtual_overscan = 300.0f;
    p.typography.size = 12.5f;
    p.typography.line_height = 1.5f;
    p.typography.block_gap = 8.0f;
    Element doc = view(ui, p);
    doc.h(px(244.0f));
    card.child(std::move(doc));
    return card;
}

Element markdown_editor_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Editor · clic en un bloque, Esc para terminar"));

    // The host owns the source; the view splices into it and reports changes.
    const std::string source = ui.state().get_string("md_editor_src", kEditable);
    ViewProps p;
    p.source = source;
    p.editing = true;
    p.key = "md_edit";
    p.scroll = true;
    p.typography.size = 12.5f;
    p.typography.line_height = 1.55f;
    p.typography.code_scale = 0.86f;
    p.typography.block_gap = 9.0f;
    p.on_edit = [&ui](uint32_t begin, uint32_t end, std::string_view text) {
        std::string src = ui.state().get_string("md_editor_src", kEditable);
        if (begin <= end && end <= src.size()) src.replace(begin, end - begin, text);
        ui.state().set_string("md_editor_src", src);
    };
    Element doc = view(ui, p);
    doc.h(px(250.0f));
    card.child(std::move(doc));
    return card;
}

Element markdown_outline_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Outline + anclas · clic en un título"));

    const std::string key = "md_outline";
    static std::shared_ptr<const Document> doc_cache;
    static std::string cached_key;
    if (!doc_cache || cached_key != key) {
        doc_cache = parse_cached(kOutlineDoc);
        cached_key = key;
    }

    Element rowel = row().w(pct(100.0f)).items_start().gap(12.0f).h(px(232.0f));
    Element side = col().w(px(118.0f)).shrink(0.0f).gap(1.0f).scroll_enabled(true)
                       .scroll_key(key + "#side").h(pct(100.0f));
    side.child(outline(ui, *doc_cache, key, 3));
    rowel.child(std::move(side));

    ViewProps p;
    p.document = doc_cache;
    p.key = key;
    p.scroll = true;
    p.typography.size = 12.5f;
    p.typography.line_height = 1.55f;
    p.typography.block_gap = 9.0f;
    Element doc = view(ui, p);
    doc.h(pct(100.0f)).grow();
    Element pane = col().grow().h(pct(100.0f)).scroll_enabled(false);
    pane.child(std::move(doc));
    rowel.child(std::move(pane));
    card.child(std::move(rowel));
    return card;
}

} // namespace text_example