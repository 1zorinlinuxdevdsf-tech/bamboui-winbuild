---
title: "Markdown (markdown)"
group: components
order: 225
summary: "Vista de lectura markdown de producción: parser CommonMark/GFM con extensiones Obsidian/P2, offsets exactos de fuente, tablas con scroll horizontal, código con proveedor/caché/wrap, callouts, math con callback/fallback nativo, imágenes con política asíncrona, propiedades de frontmatter, registro de extensiones, labels/i18n, streaming, edición/live preview, exportación/búsqueda/seguridad y virtualización."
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

> 🌐 [Read in English](../../en/components/markdown.md)

# Markdown — `markdown`

Un documento markdown completo con la tipografía de lectura del tema,
selección real de texto, offsets exactos al fuente y hooks para cada punto de
extensión. El core solo aporta primitivas (texto con runs/fondos, div, flex,
grid, scroll).

- Manifiesto: `components/markdown/data/component.json` (id `markdown`)
- API tipada: `include/bamboo/components/markdown/MarkdownApi.hpp`
- Modelo: `MarkdownDocument.hpp` · Props/eventos/extensiones/labels: `MarkdownTypes.hpp`
- Implementación: `components/markdown/{syntax,logic,ui,api}/`
- Ejemplos: tarjetas **Markdown** en `examples/text/cards/markdown.cpp`; demo
  de lectura y edición en `examples/demostration/marginalia`; notas en mesa,
  safelight, relay y `examples/effects_lab`.

## Qué cubre

| Bloque | Render |
| --- | --- |
| Párrafo y título (1–6) | Un nodo de texto con runs; anclas `key#slug`; `heading_permalinks` opcional y atributos `{#id .class}` |
| Listas ordenadas, viñetas y anidadas | Celda de marcador (chrome) + columna de contenido; `start` ordenado (incluido 0), marcadores grandes; glifo de viñeta ciclado por nivel; casillas de tarea |
| Tabla GFM | Anchos de columna según contenido, scroll horizontal, caption (línea `Table:` de Pandoc), botón Copy, alineación, celdas con code spans con pipes/escapes y celdas faltantes/sobrantes |
| Cita | Barra lateral + contenido |
| Callout `> [!type]± Título` | Tabla de tipos por datos (color/título/icono), plegado, iconos opcionales; alertas GitHub cuando `obsidian=false` y `gfm=true` |
| Contenedor `:::` | Caja con título parseado y bloques anidados |
| Lista de definiciones `Term\n: Def` | Término en negrita + definiciones indentadas |
| `<details><summary>` | Etiquetas sin distinguir mayúsculas, atributo `open` real, cuerpo en la misma línea, details anidados, límite `max_depth`, fallback HTML seguro si está malformado; `Parts::details` |
| Código cercado e indentado | Caja, cabecera con lenguaje, Copy, botón Wrap, números de línea, scrollbars horizontal/vertical visibles, tokens en caché (SyntaxProvider/tree-sitter → highlighter de extensión → `ViewProps::highlighter` → incorporado), `render_code`/renderers de fence por extensión |
| Separador `---` | Línea de 1 px |
| Math `$$…$$` / `\[…\]` | Callback `ViewProps::render_math`; expresiones simples usan `tex_to_unicode`; fórmulas estructuradas (`\frac`, `\sqrt`, matrices) tienen fallback nativo apilado con flex |
| Frontmatter YAML/TOML | Propiedades tipadas (string, number, bool, date, list, object, null), tags, valores editables opcionales, soporte BOM |
| HTML de bloque | Texto monoespaciado apagado y sujeto a `selectable` (nunca se ejecuta) |
| Notas al pie | Orden de referencia, notas inline `^[texto]`, definiciones deduplicadas, sección con backrefs clicables |
| `[TOC]` / `[[toc]]` | `BlockKind::Toc` renderizado como outline con `Options::toc` |
| Edición / Live Preview | Clic en un bloque de nivel superior → fuente cruda; cada tecla parchea el buffer del host; Esc vuelve. `live_preview` activa el mismo modo conceal a nivel de bloque |

| Inline | Render |
| --- | --- |
| `**fuerte**`, `*cursiva*`, `***ambas***`, `~~tachado~~` | Peso, cursiva, tachado |
| `==resaltado==` / `<mark>` | Fondo del tema aplicado recursivamente a runs anidados (negrita/enlace/código/imágenes preservados) |
| ``código`` | Run monoespaciado con fondo `Typography::code_bg` vía `TextRun::background` |
| `[texto](href "title")`, autolinks, URLs/emails desnudos, referencias | Run de enlace con hit box y tooltip opcional; `LinkEvent` lleva `href/title/safe` |
| `[[nota#sección\|alias]]` | Wikilink (`LinkKind::Wiki`) |
| `![[nota]]` / `![[imagen.png]]` | Embed resuelto por el host, o pipeline de imágenes para extensiones de imagen; propagación completa de ViewProps y guardia RAII de profundidad |
| `#tag` | Chip clicable (`LinkKind::Tag`); `Document::tags()/tag_counts()` |
| `$tex$` / `\(tex\)` / `\[tex\]` | Unicode o callback inline `render_math` |
| `<kbd>`, `<sup>`, `<sub>`, `<mark>`, `<b>`, `<i>`, `<br>`, `^sup^`, `~sub~` | Estilo equivalente / scripts Obsidian |
| `:rocket:` y la tabla completa de shortcodes de GitHub (1837 nombres) | Emoji; las extensiones pueden añadir/sobrescribir nombres |
| `&copy;`, `&NotEqualTilde;`, `&#65;` | Tabla completa de entidades HTML5 con nombre + numéricas; referencias inválidas/surrogadas → U+FFFD |
| Saltos duros y suaves | `\n` real / espacio |
| Puntuación inteligente / autolinks de email opcionales | `Options::smart_punctuation`, `Options::email_autolinks` |

