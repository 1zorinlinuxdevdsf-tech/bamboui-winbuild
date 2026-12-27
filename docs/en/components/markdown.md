---
title: "Markdown (markdown)"
group: components
order: 225
summary: "Obsidian-level markdown reading view: CommonMark + GFM parser with extensions (wikilinks, callouts, highlights, tags, math, frontmatter, footnotes), block renderer with selection, highlighted code, tables, outline with anchors, and incremental streaming."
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

> 🌐 [Leer en español](../../es/components/markdown.md)

# Markdown — `markdown`

A complete markdown document, with the theme's reading typography and real
text selection. The parser and renderer live in the component; the
core only provides primitives (`text` with runs, `div`, `grid`, scroll).

- Manifest: `components/markdown/data/component.json` (id `markdown`)
- Typed API: `include/bamboo/components/markdown/MarkdownApi.hpp`
- Model: `MarkdownDocument.hpp` · Props and events: `MarkdownTypes.hpp`
- Implementation: `components/markdown/{syntax,logic,ui,api}/`
- Live example: **Markdown**, **Markdown streaming**, and **Markdown
  outline** cards in `bamboo_text_example` (`examples/text/cards/markdown.cpp`)

## What it covers

| Block | Render |
| --- | --- |
| Paragraph and heading (1–6) | Text node with runs; headings carry anchor `key#slug` |
| Ordered, bulleted, and nested lists | Row with marker cell (chrome) + content column |
| Task list `- [ ]` / `- [x]` | Clickable checkbox; without a handler, state is stored in `Ui` |
| Quote | Side bar + content |
| Callout `> [!type]± Title` | Box tinted by type, icon, title, and folding |
| `<details><summary>` | Collapsible box with summary |
| Fenced and indented code | Box with header, language, **Copy**, horizontal scroll, and highlighting |
| GFM table | `grid` of equal columns, tinted header, and per-column alignment |
| Separator `---` | 1 px line |
| Math `$$…$$` | TeX converted to Unicode, centered |
| YAML frontmatter | Key/value properties box |
| Block HTML | Shown as muted monospace text (not executed) |
| Footnotes | Section at the end, numbered by reference order |
| Editing | Click a block → its raw source; each keystroke splices into the source; Esc returns to rich view |

| Inline | Render |
| --- | --- |
| `**strong**`, `*em*`, `***both***`, `~~strike~~` | Weight, italic, strikethrough |
| `==highlight==` | Marker background |
| `` `code` `` | Background + monospace family (`TextRun::font_family`) |
| `[text](href)`, autolinks, bare URLs, references | Link run with hit box and system opening |
| `[[note#section\|alias]]` | Wiki link (event `LinkKind::Wiki`) |
| `![[note]]` | Embed resolved by the host or link chip |
| `#tag` | Clickable chip (`LinkKind::Tag`) |
| `$tex$` | Unicode (`α²`, `ℝ`, `√x`, `a⁄b`) |
| `<kbd>`, `<sup>`, `<sub>`, `<mark>`, `<b>`, `<i>`, `<br>` | Equivalent style |
| `:rocket:` and ~90 shortcodes | Unicode emoji |
| `&copy;`, `&#65;` | Decoded entities |
| Hard and soft breaks | Real `\n` / space |

## The simplest

```cpp
#include <bamboo/components/markdown/MarkdownApi.hpp>

Element doc = markdown::view(ui, readme);
```

Parsing is cached by source and options (`parse_cached`), so calling it
on every build does not parse again if the text has not changed.

Through the registry, with the manifest props:

```cpp
Element doc = ui.components().create(
    "markdown", ui,
    Props{}.set("source", readme).set("scroll", true).set("key", "readme"));
```

## Manifest props

The registry form (`create("markdown", …)`) accepts these props, with the exact
defaults from `components/markdown/data/component.json`:

| Prop | Type | Default | Equivalent to |
| --- | --- | --- | --- |
| `source` | string | `""` | `ViewProps::source` |
| `key` | string | `"md"` | State, anchor, and scroll namespace |
| `selectable` | boolean | `true` | Text selection |
| `streaming` | boolean | `false` | Repair marks + streaming |
| `streaming_caret` | string | `"block"` | Indicator: `block`, `none`, or `svg` |
| `streaming_svg` | string | `""` | Custom SVG when `streaming_caret` is `svg` |
| `streaming_svg_width` | number | `0` | SVG width (0 = automatic) |
| `streaming_svg_height` | number | `0` | SVG height (0 = automatic) |
| `streaming_color` | string | `""` | Indicator tint (empty = `theme.primary`) |
| `scroll` | boolean | `false` | Own viewport |
| `copy_button` | boolean | `true` | Copy button |
| `line_numbers` | boolean | `false` | Code gutter |
| `highlight` | boolean | `true` | Built-in highlighting |
| `show_properties` | boolean | `true` | Frontmatter box |
| `footnotes_section` | boolean | `true` | Footnotes section |
| `callout_icons` | boolean | `true` | Leading icon on callouts (custom/hidden via typed API) |
| `code_max_height` | number | `0` | Max height with scroll |
| `gfm` | boolean | `true` | Tables, tasks, strike, autolinks, footnotes |
| `obsidian` | boolean | `true` | Wikilinks, embeds, callouts, `==mark==`, tags, comments |
| `math` | boolean | `true` | `$…$` and `$$…$$` |
| `frontmatter` | boolean | `true` | Leading YAML |
| `emoji` | boolean | `true` | `:shortcode:` |
| `html` | boolean | `true` | Known inline tags and `<details>` |
| `size` | number | `0` | `typography.size` (0 = theme) |
| `line_height` | number | `1.6` | `typography.line_height` |
| `max_width` | number | `0` | `typography.max_width` |
| `virtualize` | boolean | `false` | Mount only the visible window |
| `virtual_width` | number | `0` | Viewport width |
| `virtual_height` | number | `0` | Viewport height |
| `virtual_overscan` | number | `400` | Mounted margin |

`editing` and `on_edit` are not in the manifest: they are part of the typed API
because they need C++ callbacks.

## Typed API: `ViewProps`

```cpp
markdown::ViewProps p;
p.source = note;                 // o p.document = markdown::parse_cached(note)
p.key = "readme";                // namespace de estado, anclas y scroll
p.options.gfm = true;            // tablas, tareas, strike, autolinks, footnotes
p.options.obsidian = true;       // [[wiki]], ![[embed]], callouts, ==mark==, #tags, %%comentarios%%
p.options.math = true;           // $inline$ y $$bloque$$
p.options.frontmatter = true;    // --- YAML --- al principio
p.options.emoji = true;          // :shortcode:
p.options.html = true;           // <kbd>, <sup>, <sub>, <details>; el resto se muestra crudo

p.typography.size = 15.0f;       // 0 = theme.font_size
p.typography.line_height = 1.6f;
p.typography.block_gap = 0.0f;   // 0 = 0.85 × size
p.typography.heading_weight = FontWeight::SemiBold;
p.typography.max_width = 720.0f; // medida de lectura; 0 = todo el ancho
p.typography.code_family = "monospace";

p.selectable = true;             // selección entre bloques (el chrome queda fuera)
p.streaming = false;             // repara marcas abiertas y habilita el indicador
p.streaming_caret = markdown::StreamingCaretMode::Block; // Block | None | Svg
p.streaming_svg = "<svg ...>";   // indicador custom cuando streaming_caret = Svg
p.streaming_svg_width = 18.0f;   // 0 = automático (1.2 × size)
p.streaming_svg_height = 18.0f;  // 0 = automático (1.2 × size)
p.streaming_color = colors::transparent; // transparente = theme.primary
p.scroll = false;                // envuelve el documento en su propio viewport
p.copy_button = true;            // botón Copy en los bloques de código
p.line_numbers = false;
p.highlight = true;
p.show_properties = true;
p.footnotes_section = true;
p.callout_icons = true;          // false = hide every callout icon
p.resolve_callout_icon = [](std::string_view type) -> std::string {
    // Replaces the built-in table: raw "<svg ...>" (tinted), a glyph, or "" to hide.
    return type == "note" ? std::string() : std::string();
};
p.virtualize = false;             // solo monta los bloques del viewport
p.virtual_width = 720.0f;         // tamaño del viewport, para la ventana
p.virtual_height = 600.0f;
p.virtual_overscan = 400.0f;      // px montados arriba y abajo

p.editing = false;               // clic en un bloque para editar su fuente
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text);   // el host manda
};
p.code_max_height = 0.0f;        // > 0: scroll vertical dentro del bloque
p.embed_depth = 3;               // ![[nota]] anidados antes de caer al chip

Element doc = markdown::view(ui, p);
```

