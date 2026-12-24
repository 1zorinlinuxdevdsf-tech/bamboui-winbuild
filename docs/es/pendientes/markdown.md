---
title: "Markdown nivel Obsidian / NSH"
group: pendientes
order: 20
summary: "Plan para pasar del markdown inline del componente text a un sistema completo: parser con AST y posiciones, renderer de lectura por bloques con streaming y estilos por parte, extensiones (wikilinks, callouts, math, código), y un editor Live Preview sobre code_editor. Referentes: Obsidian, NSH TextView/RichEditor y Zed."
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

> 🌐 [Read in English](../../en/pendientes/markdown.md)

# Markdown nivel Obsidian / NSH

> **Estado:** el grueso del plan está implementado. El componente
> [`markdown`](../components/markdown.md) cubre las fases 1–3 (lectura
> completa, extensiones Obsidian, streaming y math aproximada) y el editor
> conceal dentro del bloque (la parte más fina de la fase 4) sigue pendiente;
> la edición por bloques con escritura al fuente ya está. Esta página conserva el plan y marca
> lo entregado para que las fases abiertas se vean de un vistazo.

## Estado de las fases

| Fase | Estado | Dónde |
| --- | --- | --- |
| 0 · Parser | Hecho con parser propio (CommonMark + GFM, sin dependencia externa) | `components/markdown/syntax/{inline,block}.cpp` |
| 1 · Lectura básica | Hecho | `ui/build.cpp` |
| 2 · Lectura completa | Hecho: tablas, código resaltado + Copy, callouts, footnotes, anclas, cache de parse. La virtualización por bloque está disponible de forma opt-in (`virtualize` + tamaño del viewport) | `ui/{code,table,parts}.cpp`, `logic/document.cpp` |
| 3 · Obsidian y streaming | Hecho: wikilinks, embeds con resolver, `==mark==`, tags, frontmatter, math Unicode y `Stream` incremental | `syntax/*`, `logic/document.cpp` |
| 4 · Edición | Parcial: edición por bloques con el fuente a la vista (`ViewProps::editing` + `on_edit`). Falta el conceal dentro del nodo y el alto variable en `code_editor` | `ui/parts.cpp` (`block_editor`), `ui/build.cpp` |
| 5 · Extensiones de terceros | Parcial: `render_code`, `highlighter`, `resolve_image`, `resolve_embed` y `on_link`; falta un registro formal de extensiones de sintaxis | `MarkdownTypes.hpp` |

## Dónde estamos

| Pieza | Hoy |
| --- | --- |
| Parser | `components/text/syntax/markdown.cpp` (566 líneas): **solo inline** (negrita, cursiva, tachado, código, enlaces, imágenes, autolinks, escapes). Devuelve `TextRun`, sin árbol ni posiciones. |
| Bloques | No hay: títulos, listas, citas, código, tablas y separadores se componen a mano con nodos separados. |
| Render | Un nodo de texto = un párrafo. `TextRun` cubre peso, cursiva, subrayado, tachado, código, enlace, imagen y chip. |
| Selección | Existe entre nodos (`TextSelection::anchor_node/focus_node`, copia multi-nodo). |
| Listas largas | Virtualización con **alto de fila fijo** (`virtual_row_height`). |
| Edición | `code_editor`: piece-table, tree-sitter incremental (`SyntaxProvider`), decoraciones por rango, **alto de línea uniforme**, sin reemplazo de rangos por widgets. |

## Cómo lo hacen los referentes

### Obsidian

- **Dos motores, no uno.** El editor (CodeMirror 6) usa un parser incremental
  estilo Lezer (`@lezer/markdown`) y pinta con decoraciones. La vista de
  lectura renderiza aparte, por **secciones** (un bloque de nivel superior por
  sección) y **virtualiza**: solo monta las secciones cercanas al viewport.
- **Live Preview** = el texto fuente sigue siendo la verdad. Las marcas
  (`**`, `#`, `[[ ]]`) se **ocultan** cuando el caret no está en su rango, y
  ciertos rangos se **reemplazan por widgets** (casillas, imágenes, fórmulas,
  callouts, embeds). Al entrar con el caret, el rango vuelve a fuente.