## Lo más simple

```cpp
#include <bamboo/components/markdown/MarkdownApi.hpp>

Element doc = markdown::view(ui, readme);
```

El parse se cachea por fuente, opciones y límites (`parse_cached`), así que
llamarlo en cada build solo cuesta un hash si nada cambió.

Por el registro, con las props escalares del manifiesto:

```cpp
Element doc = ui.components().create(
    "markdown", ui,
    Props{}.set("source", readme).set("scroll", true).set("key", "readme"));
```

## Props del manifiesto

Defaults exactos de `components/markdown/data/component.json`:

| Prop | Tipo | Default | Equivale a |
| --- | --- | --- | --- |
| `source` | string | `""` | `ViewProps::source` |
| `key` | string | `"md"` | Namespace de estado, anclas y scroll |
| `selectable` | boolean | `true` | Selección de texto en todo (chrome excluido) |
| `streaming` | boolean | `false` | Reparación de marcas abiertas + overlay de caret |
| `streaming_caret` | string | `"block"` | `block`, `none` o `svg` |
| `streaming_svg` / `_width` / `_height` | string / number | `""` / `0` / `0` | SVG y tamaño del caret |
| `streaming_color` | string | `""` | Tinte del caret (vacío = `theme.primary`) |
| `scroll` | boolean | `false` | Viewport vertical propio |
| `copy_button` | boolean | `true` | Botón Copy en código/tabla/math |
| `line_numbers` | boolean | `false` | Gutter de código |
| `highlight` | boolean | `true` | Resaltado de código |
| `show_properties` | boolean | `true` | Caja de frontmatter |
| `footnotes_section` / `show_footnote_backrefs` | boolean | `true` | Sección de notas y backrefs ↩ |
| `show_outline_active` | boolean | `true` | Entrada activa del outline |
| `callout_icons` | boolean | `true` | Icono inicial de callouts |
| `code_max_height` | number | `0` | Altura máxima con scroll en ambos ejes |
| `code_wrap` | boolean | `false` | Estado inicial de Wrap en código |
| `math_typeset` | boolean | `true` | Fallback nativo para math de bloque estructurada |
| `heading_permalinks` | boolean | `false` | Añade `#` clicable que copia `#slug` |
| `properties_editable` | boolean | `false` | Valores de propiedades editables (requiere `on_property_change` en API tipada) |
| `style_version` | number | `0` | Token explícito de invalidación de caché de virtualización |
| `search_query` / `search_case_sensitive` / `search_highlight` | string / bool | `"" / false / true` | Resaltado de búsqueda inline |
| `editing` / `live_preview` | boolean | `false` | Edición por bloques / Live Preview a nivel de bloque (requieren `on_edit` en API tipada) |
| `edit_hint` / `edit_hint_active` | string | defaults | Pistas de edición |
| `gfm` / `obsidian` | boolean | `true` | Dialectos base |
| `math` / `frontmatter` / `emoji` / `html` | boolean | `true` | Interruptores de sintaxis |
| `containers` / `definitions` / `block_ids` / `heading_attributes` | boolean | `true` | Sintaxis de bloque P2 |
| `inline_footnotes` / `super_script` / `email_autolinks` | boolean | `true` | Extensiones inline |
| `smart_punctuation` | boolean | `false` | `--`/`---`/`...`/comillas tipográficas |
| `toc` | boolean | `false` | `[TOC]` / `[[toc]]` → bloque `Toc` |
| `max_depth` / `max_columns` | number | `32` / `64` | Límites de recursión/columnas de tabla |
| `size` / `line_height` / `max_width` | number | `0` / `1.6` / `0` | Escalares de tipografía |
| `code_scale` / `code_family` | number / string | `0.9` / `"monospace"` | Tipografía de código |
| `image_allow_remote` / `image_allow_data` / `image_allow_svg` | boolean | `false` / `true` / `true` | Política de imágenes |
| `virtualize` / `virtual_width` / `virtual_height` / `virtual_overscan` | bool/number | `false` / `0` / `0` / `400` | Ventana virtual |

Los callbacks y lo no escalar (enlaces, tareas, embeds, renderers de
código/imagen/math, extensiones, labels, seguridad, imágenes propias) son
solo de la API tipada.

## API tipada: `ViewProps`