### Typography and colors

`Typography` is optional per field: a `0` size or a transparent color resolves
from the current theme, so `ViewProps{}` already looks like the rest of the app.

| Field | Default | Use |
| --- | --- | --- |
| `size` | `0` (theme) | Body |
| `line_height` | `1.6` | Body line spacing |
| `block_gap` | `0` (0.85 × size) | Block spacing |
| `heading_scale` | `{2.0, 1.55, 1.3, 1.12, 1.0, 0.92}` | h1…h6 size |
| `heading_weight` | `SemiBold` | Heading weight |
| `font_family` | empty (theme) | Body family |
| `code_family` | `"monospace"` | Code family |
| `code_scale` | `0.9` | Code size relative to body |
| `max_width` | `0` | Centered max width |
| `text`, `muted`, `heading`, `link`, `border`, `code_bg`, `mark_bg`, `tag_bg`, `quote_bar` | transparent | Theme tokens |
| `syntax` | transparent | Per-token code colors (see below) |

### Code colors

The default palette already distinguishes light and dark themes. To change only
some tokens:

```cpp
p.typography.syntax.keyword = rgb(0xFF7AB6);
p.typography.syntax.string = rgb(0x9ECE6A);
p.typography.syntax.comment = with_alpha(t.fg_muted, 0.8f);
```

Fields: `keyword`, `type`, `function`, `string`, `number`, `comment`,
`constant`, `op`, `punctuation`, `property`, `tag`, `attribute`,
`inserted`, `deleted`, and `heading`. A transparent color keeps the palette's
value.

## Block editing

The source remains the truth. With `editing = true` and an `on_edit`, every
top-level block can be opened to edit its raw markdown:

```cpp
std::string source = note;                  // tu buffer, con la vida que quieras

markdown::ViewProps p;
p.source = source;
p.editing = true;
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text);   // rangos en bytes del fuente
    save(source);
};
p.key = "note";
Element doc = markdown::view(ui, p);
```

- **Click** on a paragraph, heading, list, quote, callout, table, or fence opens that
  block with its original text, in a box with focus and the caret at the end.
- **Every keystroke** calls `on_edit(begin, end, text)` with the exact range
  of the block in the current source and the complete new text. The host does the
  `replace`; the component keeps no pointers to your string.
- **Esc** closes editing and returns to the rich view (the node's `on_escape`
  handler, already integrated with the core).
- The edited block is shown as source (marks included); the rest of the
  document re-renders live on every change, including new marks
  (`**` → bold on leaving).
- Nested blocks are not edited separately: the top-level block is the
  unit, so ranges are exact and there is no ambiguity with list or quote
  marks.
- Without `on_edit`, `editing` does nothing. It is safe to leave it on in a
  read-only view.
- Editing is not meant to be combined with a pre-parsed `document`:
  pass `source` and let the host update it.

It is **block editing**: the block's source is visible while you edit it.
Obsidian-style conceal (hiding `**` outside the caret within a single editable
node) needs editable runs in the core and remains phase 4
of the plan.

## Per-part style: `Parts`

Each hook receives that part's `Element` **after** the default style,
so it can change anything (background, border, radius, typography…).

```cpp
p.parts.document = [](Element& e) { e.p(24.0f); };
p.parts.paragraph = [](Element& e) { e.letter_spacing(0.1f); };
p.parts.heading[0] = [](Element& e) { e.text_color(rgb(0x9B87F5)); };
p.parts.callout = [](Element& e) { e.rounded(14.0f); };
p.parts.callout_type["warning"] = [](Element& e) { e.border(2.0f, rgb(0xE0A400)); };
p.parts.callout_head = [](Element& e) { e.pb(4.0f); };
p.parts.callout_icon = [](Element& e) { e.opacity(0.9f); };
p.parts.callout_title = [](Element& e) { e.letter_spacing(0.2f); };
p.parts.code_block = [](Element& e) { e.bg(rgba(0x111111, 220)); };
p.parts.code_header = [](Element& e) { e.bg(colors::transparent); };
p.parts.table = [](Element& e) { e.border(1.0f, rgb(0x2A2A2A)); };
p.parts.table_header_cell = [](Element& e) { e.bg(rgba(0xFFFFFF, 10)); };
p.parts.list_marker = [](Element& e) { e.w(24.0f); };
p.parts.rule = [](Element& e) { e.bg(rgb(0x333333)); };
p.parts.image = [](Element& e) { e.rounded(16.0f); };
p.parts.properties = [](Element& e) { e.bg(rgba(0xFFFFFF, 6)); };
p.parts.footnotes = [](Element& e) { e.pt(24.0f); };
```

