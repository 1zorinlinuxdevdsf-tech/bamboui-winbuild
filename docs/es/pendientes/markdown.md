---
title: "Markdown nivel Obsidian / NSH"
group: pendientes
order: 20
summary: "Plan histórico y estado entregado del componente markdown nivel Obsidian/NSH: parser con AST/posiciones, renderer de lectura por bloques con streaming y estilos por parte, extensiones, imágenes/math/tablas/virtualización, edición Live Preview por bloque y el conceal pendiente dentro del nodo en code_editor. Referentes: Obsidian, NSH TextView/RichEditor y Zed."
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

> **Estado:** implementado en el [componente markdown](../components/markdown.md).
> Las fases 0–3 y 5 están entregadas, y la fase 4 tiene edición de fuente por
> bloque, Live Preview (conceal) por bloque, ids estables de bloque y
> transacciones de edición. El conceal dentro del nodo y las líneas de alto
> variable en `code_editor` siguen siendo trabajo futuro. La página del
> componente enumera los límites honestos y la API actual; los fragmentos de
> API propuesta más abajo son notas históricas de diseño.

## Estado de las fases

| Fase | Estado | Dónde |
| --- | --- | --- |
| 0 · Parser | Hecho con parser propio (CommonMark + GFM, sin dependencia externa) y un parser inline compartido también usado por el componente text | `components/markdown/syntax/{inline,block,table,frontmatter,unicode,extensions}.cpp` |
| 1 · Lectura básica | Hecho | `ui/build.cpp` |
| 2 · Lectura completa | Hecho: tablas con anchos según contenido, scroll horizontal, caption y copia; código resaltado con caché de proveedor, Wrap, Copy y scrollbars; callouts por tabla de datos; notas con inline y backrefs; anclas; caché de parse; imágenes con SVG/data SVG/loader async/política; math con callback y fallback nativo apilado; virtualización de alto variable con cachés acotadas y salto de anclas | `ui/{build,code,table,images,math,parts,virtual}.cpp`, `logic/{document,image_size,security}.cpp` |
| 3 · Obsidian y streaming | Hecho: wikilinks, embeds con propagación completa de ViewProps y embeds de imagen, `==mark==`, API de tags, frontmatter YAML/TOML con propiedades tipadas y UI editable, math Unicode, `Stream` incremental con instantáneas inmutables y `repair_stream` seguro en diferencial | `syntax/*`, `logic/{streaming,export}.cpp` |
| 4 · Edición | Entregado a nivel de bloque: edición cruda (`editing`/`live_preview` + `on_edit`), claves de estado por id estable de bloque, transacciones/helpers de añadir/borrar/dividir, propiedades editables. Pendiente: conceal dentro del nodo y alto variable en `code_editor` | `ui/{build,parts}.cpp`, `logic/streaming.cpp` |
| 5 · Extensiones de terceros | Hecho: `MarkdownExtension` + `ExtensionRegistry` (reglas inline/bloque, renderers de fence, highlighters, emoji, postprocesadores), más `render_code`, `highlighter`, `syntax_provider`, `render_math`, `resolve_image`, `image_loader`, `resolve_embed`, `labels`, eventos y política de seguridad | `MarkdownTypes.hpp`, `MarkdownApi.hpp`, `syntax/extensions.cpp` |

## Dónde estamos

| Pieza | Hoy |
| --- | --- |
| Parser | `components/markdown/syntax/*`: bloques (títulos, setext, listas/tareas, citas/callouts, tablas, fences, HTML/details, contenedores, definiciones, notas, frontmatter, TOC), árbol inline con offsets exactos y modelo de líneas que preserva tabs, tablas de datos Unicode de case-fold/entidades, compartido con `components/text/syntax/markdown.cpp`. |
| Bloques | Todas las variantes de `Block` son reales con rangos, offsets de tarea, rangos de celda de tabla, ids estables y límites de profundidad. |
| Render | Builders por bloque con runs/fondos de texto, filas flex/grid y viewports scroll; los runs siempre cubren el texto plano; selectable=false llega a todo nodo de texto; parts y labels i18n por parte. |
| Selección | Existe entre nodos (`TextSelection::anchor_node/focus_node`, copia multi-nodo); chrome/casillas/marcadores usan `text_selectable(false)` y desactivan el I-beam. |
| Listas largas | Virtualización de alto variable (opt-in), LRU acotada y thread-safe de alturas por instancia de Ui, hash completo de estilo + `style_version`, mapa medido de anclas para outline/títulos desmontados y remedición incremental. |
| Edición | Edición cruda por bloque y Live Preview conceal por bloque (bloque activo en fuente, resto rico), claves estables de sesión, transacciones y helpers de borrar/dividir, propiedades de frontmatter editables. `code_editor` sigue con alto de línea uniforme y sin conceal/widgets. |
| Extensiones | `MarkdownExtension` / `ExtensionRegistry` formales con callbacks de datos; ningún nombre de herramienta o lenguaje hardcodeado. |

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

## Arquitectura propuesta (plan histórico; lo entregado está resumido arriba)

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
  - tablas → anchos según contenido con scroll horizontal, caption y copia;
  - callouts → caja con icono, color por tipo y plegado;
  - imágenes → nodo `image_path`;
  - math → fase 3.
- **Cache por bloque.** BamboUI reconstruye el árbol en cada frame, así que el
  build de un bloque se memoiza por (hash del bloque, ancho, tema, generación
  de estilos). Un documento de miles de bloques no puede reconstruirse entero
  por frame.
- **Virtualización con alto variable.** Implementada: se mide cada bloque, su
  alto se guarda en una LRU acotada por instancia de Ui con hash completo de
  estilo y solo se montan los bloques cercanos al viewport, como Obsidian.
- **Selección y copia:** la selección entre nodos excluye el chrome mediante
  `text_selectable(false)` y `disable_cursor(Cursor::IBeam)`; copiar como
  formatos está entregado con `export_document()` / botones Copy.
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

## API entregada

La API de producción está documentada en el [componente markdown](../components/markdown.md).
El esbozo original queda sustituido por la superficie real:

```cpp
#include <bamboo/components/markdown/MarkdownApi.hpp>

markdown::ViewProps p;
p.source = texto_nota;                      // o p.document = markdown::parse_cached(texto_nota)
p.options.gfm = true;
p.options.obsidian = true;
p.typography.max_width = 720.0f;
p.parts.heading[0] = [](Element& e) { e.text_color(rgb(0x9B87F5)); };
p.on_link = [&](const markdown::LinkEvent& l) { return open_url(l.href); };
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text);
};
p.labels.translate = [](std::string_view key, std::string_view fallback) {
    return std::string(fallback);
};
p.extensions.push_back(mi_extension);
Element doc = markdown::view(ui, p);

markdown::Document parsed = markdown::parse(texto, p.options);
auto next = markdown::reparse(parsed, texto_nuevo, markdown::Edit{at, removed, inserted});
auto matches = markdown::search(parsed, "consulta");
std::string html = markdown::to_html(parsed);
```

## Fases (plan original; ver estado arriba)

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
- BamboUI hoy: `components/markdown/syntax/{inline,block,table,frontmatter,unicode,extensions}.cpp`, `include/bamboo/ui/text_run.hpp`, `docs/es/guides/text.md`, `docs/es/components/code_editor.md`.