```cpp
markdown::ViewProps p;
p.source = nota;                 // o p.document = markdown::parse_cached(nota)
p.key = "readme";                // namespace de estado/anclas/scroll
p.options.gfm = true;            // tablas, tareas, tachado, autolinks, notas
p.options.obsidian = true;       // [[wiki]], ![[embed]], callouts, ==mark==, #tags
p.options.math = true;           // $inline$, $$bloque$$, \(…\), \[…\]
p.options.frontmatter = true;    // YAML --- o TOML +++ inicial
p.options.containers = true;     // contenedores :::
p.options.definitions = true;    // listas de definiciones
p.options.block_ids = true;      // ^id final
p.options.heading_attributes = true; // {#id .class}
p.options.inline_footnotes = true;
p.options.super_script = true;
p.options.smart_punctuation = false;
p.options.email_autolinks = true;
p.options.toc = false;
p.options.max_depth = 32;
p.options.max_input_bytes = 4u * 1024u * 1024u; // más max_blocks/inlines/columns/table rows/footnotes/refs

p.typography.size = 15.0f;
p.typography.line_height = 1.6f;
p.typography.block_gap = 0.0f;
p.typography.heading_scale = {2.0f, 1.55f, 1.3f, 1.12f, 1.0f, 0.92f};
p.typography.heading_weight = FontWeight::SemiBold;
p.typography.heading_weight_num = 0.0f;
p.typography.max_width = 720.0f;
p.typography.code_family = "monospace";
p.typography.code_scale = 0.9f;
p.typography.code_bg = colors::transparent;
p.typography.mark_bg = colors::transparent;
p.typography.search_bg = colors::transparent;
p.typography.table_header_bg = colors::transparent;

p.selectable = true;
p.streaming = false;
p.streaming_caret = markdown::StreamingCaretMode::Block; // Block | None | Svg
p.streaming_svg = "<svg ...>";
p.streaming_svg_width = 18.0f;
p.streaming_svg_height = 18.0f;
p.streaming_color = colors::transparent;
p.scroll = false;
p.copy_button = true;
p.line_numbers = false;
p.highlight = true;
p.show_properties = true;
p.footnotes_section = true;
p.show_footnote_backrefs = true;
p.show_outline_active = true;
p.callout_icons = true;
p.resolve_callout_icon = [](std::string_view type) -> std::string {
    // "<svg …>" crudo (teñido), un glifo corto, o "" para ocultarlo
    return type == "note" ? std::string() : std::string();
};
p.code_max_height = 0.0f;
p.code_wrap = false;
p.math_typeset = true;
p.heading_permalinks = false;
p.properties_editable = false;
p.on_property_change = [&](std::string_view key, std::string_view value) {
    // actualiza el frontmatter del fuente para `key`
};
p.style_version = 0;             // súbelo para invalidar la virtualización

p.search_query = "";
p.search_case_sensitive = false;
p.search_highlight = true;

p.editing = false;
p.live_preview = false;
p.edit_hint = "Clic en un bloque para editarlo";
p.edit_hint_active = "Editando fuente · Esc para volver";
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text); // el host posee el buffer
};
p.embed_depth = 3;

p.virtualize = false;
p.virtual_width = 720.0f;
p.virtual_height = 600.0f;
p.virtual_overscan = 400.0f;

Element doc = markdown::view(ui, p);
```

### Tipografía y colores

`Typography` es opcional campo a campo: tamaño 0 o color transparente se
resuelve desde el tema actual, así que `ViewProps{}` ya encaja con la app.

Campos: `size`, `line_height`, `block_gap`, `heading_scale[6]`,
`heading_weight`, `heading_weight_num`, `font_family`, `code_family`,
`code_scale`, `max_width`, colores `text, muted, heading, link, border, code_bg,
mark_bg, tag_bg, quote_bar, search_bg, table_header_bg` y `syntax` (`keyword,
type, function, string, number, comment, constant, op, punctuation, property,
tag, attribute, inserted, deleted, heading`).

```cpp
p.typography.syntax.keyword = rgb(0xFF7AB6);
p.typography.syntax.string = rgb(0x9ECE6A);
p.typography.code_bg = with_alpha(t.fg_muted, 0.12f);
```

## Labels / i18n

Todos los textos de UI viven en `ViewProps::labels` (`Labels`). El host puede
fijar campos o instalar `labels.translate(std::string_view key,
std::string_view fallback)`, que gana sobre los campos. Claves integradas:

`copy`, `copied`, `copy_table`, `copy_math`, `copy_markdown`, `copy_html`,
`copy_plain`, `properties`, `footnotes`, `details`, `code`, `outline`, `toc`,
`image_unavailable`, `image_loading`, `image_blocked`, `footnote_back`,
`edit_block`, `task_checkbox`, `code_wrap` y `callout.<type>` para títulos de
callout por defecto.

```cpp
p.labels.translate = [](std::string_view key, std::string_view fallback) {
    if (key == "copy") return std::string("Copiar");
    if (key == "properties") return std::string("Propiedades");
    if (key == "callout.warning") return std::string("Aviso");
    return std::string(fallback);
};
```

## Estilo por partes: `Parts`