Available parts: `document`, `paragraph`, `heading[6]`, `quote`,
`callout`, `callout_type[<type>]`, `callout_head`, `callout_icon`,
`callout_title`, `code_block`, `code_header`, `math_block`,
`list`, `list_item`, `list_marker`, `table`, `table_header_cell`,
`table_cell`, `rule`, `image`, `properties`, `footnotes`.

## Events

### Links — `on_link`

Receives **all** clicks on link runs and returns `true` if handled:

```cpp
p.on_link = [&](const markdown::LinkEvent& link) {
    switch (link.kind) {
        case markdown::LinkKind::External: open_url(link.href); return true;
        case markdown::LinkKind::Wiki:     open_note(link.target); return true;
        case markdown::LinkKind::Tag:      search_tag(link.target); return true;
        default:                           return false; // anclas y footnotes
    }
};
```

| `LinkKind` | `href` | `target` / `fragment` |
| --- | --- | --- |
| `External` | URL as-is | `target` = URL |
| `Anchor` | `#slug` | `target` = `slug` |
| `Wiki` | `note#section` | `target` = `note`, `fragment` = `section` |
| `Footnote` | label | `target` = label |
| `Tag` | `tag` | `target` = `tag` |

Without a handler (or returning `false`):

- **anchors** call `Ui::scroll_into_view(key + "#" + slug)`;
- **footnotes** scroll to `key + "#fn-" + label`;
- **wiki** and **tag** are consumed without opening anything;
- **external** fall back to the system opener (`platform::open_url`).

### Tasks — `on_task_toggle`

```cpp
p.on_task_toggle = [&](const markdown::TaskEvent& task) {
    markdown::toggle_task(source, task.offset, task.checked); // fuente propia
    save(source);
};
```

`task.offset` is the exact byte of the bracketed character in the original
source, ready for `toggle_task`. Without a handler, the view stores state in
`Ui` (useful for read-only documents).

## Content resolution

```cpp
p.base_path = "assets";                       // imágenes relativas
p.resolve_image = [&](std::string_view src) { return vault_path(src); };
p.resolve_embed = [&](std::string_view note) -> std::optional<std::string> {
    return read_note(note);                   // ![[note]]
};
p.render_code["mermaid"] = [](Ui& ui, const markdown::CodeBlockInfo& c) {
    return mermaid_view(ui, c.code);           // fence propio
};
p.highlighter = [&](std::string_view lang, std::string_view code) {
    return my_tree_sitter_tokens(lang, code);  // reemplaza el resaltador
};
```

- `resolve_image` wins over `base_path`. `http(s)` and `data:` URLs are not
  downloaded: a box with the alt text is drawn.
- `resolve_embed` returns the note's markdown, which is rendered inside a box
  with its name. If it returns `nullopt`, if there is no resolver, or if
  `embed_depth` is exceeded, the chip `▣ nota` is shown. An embed that occupies its
  own paragraph is embedded; one in the middle of a sentence becomes a chip.
- `render_code` is queried by fence language before the highlighter.
- `highlighter` receives byte offsets and `TokenKind`; useful for LSP or
  tree-sitter.

## Parser without UI

```cpp
markdown::Document d = markdown::parse(source);

d.headings();          // [{level, text, id, range}] en orden
d.plain_text();        // texto plano, sin marcas ni chrome
d.properties;          // frontmatter: vector<pair<key, value>>
d.footnotes;           // [{label, number, blocks}]
d.references;          // definiciones [label]: href "title"

markdown::walk(d, [](const markdown::Block& b, int depth) { /* … */ });
```

