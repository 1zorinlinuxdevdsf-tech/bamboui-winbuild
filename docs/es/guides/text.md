---
title: "Texto"
group: guides
order: 30
summary: "Dos caminos con nombres parecidos: el nodo primitivo text() y el componente text. Markdown inline, wrap/ellipsis/line_clamp, pesos, medición y runs."
---

<!--
  Copyright 2026 BamboUI Contributors

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.

  SPDX-License-Identifier: Apache-2.0
-->

> 🌐 [Read in English](../../en/guides/text.md)

# Texto

Hay dos cosas llamadas «texto» y confundirlas es el error número uno del recién llegado. Merece la pena separarlas con calma:

| | Primitiva `text(s)` | Componente `"text"` |
| --- | --- | --- |
| Qué es | Un nodo Text pelado en el frame | Un componente con manifiesto, defaults y markdown |
| Cómo se crea | `text("Hola")` | `ui.components().create("text", ui, Props…)` |
| Estilo | El que encadenes a mano (`text_size`, `text_color`) | Props tipadas por manifiesto + encadenado posterior |
| Markdown | No: una sola pasada plana, salvo que pongas runs con `text_runs()` | Sí, por defecto (ver abajo) |

En la práctica mezclarás ambas: el subtítulo del ejemplo de texto es un componente con markdown; un label dentro de un botón construido a mano es la primitiva. El componente apoya además su tipo en `txt::TextProps` (`include/bamboo/components/text/TextTypes.hpp`).

## El componente text, en uso

```cpp
Element title = ui.components().create(
    "text", ui,
    Props{}.set("value", "**BamboUI**").set("size", 38.0).set("align", "center"));
title.text_color(ui.theme().fg);

Element sub = ui.components().create(
    "text", ui,
    Props{}.set("value", "**negrita**, *cursiva*")
            .set("align", "center").set("line_height", 1.6));
```

Props del manifiesto (la tabla completa y exacta está en la página del componente): `value`, `size` (15), `weight` (regular), `line_height` (1.35), `letter_spacing`, `align` (start/center/end), `wrap`, `line_clamp`, `markdown` (true) y `selectable` (true).

## Markdown inline

Con `markdown: true` (default), `value` se parsea con `txt::markdown::parse` (`include/bamboo/components/text/TextMarkdown.hpp`), un adaptador fino sobre el parser inline compartido del componente markdown (`components/markdown/syntax/inline.cpp`). Lo soportado:

- strong con dobles asteriscos, emphasis con asterisco simple y ambos con triple
- tachado y código: ~~así~~ y `codigo` (el código usa la familia `monospace` vía `TextRun::font_family`)
- enlaces con destino entre paréntesis, imágenes con signo de exclamación, enlaces de referencia, autolinks entre llaves angulares y URLs desnudas
- escapes con barra invertida, la tabla amplia de entidades HTML5 y saltos duros

Los tramos de enlace son clicables y abren su href por la vía del sistema. Con `markdown: false` el string se pinta literal, útil para rutas, código o texto de usuario que no debe interpretarse.

Es markdown inline a propósito: un nodo de texto es un párrafo. Los bloques (títulos, listas, tablas, fences, callouts, footnotes) viven en el componente [`markdown`](../components/markdown.md), que construye un nodo por bloque y añade selección, anclas, outline y streaming. También puedes seguir componiendo subtítulos con saltos de línea explícitos, como hace el ejemplo.

## Wrap, ellipsis y line_clamp

Tres comportamientos, y el default es el único que refluye:

```cpp
Props{}.set("value", texto_largo)
Props{}.set("value", texto_largo).set("wrap", "ellipsis")
Props{}.set("value", texto_largo).set("line_clamp", 2)
Props{}.set("value", "/home/julia/fichero").set("markdown", false)
```

Detalle verificado en el código del componente (`components/text/ui/ui.cpp`): los strings de `wrap` que entiende son `"nowrap"` y `"none"` (sin envolver), `"ellipsis"` y cualquier otro como wrap. El modo balance existe en el core (`TextWrap::Balance`) y se alcanza desde `Element` (`.text_wrap(TextWrap::Balance)`), no desde el prop string del componente. Los pesos string son `regular`, `medium`, `semibold` y `bold` (otro valor cae a regular).

Sobre un `Element` a mano, el atajo para el caso más común es `ellipsis()`: una línea y corte, en una llamada.

## Texto y animación de layout

`font-size` es un canal de layout animable desde CSS: al cambiar el tamaño de
fuente de un nodo de texto, el relayout incremental (`layout::relayout_dirty`)
invalida la memo de texto del subárbol, vuelve a medir/shapear con HarfBuzz y
actualiza la altura intrínseca; los hermanos fuera de ese subárbol no se
re-miden. Si el nodo tiene `height: auto`, la altura sigue al contenido
medido. Ver [Animaciones de layout, auto y FLIP](css-layout-animations.md).