Cada hook recibe el `Element` de esa parte después del estilo por defecto,
así que puede cambiar lo que quiera (fondo, borde, radio, tipografía…).
Partes disponibles:

`document`, `paragraph`, `heading[6]`, `heading_permalink`, `quote`, `callout`,
`callout_type[<type>]`, `callout_head`, `callout_icon`, `callout_title`,
`container`, `definition`, `details`, `code_block`, `code_header`,
`code_body`, `math_block`, `list`, `list_item`, `list_marker`, `table`,
`table_row`, `table_header`, `table_caption`, `table_header_cell`,
`table_cell`, `rule`, `image`, `image_caption`, `footnote_ref`,
`footnote_item`, `footnotes`, `properties`, `property_key`, `property_value`,
`toc`.

## Eventos

### Enlaces — `on_link`

Recibe todo clic de enlace antes de la navegación integrada y devuelve `true`
si lo maneja. Campos de `LinkEvent`: `kind` (`External`, `Anchor`, `Wiki`,
`Footnote`, `Tag`), `href` (crudo, tal como se escribió), `target`,
`fragment`, `title` (título markdown si existe) y `safe` (validado con
`p.security`; `false` para esquemas rechazados como `javascript:`).

```cpp
p.on_link = [&](const markdown::LinkEvent& link) {
    switch (link.kind) {
        case markdown::LinkKind::External:
            if (link.safe) open_url(link.href);
            return true;
        case markdown::LinkKind::Wiki:     open_note(link.target, link.fragment); return true;
        case markdown::LinkKind::Tag:      search_tag(link.target); return true;
        default:                           return false; // anclas/notas
    }
};
```

Fallback integrado (sin handler o si devuelve `false`): las anclas y notas
llaman a `markdown::scroll_to_anchor(ui, key, id, margin)` (nodo montado o
mapa de anclas medidas virtual), wiki/tag se consumen, las URLs externas se
abren solo si `event.safe` es true; los enlaces externos inseguros se
consumen en vez de abrirse. El href crudo siempre llega a tu handler, así que
valídalo antes de abrirlo.

Los títulos de enlaces e imágenes adjuntan tooltips al pasar el ratón cuando
el componente tooltip está disponible; las imágenes muestran el título como
caption visible.

### Tareas — `on_task_toggle`

```cpp
p.on_task_toggle = [&](const markdown::TaskEvent& task) {
    markdown::toggle_task(source, task.offset, task.checked);
    save(source);
};
```

`task.offset` es el byte exacto del carácter entre corchetes en el fuente
(incluidas tabulaciones), `task.text` el texto del ítem y `task.block_id` el id
estable del bloque. Sin handler, los overrides se guardan en `Ui::state()`
indexados por id estable de bloque.

## Resolución de contenido

### Imágenes, SVG, data URLs y loader asíncrono

Las rutas locales relativas se resuelven contra `base_path` en sandbox (la
normalización léxica rechaza escapes con `..`). `resolve_image` gana sobre
`base_path`. Las cabeceras PNG/JPEG/GIF/WebP/BMP se leen con una LRU acotada y
thread-safe; los SVG de archivo/data se miden por width/height/viewBox y se
pintan inline. La fórmula de retrato limita alto a 460 px y ancho disponible
preservando el aspecto.

```cpp
p.base_path = "assets";
p.resolve_image = [&](std::string_view src) { return vault_path(src); };
p.security.sandbox_base_path = true;
p.image_limits.allow_local_files = true;
p.image_limits.allow_svg = true;
p.image_limits.allow_data = true;
p.image_limits.allow_remote = false;   // opt-in
p.image_limits.max_file_bytes = 16u * 1024u * 1024u;
p.image_limits.max_data_bytes = 4u * 1024u * 1024u;
p.image_limits.max_pixels = 64 * 1024 * 1024;
p.image_loader = [&](const markdown::ImageRequest& req) -> markdown::ImageResult {
    markdown::ImageResult result;
    // Devuelve Pending mientras llega/decodifica en async; llama
    // ui.request_repaint() al terminar. Ready puede llevar path, svg o rgba.
    result.status = markdown::ImageResult::Status::Pending;
    return result;
};
```

Las URLs remotas y los data payloads que no son SVG nunca bloquean el hilo de
UI: sin loader (o con la política apagada) se dibuja un placeholder seguro con
el texto alternativo y una etiqueta de bloqueo/no disponible. `resolve_embed`
resuelve `![[nota]]`; `![[imagen.png]]` va al pipeline de imágenes. Todos los
campos de `ViewProps` (parts, labels, render_code, highlighter,
code_max_height, callout_icons, resolve_callout_icon, security, política/loader
de imágenes y extensiones) se propagan con `ui::inherit_view_props()`, con
guardia RAII de profundidad limitada por `embed_depth`.

### Hooks de código y math

```cpp
p.render_code["mermaid"] = [](Ui& ui, const markdown::CodeBlockInfo& c) {
    return mermaid_view(ui, c.code);
};
p.highlighter = [&](std::string_view lang, std::string_view code) {
    return my_tokens(lang, code); // mismo contrato TokenKind/offsets
};
p.syntax_provider = &my_syntax_provider; // code_editor::SyntaxProvider opcional
p.render_math = [](Ui& ui, const markdown::MathInfo& math) {
    return my_math_view(ui, math.tex, math.block);
};
```