- **Sintaxis propia** sobre CommonMark + GFM: `[[wikilinks]]`, `![[embeds]]`,
  callouts `> [!note] Título` (plegables con `+`/`-`), `#tags`, `==resaltado==`,
  `%%comentarios%%`, frontmatter YAML (Properties), `$math$`/`$$bloques$$`,
  `^bloques` y footnotes.
- **API de extensión:** `registerMarkdownPostProcessor` (retoca lo
  renderizado), `registerMarkdownCodeBlockProcessor(lang, fn)` (un fence
  ```` ```mermaid ```` lo pinta un plugin) y `registerEditorExtension` (amplía
  el editor).

### NSH (`TextView` y `RichEditor`)

- **`TextView`** (lectura y streaming de respuestas de IA): Markdown, HTML o
  un `Document` propio → modelo `Document / Block / Inline` (markdown-rs +
  capas suyas: contenedores `:::`, CJK, autolinks, math). Cada bloque es una
  **fila con clave (posición + tipo)**: en streaming solo se rehace la fila
  que crece, y lo anterior conserva sus nodos (bloques compartidos por `Rc`).
- Todo está **construido sobre su primitiva `Text`**: un párrafo, un título o
  una celda son un solo texto con spans. El código inline es un span con
  fondo, los enlaces son spans pulsables y las imágenes son adjuntos inline.
- **Estilo por partes** (`TextViewParts`: `heading1`, `code`, `link`,
  `alertTip`, `listMarker`…) sobre una tipografía de lectura por defecto
  tomada de los tokens del tema.
- **Render functions** (`render_code_block`, `render_table_actions`, nodos
  custom), **extensiones** de sintaxis declaradas, eventos (`on_link_press`) y
  **selección única** a través de todos los bloques, dejando fuera el "chrome"
  (viñetas, números, iconos).
- Robustez: profundidad máxima de anidado, reparación de streaming (marcas
  sin cerrar al final) y listas largas diferidas.
- **`RichEditor`** es otro camino: un editor estructurado tipo ProseMirror
  (schema, transacciones, steps, plugins), con import/export de Markdown.
- Zed hace algo parecido a Obsidian: tree-sitter-markdown en el editor y
  `pulldown-cmark` en la vista previa.

**Conclusión:** los tres separan **lectura** de **edición**, y comparten un
**modelo de documento** con posiciones en el fuente.

## Arquitectura propuesta

Cuatro capas, en el patrón de componentes del proyecto (el core no parsea
nada: `text_run.hpp` lo dice; los componentes deciden):

```
components/markdown/                 (nuevo componente "markdown")
  logic/parser/      texto -> md::Document (AST con rangos de fuente)
  logic/extensions/  wikilinks, callouts, math, highlights, tags, frontmatter...
  logic/incremental/ reparse por bloques + reparación de streaming
  ui/blocks/         un builder por tipo de bloque -> Element
  ui/parts/          tipografía por defecto (tokens del tema) + estilos por parte
  api/               markdown::view(...), markdown::parse(...)
  data/component.json
include/bamboo/components/markdown/
  MarkdownDocument.hpp   modelo (Document, Block, Inline, SourceRange)
  MarkdownApi.hpp        view(), parse(), Parser, extensiones
  MarkdownTypes.hpp      ViewProps, Parts, eventos
components/code_editor/ (fase 4)     Live Preview: conceal + widgets + líneas de alto variable
```

### 1 · Parser y modelo (`md::Document`)

- **Base CommonMark + GFM con posiciones.** Opciones evaluadas:
  - **cmark-gfm** (C, BSD): AST con línea y columna por nodo, tablas, tareas,
    tachado, autolinks y footnotes, y una API de extensiones de sintaxis en C.
    **Recomendado** como base de la vista de lectura.
  - **md4c** (C, MIT): el más rápido, trae wikilinks y math spans, pero es
    SAX, sin posiciones cómodas y sin footnotes. Peor para Live Preview y
    para un AST.
  - **Parser propio**: control total, pero alcanzar el cumplimiento de
    CommonMark (más de 600 casos de la spec) es mucho trabajo. Solo valdría si
    los dos anteriores no encajan.
- **Capa de extensiones propia** (como hace NSH sobre markdown-rs): wikilinks
  `[[a|b]]`, embeds `![[x]]`, callouts/alerts `> [!tip]` (plegables), `==mark==`,
  `#tags`, `%%comentario%%`, frontmatter YAML, math `$…$` / `$$…$$` / `\(…\)`,
  `^block-id`, contenedores `:::`, y reglas CJK para el énfasis.
- **Modelo:** variantes `Block` (Paragraph, Heading, List/Item con tarea,
  Quote, Callout, CodeBlock, Table, ThematicBreak, Html, Math, Footnote,
  Frontmatter, Custom) e `Inline` (Text, Strong, Emph, Strike, Mark, Code,
  Link, WikiLink, Image, Embed, Math, Tag, FootnoteRef, Break, Custom). Todos
  llevan un **`SourceRange`** (offsets en bytes del fuente original), porque
  el Live Preview, la búsqueda y la sincronización de scroll lo necesitan.
- **Incremental y streaming:** el documento se divide en bloques de nivel
  superior. Ante un cambio, se reparsean solo los bloques sucios (más los
  siguientes mientras el estado no se resincronice: un fence abierto cambia
  todo lo que sigue). Ante un append (streaming), se reparsea desde el último
  bloque estable y se reparan las marcas abiertas al final. Los bloques que
  no cambian conservan su identidad (hash), y la UI reutiliza su build.
- **Límites:** anidado máximo (32 niveles, como NSH) y recorrido sin
  recursión de lo que exceda el límite.
- **Una sola verdad:** el inline del componente `text` pasa a usar el parser
  inline de `markdown` (mismo resultado, sin dos implementaciones).

### 2 · Renderer de lectura (componente `markdown`)

- **Un builder por tipo de bloque**, construido sobre primitivas existentes:
  - párrafo, título y celda → un nodo `text` con `TextRun` (selección y wrap
    gratis);
  - listas → fila con un marcador (chrome, no seleccionable) y una columna;
  - código → caja con scroll horizontal y resaltado reusando el
    `SyntaxProvider`/tree-sitter del `code_editor` en modo solo lectura, más un
    botón de copiar;
  - tablas → `grid()` con columnas `minmax(piso, auto)` y scroll horizontal;
  - callouts → caja con icono, color por tipo y plegado;
  - imágenes → nodo `image_path`;
  - math → fase 3.
- **Cache por bloque.** BamboUI reconstruye el árbol en cada frame, así que el
  build de un bloque se memoiza por (hash del bloque, ancho, tema, generación
  de estilos). Un documento de miles de bloques no puede reconstruirse entero
  por frame.
- **Virtualización con alto variable.** Hoy solo hay alto fijo. Se mide cada
  bloque al construirlo, se guarda su alto y solo se montan los bloques
  cercanos al viewport, como las secciones de Obsidian.
- **Selección y copia:** ya existe la selección entre nodos. Falta copiar como
  **texto plano o como markdown** según la opción, dejando fuera el chrome
  (viñetas, números, iconos), que se marca con `text_selectable(false)` y
  `disable_cursor(Cursor::IBeam)`.
- **Anclas de títulos** (slug) y `scroll_to(anchor)` para los enlaces internos.

### 3 · Complementos que necesita el core

| Complemento | Para qué | Beneficia también a |
| --- | --- | --- |
| **Adjuntos inline en el texto** (un `Element` o imagen ocupando un hueco dentro de una línea) | math inline, casillas de tarea, emoji grandes, menciones como widget, el caret de streaming | chat, editor, cualquier texto rico |
| **Fondo de span con radio y padding** (generalizar `chip`) | código inline | menciones, etiquetas |
| **Virtualización de alto variable** | documentos largos | listas de chat, feeds |
| **Medición de texto barata** (ancho min/max de un bloque sin layout completo) | pisos de columnas de tabla | layout en general |
| **Eventos de enlace tipados** (href, tipo, rango) | `on_link`, wikilinks | `text` |
| **Copiar como formato** (plain/markdown/HTML en el portapapeles) | copiar | editor |
| **Líneas de alto variable + soft wrap en `code_editor`** | títulos grandes en Live Preview | editor de prosa |
| **Decoraciones de reemplazo (widgets) y conceal en `code_editor`** | Live Preview | cualquier lenguaje (inlay hints, plegado) |

### 4 · Editor Live Preview (nivel Obsidian)

Sobre el `code_editor`, no un editor nuevo, siguiendo el modelo de Obsidian:
el fuente es la verdad y la vista se decora.

- **Sintaxis:** `tree-sitter-markdown` (gramáticas de bloque e inline, la que
  usan Neovim y Zed) a través del `SyntaxProvider` existente, que ya hace
  reparse incremental. Da los rangos para conceal y widgets sin depender del
  parser de lectura (dos motores, como Obsidian y Zed).
- **Decoraciones nuevas** en `components/code_editor/logic/decorations/`:
  - **conceal**: ocultar marcas fuera del rango del caret;
  - **replace**: un widget `Element` en lugar de un rango (casilla, imagen,
    fórmula, callout, embed);
  - **line style**: tamaño y peso por línea (títulos).
- **Necesita** líneas de alto variable y soft wrap en el viewport del editor
  (hoy `line_height_for(size)` es uniforme). Es el cambio estructural más
  grande del plan.
- **Alternativa descartada por ahora:** un editor estructurado tipo
  ProseMirror (el `RichEditor` de NSH). Es mejor para documentos que no son
  markdown (schemas propios), pero para notas markdown el modelo de Obsidian
  conserva el fuente exacto y reusa el `code_editor`.

## API propuesta

### Lo más simple

```cpp
#include <bamboo/components/markdown/MarkdownApi.hpp>

Element doc = markdown::view(ui, readme);                 // markdown -> UI
ui.components().create("markdown", ui, Props{}.set("source", readme));
```

### Completa

```cpp
markdown::ViewProps p;
p.source = note_text;                     // o p.document = markdown::parse(note_text)
p.options.gfm = true;                     // tablas, tareas, tachado, autolinks, footnotes
p.options.obsidian = true;                // wikilinks, embeds, callouts, ==mark==, #tags, %%…%%
p.options.math = true;
p.options.frontmatter = true;
p.streaming = true;                       // reparación de marcas abiertas + caret al final
p.selectable = true;
p.copy = markdown::Copy::Markdown;        // o Plain

// Estilo por parte, sobre la tipografía por defecto (tokens del tema).
p.parts.heading(1) = [](Element& e) { e.text_size(30.0f).font_weight(FontWeight::Bold); };
p.parts.code_inline = [](Element& e) { e.bg(rgba(0xFFFFFF, 20)).rounded(4.0f); };
p.parts.callout("tip") = [](Element& e) { e.border(1.0f, rgb(0x30D158)); };

// Eventos y resolución.
p.on_link = [](const markdown::LinkEvent& l) { open_url(l.href); };
p.on_wikilink = [&](const markdown::WikiLink& w) { open_note(w.target); };
p.resolve_embed = [&](std::string_view target) -> std::optional<std::string> { return read_note(target); };
p.resolve_image = [&](std::string_view src) { return vault_path(src); };

// Render functions: un fence o un nodo propio los pinta la app.
p.render_code["mermaid"] = [](Ui& ui, const markdown::CodeBlock& c) { return mermaid_view(ui, c.text); };
p.render_custom["mention"] = [](Ui& ui, const markdown::Custom& n) { return mention_chip(ui, n); };

Element doc = markdown::view(ui, p);
```

### Parser sin UI

```cpp
markdown::Document d = markdown::parse(text, options);
std::string plain = d.plain_text();
std::vector<markdown::Heading> toc = d.headings();      // tabla de contenidos
markdown::walk(d, [](const markdown::Block& b) { ... });
markdown::Document next = markdown::reparse(d, text, markdown::Edit{at, removed, inserted});
markdown::Document streamed = markdown::append(d, chunk);
```

### Extensiones

```cpp
markdown::Extension mentions;
mentions.inline_pattern(R"(@(\w+))", [](const markdown::Match& m) {
    return markdown::Inline::custom("mention", m[1]);
});
mentions.fence("chart", [](std::string_view body) { return markdown::Block::custom("chart", body); });
p.options.extensions.push_back(mentions);
```

Principios: valores por defecto que funcionan sin configurar nada, una sola
llamada para el caso común, todo lo demás opcional y tipado, y la misma
superficie por registro (props del manifiesto) y por API tipada, como el
resto de componentes.

## Fases

| Fase | Entrega | Criterio de salida |
| --- | --- | --- |
| 0 · Decisión de parser | Prototipo con cmark-gfm vendorizado y conversión a `md::Document` | Pasa la spec de CommonMark y GFM; mide MB/s en esta máquina |
| 1 · Lectura básica | Componente `markdown`: párrafos, títulos, listas, tareas, citas, código (sin resaltado), separadores, imágenes, enlaces, y estilos por parte | El README del repo se ve bien en `bamboo_text_example`; el inline de `text` usa el parser nuevo |
| 2 · Lectura completa | Tablas, código con tree-sitter y copiar, callouts, footnotes, anclas, cache por bloque, virtualización de alto variable y copia como markdown | Un documento de 10 000 bloques hace scroll fluido en la HD 2500 |
| 3 · Obsidian y streaming | Wikilinks, embeds, `==mark==`, tags, frontmatter, math (inline y bloque, con adjuntos inline en el core), streaming con reparación | Una respuesta de IA en streaming solo reconstruye el último bloque |
| 4 · Live Preview | `code_editor` con líneas de alto variable y soft wrap, conceal, widgets y estilos de línea, y `tree-sitter-markdown` | Editar una nota se siente como Obsidian: las marcas aparecen solo bajo el caret |
| 5 · Extensiones de terceros | API pública de extensiones, code-block processors y post-processors; documentación y ejemplos | Un plugin de mermaid o de menciones sin tocar el componente |

## Riesgos

- **Rebuild por frame.** Sin cache por bloque, un documento grande cuesta
  milisegundos por frame. La cache es requisito de la fase 2, no una
  optimización opcional.
- **Live Preview** depende de cambios grandes en el viewport del editor
  (alto variable y wrap). Conviene hacerlo como mejora general del
  `code_editor`, no como un parche para markdown.
- **Math:** renderizar TeX necesita un motor (MicroTeX o un port tipo RaTeX,
  que es lo que usa NSH) y adjuntos inline. Es la pieza con más dependencia
  externa.
- **Dos parsers** (lectura y editor) pueden divergir. Obsidian y Zed lo
  aceptan; aquí se mitiga con un corpus de pruebas compartido.

## Referencias

- Obsidian: [post-processing](https://docs.obsidian.md/Plugins/Editor/Markdown+post+processing), [`registerMarkdownCodeBlockProcessor`](https://docs.obsidian.md/Reference/TypeScript+API/Plugin/registerMarkdownCodeBlockProcessor), [arquitectura de su parser](https://mnaoumov.dev/obsidian-markdown-parser/guides/architecture/), [`@lezer/markdown`](https://github.com/lezer-parser/markdown).
- NSH: [TextView](https://nsh.dev/elements/text-view), [diseño interno de TextView](https://github.com/longbridge/nsh/blob/main/docs/dev/text-view.md), [RichEditor](https://nsh.dev/elements/rich-editor.md).
- BamboUI hoy: `components/text/syntax/markdown.cpp`, `include/bamboo/ui/text_run.hpp`, `docs/es/guides/text.md`, `docs/es/components/code_editor.md`.