## Medir antes de colocar

`txt::api::measure` (`include/bamboo/components/text/TextApi.hpp`) mide un run con la fuente por defecto de la UI, con o sin ancho de wrap:

```cpp
auto m = txt::api::measure("Hola", 15.0f);
auto w = txt::api::measure(texto, 15.0f, 240.0f);
txt::api::set_default_font("/ruta/fuente.ttf");
txt::api::set_text_scale(1.25f);
```

## Fuentes del sistema: coste de `scan_system_fonts`

`txt::api::scan_system_fonts()` (en `include/bamboo/components/text/TextApi.hpp`)
recorre recursivamente `~/.local/share/fonts`, `~/.fonts`, `/usr/share/fonts`
y `/usr/local/share/fonts`, y **carga cada** `.ttf/.otf/.ttc/.woff/.woff2` que
encuentra, de forma síncrona en el hilo que llama. En máquinas con muchas
fuentes eso tarda segundos: es un coste de arranque real si lo llamas desde
`main`. No lo llama nadie por ti (encuéntralo solo en el harness
`examples/font_test/`, que lo invoca antes de `App::run`); si solo necesitas
una familia, prefiere `txt::api::load_font_file(ruta)` (registra las caras de
un fichero, incluidos todos los rostros de un TTC) o `set_default_font(ruta)`,
y usa `set_default_family(nombre)` para resolver por familia. Para medir con
familia y peso concretos existe además la sobrecarga de `measure` con
`font_family`/`weight`.

**Misma familia, distintas caras:** el registro guarda una firma de glifos
por cara (`FaceEntry::glyph_sig`) para que la mezcla de pesos/fallback dentro
de una familia solo junte caras con los mismos glyph IDs. Si una app registra
una Inter embebida y luego carga otra Inter (Google Fonts o sistema), cambiar
entre temas/familias no mezcla tablas de glifos y no corrompe el texto.

## Runs de texto a mano

Cuando el texto lo produce tu código (un resaltador, un diff, un editor), no necesitas markdown: construye runs (`include/bamboo/ui/text_run.hpp`) y pásalos con `text_runs()`. Cada run lleva peso, cursiva, subrayado, tachado, código, enlace (con href) o imagen, y opcionalmente un chip con fondo redondeado (menciones, píldoras de canal). El editor de código hace justo esto: su proveedor de sintaxis devuelve runs (ver la página de `code_editor`).

## Modo celdas (terminal)

`cell_grid(w)` (o `Style::cell_width`) cambia el layout de párrafo por uno
de **columnas fijas**: cada cluster de grafemas cae en `columna * w`, los
caracteres anchos (CJK, emoji) ocupan dos columnas y su celda de continuación
no aporta glifo, y se apagan las ligaduras/kerning. Sigue siendo el mismo
`txt::Layout` y el mismo glyph atlas: no hay un renderer de terminal aparte.
La usan el componente `terminal` y cualquier superficie de grilla.

Para fondos rectangulares por run (celdas, resaltados, diffs) está
`TextRun::background` + `background_radius`; el `chip` sigue siendo el
fondo redondeado de menciones.

## Selección

El texto es seleccionable por defecto; las labels que actúan como chrome (pestañas, botones) lo apagan con `selectable: false` o `text_selectable(false)` para que un click nunca inicie una selección ni muestre el cursor I. El texto seleccionado alimenta los atajos de copiar del host (ver [Eventos e input](events.md)).

La selección nativa abarca varios nodos de texto en orden de árbol: al
arrastrar entre líneas, el host extrae la selección concatenando los nodos
intermedios y añade un salto cuando cambia el padre. El visor diff del
`code_editor` usa esta vía (nodos de código con `text_selectable(true)`)
para permitir seleccionar y copiar texto entre líneas además de la selección
de línea por número.

## Composición IME (preedit inline)

Los campos editables (`input`, `multilineinput`) y el `code_editor` integran
el servicio IME del host (`bamboo::ime::ImeService`): el texto en composición
(preedit) se dibuja **inline en el caret**, con el texto confirmado detrás, y
al confirmar se inserta en el buffer con selección/overwrite/undo/redo
normales. El preedit se guarda en el árbol (`NodeImeState`, accesible como
`node.ime_state`) y el renderer lo pinta con los tokens del tema
`Theme::ime_preedit`, `ime_preedit_underline`, `ime_preedit_background` e
`ime_preedit_selection`; no hay colores literales en el componente. El prop
`ime_enabled` (default `true`) permite apagar IME por campo sin tocar el
tecleo normal. Arquitectura, backends, configuración JSON/env y límites en
[Entrada IME](input-ime.md).

## Siguientes pasos

- [Estado](state.md) — que el texto derive de estado legible.
- [Entrada IME](input-ime.md) — composición, preedit inline y backends.
- Página del componente: [text](../components/text.md).