- `render_code` (props) se consulta antes de los renderers de fence de
  extensión; ambos corren antes del bloque de código integrado.
- Orden de resaltado: `highlighter` → `syntax_provider` (query tree-sitter
  `highlights`) → highlighter de extensión → lexer incorporado. Los tokens se
  cachean en una LRU acotada y thread-safe por lenguaje, hash de código y
  proveedor; la paleta se aplica por frame desde tema/`SyntaxColors`.
- `render_math` recibe fórmulas inline y de bloque; sin él,
  `tex_to_unicode` cubre math simple y los bloques estructurados usan el
  fallback nativo apilado si `math_typeset` está activo. `tex_has_structure()`
  detecta `\frac`/`\sqrt`/matrices/sumas.

## Extensiones — `MarkdownExtension` y `ExtensionRegistry`

Las extensiones son callbacks de datos; ningún nombre de lenguaje o
herramienta está hardcodeado en el componente.

```cpp
markdown::MarkdownExtension ext;
ext.name = "mi-sintaxis";
ext.inline_rules.push_back({"at", [](std::string_view src, size_t pos,
                                    const markdown::InlineRuleContext&,
                                    markdown::Inline& out, size_t& consumed) {
    if (src.substr(pos, 2) != "@@") return false;
    out.kind = markdown::InlineKind::Text;
    out.text = "hola";
    consumed = 2;
    return true;
}});
ext.block_rules.push_back({"bang", [](std::string_view line, uint32_t offset,
                                      const markdown::BlockRuleContext&,
                                      std::vector<markdown::Block>& out,
                                      size_t& consumed) {
    if (line.rfind("!!!", 0) != 0) return false;
    markdown::Block b;
    b.kind = markdown::BlockKind::Paragraph;
    b.range = {offset, offset + uint32_t(line.size())};
    b.text = "bloque custom";
    out.push_back(b);
    consumed = 1;
    return true;
}});
ext.fence_renderers["mi-lang"] = [](Ui& ui, const markdown::CodeBlockInfo& info) {
    return my_fence(ui, info.code);
};
ext.highlighter = [](std::string_view, std::string_view code) {
    return std::vector<markdown::Token>{};
};
ext.emoji["mytag"] = "★";
ext.postprocessors.push_back([](markdown::Document& doc) { /* transformar */ });

markdown::register_extension(ext);       // registro global (proceso)
p.extensions.push_back(ext);             // por vista, tras el global

// Forma con registro local:
markdown::ExtensionRegistry registry;
registry.add(ext);
p.extensions = registry.snapshot();
markdown::clear_extensions();
```

`BlockRuleContext` lleva el fuente completo, depth y max_depth;
`InlineRuleContext` lleva opciones, referencias, offset base y profundidad.
Las reglas se prueban en orden inverso de registro (gana la última/local).
Los postprocesadores corren tras el parse y antes de asignar los ids estables.

## Parser sin UI

```cpp
markdown::Document d = markdown::parse(source);          // o parse(source, opts, exts)
d.headings();        // [{level, text, id, range}]
d.plain_text();      // incluye notas y texto visible del HTML
d.properties;        // vector<pair<key, value>> con valores de display
d.property_info;     // lista tipada Property (String/Number/Boolean/Date/List/Object/Null)
d.tags();            // tags únicos (inline + frontmatter), tag_counts()
d.footnotes;         // [{label, number, blocks, range}]
d.references;        // [label]: href "title"
d.options;           // opciones del parse (usadas por reparse)

markdown::walk(d, [](const markdown::Block& b, int depth) { /* … */ });
```

Utilidades:

| Función / tipo | Qué hace |
| --- | --- |
| `parse(source, options, extensions)` | Parse completo con lista de extensiones |
| `parse_cached(source, options)` | `shared_ptr<const Document>` con LRU de 48 entradas para `view()` |
| `parse_inline(text, options)` | Solo fase inline |
| `register_extension / clear_extensions / registered_extensions` | Helpers del `ExtensionRegistry` global |
| `ExtensionRegistry` | `add`, `clear`, `snapshot`, `global()` |
| `slug(text)` | Ancla Unicode estilo GitHub (`"Café, World!" → "café-world"`) y dedup al parsear |
| `plain_text(inlines)` | Texto plano de un árbol inline |
| `toggle_task(source, offset, checked)` | Alterna `[ ]` ↔ `[x]` en el fuente |
| `tex_to_unicode(tex)` / `tex_has_structure(tex)` | Aproximación Unicode; detección de fórmula estructurada |
| `highlight(lang, code)` | Tokens del resaltador incorporado |
| `repair_stream(source)` | Cierra marcas/fences/frontmatter/enlaces abiertos al final |
| `outline(ui, doc, key, max_level)` / `outline(ui, doc, OutlineProps)` | TOC clicable con estado activo y salto de anclas virtuales |
| `scroll_to_anchor(ui, key, id, margin)` | Desplaza anclas montadas o virtualizadas |
| `clear_virtual_cache()` | Limpia las cachés acotadas de alturas/anclas virtuales |
| `apply_edit(source, edit)` / `apply_transaction(source, tx)` | Ediciones por byte / transacción sin solapes de atrás hacia delante |
| `delete_block_edit(block)` / `split_block_edit(block, at, sep)` | Helpers de edición para keymaps del host |
| `reparse(previous, source, edit)` | Reparse incremental del sufijo superior (fallback completo para globales) |
| `to_markdown` / `to_html` / `export_document` | Serializadores del AST; OutputFormat::{Markdown,Html,Plain} |
| `search(doc, query, SearchOptions)` | Coincidencias Unicode con rangos, índice de bloque y contexto |
| `is_safe_url(href, SecurityOptions)` | Validación de esquemas para enlaces |
| `resolve_sandbox_path(base, src, policy)` | Normaliza rutas y rechaza traversal |
| `parse_cached` / `view` / `outline` | Entradas principales de UI |