Utilities:

| Function | What it does |
| --- | --- |
| `parse_cached(source, options)` | `shared_ptr<const Document>` with a 48-entry LRU; used by `view()` |
| `parse_inline(text, options)` | Inline phase only (one paragraph) |
| `slug(text)` | GitHub-style anchor (`"Hello, World!"` → `hello-world`) |
| `plain_text(inlines)` | Plain text of an inline tree |
| `toggle_task(source, offset, checked)` | Toggles `[ ]` ↔ `[x]` in the source |
| `tex_to_unicode(tex)` | Unicode approximation of TeX |
| `highlight(lang, code)` | Built-in highlighter tokens |
| `repair_stream(source)` | Closes open marks at the end |
| `outline(ui, doc, key, max_level)` | Clickable index that scrolls to headings |

### Model

`Block` carries `kind`, `range` (byte offsets in the source), `level`, `inlines`,
`children`, `text`, `info`, `id`, plus per-type fields: `ordered/start/tight/
marker/task/task_offset` (lists), `fold` (callouts and details), `aligns/rows`
(tables). `Inline` carries `kind`, `text`, `href`, `title`, `children`, and `range`.

`BlockKind`: `Paragraph`, `Heading`, `ThematicBreak`, `CodeBlock`, `MathBlock`,
`Quote`, `Callout`, `List`, `ListItem`, `Table`, `Html`, `Details`,
`Frontmatter`, `FootnoteDef`.

`InlineKind`: `Text`, `Strong`, `Emphasis`, `Strikethrough`, `Highlight`,
`Code`, `Link`, `Image`, `WikiLink`, `Embed`, `Math`, `Tag`, `FootnoteRef`,
`Kbd`, `Html`, `SoftBreak`, `LineBreak`, `Superscript`, `Subscript`.

## Streaming

Two levels:

```cpp
// 1 · La vista repara las marcas abiertas y dibuja el caret en el último bloque.
p.streaming = true;

// 1b · El caret es un overlay absoluto (no altera el wrap, alto ni selección).
//      Se puede deshabilitar o reemplazar por un SVG custom.
p.streaming_caret = markdown::StreamingCaretMode::None;          // sin indicador
// o:
p.streaming_caret = markdown::StreamingCaretMode::Svg;
p.streaming_svg = "<svg xmlns=\"...\" viewBox=\"0 0 24 24\">...</svg>";
p.streaming_svg_width = 18.0f;
p.streaming_svg_height = 18.0f;
p.streaming_color = colors::transparent; // usa theme.primary si está transparente

// 2 · El documento incremental: solo reparsea el último bloque.
markdown::Stream stream;
stream.append("La respuesta **llega");
stream.append(" por partes**.");
auto doc = stream.document();
p.document = doc;                 // sin copiar el documento
```