### Modelo

`Block` lleva `kind`, `range` (offsets exactos en bytes), `level`,
`inlines`, `children`, `text`, `info`, `id`, `block_id` (`^id`), `classes`,
`stable_id`, `content_offset`, más `ordered/start/tight/marker/task/task_offset`
(listas), `fold` (callouts/details), `aligns/rows/caption` (tablas). `Inline`
lleva `kind`, `text`, `href`, `title`, `children` y `range`. `TableCell` lleva
`content` y `range`. Los rangos tienen en cuenta tabulaciones con el modelo de
líneas y el mapeo columna→byte; los mapas inline mantienen exactos los escapes
de tabla y prefijos de contenedor cuando son mapeables por byte.

`BlockKind`: `Paragraph`, `Heading`, `ThematicBreak`, `CodeBlock`,
`MathBlock`, `Quote`, `Callout`, `List`, `ListItem`, `Table`, `Html`,
`Details`, `FootnoteDef`, `Frontmatter`, `Container`, `Definition`, `Toc`.

`InlineKind`: `Text`, `Strong`, `Emphasis`, `Strikethrough`, `Highlight`,
`Code`, `Link`, `Image`, `WikiLink`, `Embed`, `Math`, `Tag`, `FootnoteRef`,
`Kbd`, `Html`, `SoftBreak`, `LineBreak`, `Superscript`, `Subscript`.

### Opciones y límites

Interruptores de `Options` (`gfm`, `obsidian`, `math`, `frontmatter`, `emoji`,
`html`, `containers`, `definitions`, `block_ids`, `heading_attributes`,
`inline_footnotes`, `super_script`, `smart_punctuation`, `email_autolinks`,
`toc`) y límites (`max_depth = 32`, `max_input_bytes = 4 MiB`,
`max_blocks = 100000`, `max_inlines = 200000`, `max_columns = 64`,
`max_table_rows = 50000`, `max_frontmatter_bytes = 1 MiB`,
`max_inline_depth = 32`, `max_math_depth = 64`, `max_footnotes = 4096`,
`max_references = 4096`). Los límites se aplican en la recursión (citas,
listas, details, notas, HTML/math inline) y los ejercita el fuzz harness.

## Streaming

Dos niveles:

```cpp
// 1 · Vista en streaming: repara marcas abiertas y pinta un caret.
p.streaming = true;
p.streaming_caret = markdown::StreamingCaretMode::None; // o Svg + streaming_svg
p.streaming_svg = "<svg xmlns=\"...\" viewBox=\"0 0 24 24\">...</svg>";

// 2 · Documento incremental: los bloques estables quedan compartidos/inmutables.
markdown::Stream stream;
stream.append("La respuesta **llega");
stream.append(" por partes**.");
auto doc = stream.document();    // shared_ptr<const Document>
p.document = doc;                // sin copia
```

`Stream` reparsea solo el último bloque superior mientras el documento tiene
un único dueño (reutiliza el vector del prefijo estable sin copias profundas);
si alguien conserva una instantánea antigua, se produce un documento inmutable
nuevo para que los frames viejos no cambien. Notas/referencias y frontmatter
abierto desde el byte 0 fuerzan reparse completo; el frontmatter que llega
tarde se cierra en `repair_stream()` para que las propiedades aparezcan en
cuanto existe la apertura/contenido. `repair_stream` entiende fences por
carácter y longitud, cierra code spans por longitud de run, cierra grupos
`**`/`*`/`__`/`_`/`~~`/`==`/`$`, enlaces parciales `](…` y frontmatter
abierto. El caret de streaming es un overlay absoluto sobre la última línea
envuelta del bloque final de texto, y sobre el último bloque no textual
(código/tabla/math/imagen/HTML/embed) si el documento termina en uno.

## Edición por bloques y Live Preview

```cpp
std::string source = nota;
markdown::ViewProps p;
p.source = source;
p.editing = true;              // o p.live_preview = true (conceal por bloque)
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text);
    guardar(source);
};
p.key = "nota";
Element doc = markdown::view(ui, p);
```

- Clic en un bloque superior (párrafo, título, lista, cita, callout, tabla,
  fence, HTML, details, contenedor, definición) para editar su markdown crudo.
- Cada tecla llama a `on_edit(begin, end, text)` con el rango exacto de bytes
  del fuente actual y el texto completo nuevo del bloque.
- Esc cierra el editor y vuelve a la vista rica.
- El estado de UI (claves de plegado/copia/tarea) usa `Block::stable_id`
  calculado por contenido + ocurrencia, así que editar un bloque anterior no
  reasigna el estado de los demás. La sesión de edición usa una clave estable
  para conservar foco/buffer durante el tecleo.
- La edición se desactiva si `source` está vacío (incluidos documentos
  pre-parseados sin fuente) o falta `on_edit`.
- `markdown::apply_transaction`, `delete_block_edit` y `split_block_edit`
  aportan transacciones para keymaps de añadir/borrar/dividir bloques. El host
  puede usar `on_property_change` con `properties_editable` para el frontmatter.
- **Live Preview** aquí es conceal a nivel de bloque orientado a fuente: el
  bloque activo muestra las marcas crudas y el resto se pinta rico. El conceal
  dentro del nodo editable y las líneas de alto variable en `code_editor`
  siguen siendo trabajo futuro; este componente no lo sobrevende.

## Seguridad, copiar como y búsqueda

- `SecurityOptions` valida enlaces (`is_safe_url`): javascript/vbscript se
  rechazan por defecto; `data:`, `file:` y enlaces externos se configuran con
  `allowed_schemes` y banderas booleanas; las rutas de imagen van en sandbox
  con `resolve_sandbox_path`. El href crudo siempre llega a `on_link` con
  `safe` calculado; los enlaces externos inseguros nunca se abren solos.
- Los botones Copy de código/tabla/math usan labels i18n y claves estables.
  `export_document(doc, OutputFormat::Markdown|Html|Plain)` ofrece copiar como
  formatos. `to_html` escapa texto, bloques HTML crudos y hrefs inseguros.
- `ViewProps::search_query` resalta coincidencias en runs con
  `Typography::search_bg`; `search(doc, query, options)` devuelve
  `SearchMatch` (`range`, `text`, `block_index`, `context`), incluidas notas al
  pie y case folding Unicode.

## Virtualización

```cpp
p.scroll = true;
p.virtualize = true;
p.virtual_width = 720.0f;
p.virtual_height = 600.0f;
p.virtual_overscan = 400.0f;
```

1. El primer frame construye todos los bloques; un timer post-layout mide las
   alturas exactas (claves wrapper `key#block:N`) y las guarda en una LRU
   acotada y thread-safe indexada por instancia de `Ui`, clave de vista, hash
   completo de estilo y ancho.
2. Los frames siguientes montan solo `[scroll - overscan, scroll + height +
   overscan]` con espaciadores exactos arriba y abajo; las alturas montadas se
   remiden de forma incremental.
3. El hash de estilo cubre escalas/pesos/familias/colores de tipografía,
   opciones, max_width, ajustes de código, labels, búsqueda, presencia y tipo
   de parts/hooks; `ViewProps::style_version` es una válvula explícita para
   parts custom con datos capturados. Cambiar fuente/estilo/ancho invalida la
   caché y remide.
4. `outline()` y los enlaces internos saltan a títulos desmontados mediante el
   registro acotado de anclas (offsets medidos), y el outline resalta el
   título activo según el offset de scroll.
5. `clear_virtual_cache()` limpia las cachés de alturas y anclas.

Requiere `scroll`, `source`, tamaño de viewport y edición apagada; si no, cae
a render completo. La medición de 2000 bloques es un smoke benchmark en
`tests/markdown_ui_test.cpp` (el primer frame construye todos por diseño).

## Tests

```bash
cmake --build build --target bamboo_markdown_tests bamboo_markdown_extended_tests \
    bamboo_markdown_ui_tests bamboo_markdown_conformance_tests bamboo_markdown_fuzz_tests
ctest --test-dir build -R markdown --output-on-failure
```

Targets:

- `markdown` (`tests/markdown_test.cpp`): suite original de parser/utilidades/stream/UI.
- `markdown_extended`: offsets/tabulaciones exactos, tablas, details,
  entidades/Unicode, frontmatter/TOML/BOM, extensiones, diferencial de stream
  en cada byte, transacciones/reparse de edición, callouts,
  contenedores/definiciones/TOC/notas, exportación/búsqueda/seguridad,
  puntuación inteligente/email/emoji.
- `markdown_ui`: runs de highlight anidados, fondos de código inline,
  selectable=false en todo, scrollbars/parts/copy/i18n de código y tablas,
  callback/native typeset de math, imágenes locales/SVG/data/loader remoto,
  propagación de props en embeds, caret de streaming en bloques no textuales,
  invalidación/hash de estilo/outline/benchmark 2000 bloques de
  virtualización, estado estable de edición/live preview/código crudo,
  propiedades editables, resaltado de búsqueda, permalinks, backrefs de notas
  y TOC.