`Stream` stores the source, marks closed blocks, and reparses only the
tail. If footnotes or link definitions appear (which cross blocks),
it reparses everything to avoid breaking references. `repair_stream` closes
`**`, `*`, `` ` ``, `~~`, `==`, `$`, and incomplete `](…`, and drops a
marker that was just opened without content.

## How it is rendered

- **Text**: one `Text` node per paragraph with `TextRun`s. Selection uses
  plain-text offsets, so runs must add up exactly to that text
  (guaranteed by `collect_runs`). Chrome (bullets, numbers, checkboxes,
  icons) is `text_selectable(false)` and `disable_cursor(Cursor::IBeam)`.
- **Code**: header with language and Copy, monospace body with tokens,
  optional gutters, and horizontal scroll (`TextWrap::NoWrap`).
- **Tables**: `grid` with `fr(1)` columns; each cell is a div with border and
  padding; `Align::Right/Center` is applied to the text node.
- **Images**: intrinsic size read from the file header
  (PNG/JPEG/GIF/WebP/BMP, cached by path), `aspect_ratio`, and `Contain`.
- **Anchors**: each heading carries `Element::key(key + "#" + id)`;
  `Ui::scroll_into_view` looks it up and moves the ancestor viewport.

## Performance

| Piece | Cost |
| --- | --- |
| `view()` with the same source | Hash + cache lookup; no parse |
| New source | Full parse (linear) + inline per block |
| `Stream::append` | Tail reparse (last block) |
| Per-frame build | One node per block and run; virtualization bounds it |
| Virtualized, after measuring | Only window blocks + two spacers |

### Long documents

```cpp
p.scroll = true;
p.virtualize = true;
p.virtual_width = 720.0f;    // ancho real del viewport
p.virtual_height = 600.0f;   // alto real del viewport
```

How it works:

1. **First frame**: all blocks are built. The host already measured them during
   layout, so a 0 s timer walks the frame and stores the exact height of each
   block (key `key#block:N`) in a cache.
2. **Following frames**: offsets are computed from those heights, only the
   window `[scroll - overscan, scroll + height + overscan]` is mounted, and the
   rest is filled with two spacers of exact height. The scrollbar and total height
   match the complete document.
3. **When scrolling**, the viewport is marked `virtualized` and the core requests a
   rebuild when the target moves away from the mounted window; the component
   remounts around the new offset.
4. **Invalidation**: the cache is discarded if the source, text size,
   family, or `virtual_width` changes. Measurement runs again.

Requirements and limits:

- Needs `scroll = true`, `source` (not a pre-parsed `document`), and
  editing off. In those cases it falls back to full rendering.
- Anchor links within the document keep working: if the heading
  is not mounted, the offset comes from the cache and the viewport moves. An
  external `outline()` using `scroll_into_view` directly needs the
  heading to be mounted, so in virtualized documents it is better to navigate
  with internal links or mount the outline in the same window.
- The first build pays for full measurement; from then on per-frame cost
  is the window's.

Remaining limits:

- **Block editing, not conceal**: while editing you see the block's
  source. Hiding marks inside the editable node is phase 4 of the plan.
- **Uniform line-height code** (there are no variable-height lines).
- **HTML is not executed**: it is shown raw and muted. It is a security
  decision, not a parser shortcoming.
- **Math is not a TeX engine**: `tex_to_unicode` covers common usage; matrices and
  large layouts are read in linear form.

## Tests

```bash
cmake --build build --target bamboo_markdown_tests
./build/bamboo_markdown_tests
ctest --test-dir build -R markdown
```

`tests/markdown_test.cpp` covers blocks, inline, CommonMark-style emphasis,
entities, emoji, math, slugs, tasks, `repair_stream`, `Stream`, highlighting,
the headless renderer (text, node count, link regions after layout),
`outline`, and registry installation.

## Example

`examples/text/cards/markdown.cpp` has three cards in `bamboo_text_example`
(search for **markdown**):

1. **Markdown**: the rich document with frontmatter, lists, callout, table,
   code, details, and footnote, inside its own viewport.
2. **Markdown streaming**: `markdown::Stream` fed in chunks, with caret
   and a **Replay** button.
3. **Markdown outline**: index + document that scrolls to each heading.
4. **Markdown editor**: click a block to edit its source; Esc returns to
   the rich view. The source lives in `Ui::state()` and `on_edit` updates it.
5. **Markdown long document**: **Load document** button with 2000 virtualized
   blocks; after the first measurement only the visible window is mounted.

## Architecture

```
components/markdown/
  syntax/inline.cpp     delimitadores, corchetes, GFM/Obsidian, math, emoji
  syntax/block.cpp      contenedores, listas, tablas, fences, frontmatter
  syntax/math.cpp       TeX -> Unicode
  syntax/highlight.cpp  resaltador incorporado (~20 lenguajes)
  logic/document.cpp    Document, cache, slug, tareas, Stream, outline helpers
  logic/image_size.cpp  cabeceras de imagen + shift de rangos
  ui/build.cpp          builders por bloque, documento, outline, enlaces
  ui/code.cpp           bloque de código, Copy, gutters
  ui/table.cpp          tablas
  ui/parts.cpp          callouts e imágenes de bloque
  api/api.cpp           view/outline/parse + entrada del registro
```

The component adds nothing to the core except two generic improvements that benefit
any rich text: `TextRun::font_family` (monospace code and math)
and `Element::on_link` (intercept links by subtree, with `LinkRegion::node`).

## Bound animations

- Role `enter` → clip `markdown/enter/document_reveal` (automatic wiring by the registry).
- Role `hover` → clip `markdown/feedback/hover_lift` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).