- `markdown_conformance`: corpus embebido autocontenido CommonMark/GFM/Obsidian
  (tipos del AST, texto plano, HTML, invariantes de serializadores, rangos,
  interruptores de opciones, límites, parser compartido de text).
- `markdown_fuzz`: fuzz/estrés determinista de mutaciones sobre parse, inline,
  repair, serializadores, búsqueda, chunks de Stream, límites/profundidad y
  anidado TeX (compatible con ASAN; ejecutable bajo ASAN en CI si se desea).

## Límites honestos

- **Live Preview por bloque, no conceal en el nodo**: el bloque activo muestra
  fuente cruda; ocultar marcas dentro de un solo nodo editable necesita líneas
  de alto variable/widgets en `code_editor` y no está implementado aquí.
- **Math**: `tex_to_unicode` más fallback nativo apilado para
  fracciones/raíces/matrices; no es un motor TeX completo (scripts/límites/saltos
  dentro de math son aproximados). Usa `render_math` para un motor real.
- **Imágenes inline** dentro de una frase se pintan como chips de alt; las
  imágenes sueltas y embeds son widgets de imagen reales (el core no tiene
  layout de adjuntos inline).
- **Imágenes**: payloads remotos/data necesitan `image_loader` (el integrado
  cubre archivos locales y data SVG); la lectura de cabecera local es síncrona
  pero diminuta y cacheada; el decode raster completo sigue siendo asíncrono en
  el renderer.
- **Resaltado de código**: las queries del syntax provider se compilan por
  entrada de caché; no hay edición incremental del árbol dentro del fence.
- **HTML** nunca se ejecuta; la exportación HTML escapa los bloques HTML crudos.
- **Serializadores** reconstruyen desde el AST, no son el fuente byte a byte;
  los escapes pueden normalizarse.
- **Estado activo del outline virtual** depende del registro de anclas medidas
  (vistas virtualizadas) o del `OutlineProps::active_id` explícito; el estado
  activo derivado del scroll en vistas no virtuales es best-effort.
- **Streaming** cae a reparse completo mientras haya construcciones globales
  (notas/definiciones de referencia/frontmatter abierto).

## Arquitectura

```
components/markdown/
  syntax/line_model.hpp      tabs/columnas; bytes crudos + offsets exactos
  syntax/unicode.{hpp,cpp}   UTF-8, case-fold/lower, entidades (tablas de datos)
  syntax/entities_data.inc   tabla HTML5 generada
  syntax/unicode_data.inc    tablas de caja generadas
  syntax/unicode_word_data.inc rangos de palabra generados
  syntax/table.{hpp,cpp}     splitting por code spans/escapes, mapas de celda
  syntax/frontmatter.{hpp,cpp} propiedades tipadas YAML/TOML
  syntax/block.cpp           parser de bloques, details/callouts/contenedores/tablas
  syntax/inline.cpp          parser inline compartido (también usado por text)
  syntax/math.cpp            TeX -> Unicode + detección de estructura
  syntax/highlight.cpp       lexers incorporados
  syntax/highlight_internal.hpp / highlight_engine.cpp  SyntaxProvider + LRU
  syntax/extensions.cpp      ExtensionRegistry + helpers de parse
  logic/document.cpp         utilidades de Document, slug, caché, tags
  logic/streaming.cpp        repair_stream, Stream, transacciones/reparse
  logic/export.cpp           serializadores Markdown/HTML/plano, búsqueda
  logic/security.cpp         política de URLs, rutas sandbox
  logic/image_size.cpp       cabeceras de imagen incl. SVG + LRU acotada
  ui/MarkdownUi.hpp          Ctx/estado/declaraciones
  ui/build.cpp               documento, párrafo/listas/details/properties/footnotes/outline
  ui/inline.cpp              runs inline, highlight recursivo, split de búsqueda
  ui/code.cpp                bloque de código, caché/proveedor, wrap, scrollbars
  ui/table.cpp               anchos por contenido, scroll, caption/copy
  ui/images.cpp              pipeline de imágenes, política, loader, caché, placeholders
  ui/math.cpp                render_math + fallback nativo de typeset
  ui/parts.cpp               tabla de callouts, contenedores, embeds, editor de bloque
  ui/labels.cpp              lookup de Labels + botón Copy compartido
  ui/virtual.cpp             cachés acotadas de alturas/anclas, medición
  api/api.cpp                view/outline entrada de registro + mapeo del manifiesto
  data/component.json        manifiesto
```

Añadidos del core usados por Markdown y compartidos con otros componentes:
`TextRun::background/background_radius` (el renderer omite el fondo automático
de código cuando hay un background explícito; la caché de layout lo incluye),
`TextRun::font_family`, `Element::on_link`. El markdown inline del componente
text ahora delega en el parser inline compartido del componente markdown.

## Animaciones vinculadas

- Rol `enter` → clip `markdown/enter/document_reveal`.
- Rol `hover` → clip `markdown/feedback/hover_lift`.

Son datos del manifiesto: cambiarlos recarga en caliente con la ventana
abierta. Catálogo completo en [Catálogo de animaciones](../guides/animations-catalog.md).
