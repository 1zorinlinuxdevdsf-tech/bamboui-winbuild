---
title: "Markdown (markdown)"
group: components
order: 225
summary: "Production markdown reading view: CommonMark/GFM parser with Obsidian/P2 extensions, stable source offsets, tables with horizontal scroll, code with provider/cache/wrap, callouts, math callbacks/native fallback, images with async policy, frontmatter properties, extensions registry, labels/i18n, streaming, editing/live preview, export/search/security and virtualization."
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

A complete markdown document with the theme's reading typography, real text
selection, exact source offsets and hooks for every extension point. The core
only provides primitives (text with runs/backgrounds, div, flex, grid, scroll).

- Manifest: `components/markdown/data/component.json` (id `markdown`)
- Typed API: `include/bamboo/components/markdown/MarkdownApi.hpp`
- Model: `MarkdownDocument.hpp` · Props/events/extensions/labels: `MarkdownTypes.hpp`
- Implementation: `components/markdown/{syntax,logic,ui,api}/`
- Examples: **Markdown** cards in `examples/text/cards/markdown.cpp`; reading
  and editing demo in `examples/demostration/marginalia`; notes in mesa,
  safelight, relay and `examples/effects_lab`.

## What it covers

| Block | Render |
| --- | --- |
| Paragraph and heading (1–6) | One text node with runs; heading anchors `key#slug`; optional `heading_permalinks` and `{#id .class}` attributes |
| Ordered, bulleted and nested lists | Marker cell (chrome) + content column; ordered `start` (including 0) and large markers; bullet glyph cycles by nesting level; task checkboxes |
| GFM table | Content-aware column widths, horizontal scroll, caption (Pandoc `Table:` line), copy button, alignment, cells support code spans with pipes/escapes and missing/extra cells |
| Quote | Side bar + content |
| Callout `> [!type]± Title` | Data-driven type table (colors/titles/icons), fold, optional icons; GitHub alerts when `obsidian=false` and `gfm=true` |
| `:::` container | Styled container with parsed title and nested blocks |
| Definition list `Term\n: Def` | Bold term + indented definitions |
| `<details><summary>` | Case-insensitive tags, real `open` attribute, same-line body, nested details, `max_depth` guard, safe HTML fallback when malformed; `Parts::details` |
| Fenced and indented code | Framed box, language header, Copy, Wrap toggle, line numbers, visible horizontal/vertical scrollbars, cached tokens (SyntaxProvider/tree-sitter → extension highlighter → `ViewProps::highlighter` → built-in), host `render_code`/extension fence renderers |
| Separator `---` | 1 px line |
| Math `$$…$$` / `\[…\]` | `ViewProps::render_math` callback; simple expressions use `tex_to_unicode`; structured block formulas (`\frac`, `\sqrt`, matrices) get a native stacked flex fallback |
| YAML/TOML frontmatter | Typed properties (string, number, bool, date, list, object, null), tags, optional editable values, BOM support |
| Block HTML | Shown as muted, selectable-aware monospace text (never executed) |
| Footnotes | Referenced order, inline footnotes `^[text]`, deduped definitions, section with clickable backrefs |
| `[TOC]` / `[[toc]]` | `BlockKind::Toc` rendered as an outline when `Options::toc` is enabled |
| Editing / Live Preview | Click a top-level block → raw source; every keystroke splices into the host buffer; Esc returns. `live_preview` enables the same source-first block-level conceal mode |

| Inline | Render |
| --- | --- |
| `**strong**`, `*em*`, `***both***`, `~~strike~~` | Weight, italic, strikethrough |
| `==highlight==` / `<mark>` | Themed background applied recursively to nested runs (bold/link/code/images preserved) |
| ``code`` | Monospace run with themed `Typography::code_bg` background through `TextRun::background` |
| `[text](href "title")`, autolinks, bare URLs/emails, references | Link run with hit box and optional tooltip; `LinkEvent` carries `href/title/safe` |
| `[[note#section\|alias]]` | Wiki link (`LinkKind::Wiki`) |
| `![[note]]` / `![[image.png]]` | Embed resolved by host, or image pipeline for image extensions; full ViewProps propagation and RAII depth guard |
| `#tag` | Clickable chip (`LinkKind::Tag`); `Document::tags()/tag_counts()` |
| `$tex$` / `\(tex\)` / `\[tex\]` | Unicode or `render_math` inline callback |
| `<kbd>`, `<sup>`, `<sub>`, `<mark>`, `<b>`, `<i>`, `<br>`, `^sup^`, `~sub~` | Equivalent style / Obsidian scripts |
| `:rocket:` and the full GitHub shortcode table (1837 names) | Emoji; extensions can add/override names |
| `&copy;`, `&NotEqualTilde;`, `&#65;` | Full HTML5 named + numeric entity data table; invalid/surrogate numeric refs → U+FFFD |
| Hard and soft breaks | Real `\n` / space |
| Optional smart punctuation / email autolinks | `Options::smart_punctuation`, `Options::email_autolinks` |

## The simplest

```cpp
#include <bamboo/components/markdown/MarkdownApi.hpp>

Element doc = markdown::view(ui, readme);
```

Parsing is cached by source, options and limits (`parse_cached`), so calling it
on every build costs a hash when nothing changed.

Through the registry, with the manifest scalar props:

```cpp
Element doc = ui.components().create(
    "markdown", ui,
    Props{}.set("source", readme).set("scroll", true).set("key", "readme"));
```

## Manifest props

Exact defaults from `components/markdown/data/component.json`:

| Prop | Type | Default | Equivalent to |
| --- | --- | --- | --- |
| `source` | string | `""` | `ViewProps::source` |
| `key` | string | `"md"` | State, anchor, scroll namespace |
| `selectable` | boolean | `true` | Text selection everywhere (chrome opted out) |
| `streaming` | boolean | `false` | Repair open marks + streaming overlay |
| `streaming_caret` | string | `"block"` | `block`, `none`, or `svg` |
| `streaming_svg` / `_width` / `_height` | string / number | `""` / `0` / `0` | Custom caret SVG and size |
| `streaming_color` | string | `""` | Caret tint (empty = `theme.primary`) |
| `scroll` | boolean | `false` | Own vertical viewport |
| `copy_button` | boolean | `true` | Copy button on code/table/math |
| `line_numbers` | boolean | `false` | Code gutter |
| `highlight` | boolean | `true` | Code highlighting |
| `show_properties` | boolean | `true` | Frontmatter box |
| `footnotes_section` / `show_footnote_backrefs` | boolean | `true` | Footnotes section and ↩ backrefs |
| `show_outline_active` | boolean | `true` | Highlight active outline entry |
| `callout_icons` | boolean | `true` | Callout leading icon |
| `code_max_height` | number | `0` | Cap code height with both-axis scrolling |
| `code_wrap` | boolean | `false` | Default wrap state for code |
| `math_typeset` | boolean | `true` | Native fallback for structured block math |
| `heading_permalinks` | boolean | `false` | Append clickable `#` copying `#slug` |
| `properties_editable` | boolean | `false` | Render property values as editable fields (needs `on_property_change` in typed API) |
| `style_version` | number | `0` | Explicit virtualization cache invalidation token |
| `search_query` / `search_case_sensitive` / `search_highlight` | string / bool | `"" / false / true` | Inline search highlighting |
| `editing` / `live_preview` | boolean | `false` | Block editing / block-level Live Preview (need `on_edit` in typed API) |
| `edit_hint` / `edit_hint_active` | string | defaults | Hints while editing |
| `gfm` / `obsidian` | boolean | `true` | Base dialect switches |
| `math` / `frontmatter` / `emoji` / `html` | boolean | `true` | Syntax switches |
| `containers` / `definitions` / `block_ids` / `heading_attributes` | boolean | `true` | P2 block syntax switches |
| `inline_footnotes` / `super_script` / `email_autolinks` | boolean | `true` | Inline extensions |
| `smart_punctuation` | boolean | `false` | `--`/`---`/`...`/curly quotes |
| `toc` | boolean | `false` | `[TOC]` / `[[toc]]` → `Toc` block |
| `max_depth` / `max_columns` | number | `32` / `64` | Parser recursion/table column limits |
| `size` / `line_height` / `max_width` | number | `0` / `1.6` / `0` | Typography scalars |
| `code_scale` / `code_family` | number / string | `0.9` / `"monospace"` | Code typography |
| `image_allow_remote` / `image_allow_data` / `image_allow_svg` | boolean | `false` / `true` / `true` | Image policy switches |
| `virtualize` / `virtual_width` / `virtual_height` / `virtual_overscan` | bool/number | `false` / `0` / `0` / `400` | Virtual window |

Callbacks and non-scalar features (links, tasks, embeds, code/image/math
renderers, extensions, labels, security, custom images) are typed-API only.

## Typed API: `ViewProps`

```cpp
markdown::ViewProps p;
p.source = note;                 // or p.document = markdown::parse_cached(note)
p.key = "readme";                // state/anchors/scroll namespace
p.options.gfm = true;            // tables, tasks, strike, autolinks, footnotes
p.options.obsidian = true;       // [[wiki]], ![[embed]], callouts, ==mark==, #tags
p.options.math = true;           // $inline$, $$block$$, \(…\), \[…\]
p.options.frontmatter = true;    // leading YAML --- or TOML +++
p.options.emoji = true;
p.options.html = true;
p.options.containers = true;     // ::: containers
p.options.definitions = true;    // definition lists
p.options.block_ids = true;      // trailing ^id
p.options.heading_attributes = true; // {#id .class}
p.options.inline_footnotes = true;
p.options.super_script = true;
p.options.smart_punctuation = false;
p.options.email_autolinks = true;
p.options.toc = false;
p.options.max_depth = 32;
p.options.max_input_bytes = 4u * 1024u * 1024u; // plus max_blocks/inlines/columns/table rows/footnotes/refs

p.typography.size = 15.0f;       // 0 = theme.font_size
p.typography.line_height = 1.6f;
p.typography.block_gap = 0.0f;   // 0 = 0.85 × size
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
    // raw "<svg …>" (tinted), a short glyph, or "" to hide the icon
    return type == "note" ? std::string() : std::string();
};
p.code_max_height = 0.0f;
p.code_wrap = false;
p.math_typeset = true;
p.heading_permalinks = false;
p.properties_editable = false;
p.on_property_change = [&](std::string_view key, std::string_view value) {
    // update your frontmatter source for `key`
};
p.style_version = 0;             // bump to manually invalidate virtualization

p.search_query = "";
p.search_case_sensitive = false;
p.search_highlight = true;

p.editing = false;
p.live_preview = false;
p.edit_hint = "Click a block to edit it";
p.edit_hint_active = "Editing source · Esc to return to the view";
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text); // host owns the buffer
};
p.code_max_height = 240.0f;
p.embed_depth = 3;

p.virtualize = false;
p.virtual_width = 720.0f;
p.virtual_height = 600.0f;
p.virtual_overscan = 400.0f;

Element doc = markdown::view(ui, p);
```

### Typography and colors

`Typography` is optional per field: a 0 size or transparent color resolves from
the current theme, so `ViewProps{}` already matches the app.

Fields: `size`, `line_height`, `block_gap`, `heading_scale[6]`,
`heading_weight`, `heading_weight_num`, `font_family`, `code_family`,
`code_scale`, `max_width`, colors `text, muted, heading, link, border, code_bg,
mark_bg, tag_bg, quote_bar, search_bg, table_header_bg`, and `syntax` token
overrides (`keyword, type, function, string, number, comment, constant, op,
punctuation, property, tag, attribute, inserted, deleted, heading`).

```cpp
p.typography.syntax.keyword = rgb(0xFF7AB6);
p.typography.syntax.string = rgb(0x9ECE6A);
p.typography.code_bg = with_alpha(t.fg_muted, 0.12f);
```

## Labels / i18n

Every UI string lives in `ViewProps::labels` (a `Labels` struct). A host can
either set fields or install `labels.translate(std::string_view key,
std::string_view fallback)` which wins over the fields. Built-in keys:

`copy`, `copied`, `copy_table`, `copy_math`, `copy_markdown`, `copy_html`,
`copy_plain`, `properties`, `footnotes`, `details`, `code`, `outline`, `toc`,
`image_unavailable`, `image_loading`, `image_blocked`, `footnote_back`,
`edit_block`, `task_checkbox`, `code_wrap`, and `callout.<type>` for default
callout titles.

```cpp
p.labels.translate = [](std::string_view key, std::string_view fallback) {
    if (key == "copy") return std::string("Copiar");
    if (key == "properties") return std::string("Propiedades");
    if (key == "callout.warning") return std::string("Aviso");
    return std::string(fallback);
};
```

## Per-part style: `Parts`

Each hook receives that part's `Element` after the default style, so it can
change anything (background, border, radius, typography…). Available parts:

`document`, `paragraph`, `heading[6]`, `heading_permalink`, `quote`, `callout`,
`callout_type[<type>]`, `callout_head`, `callout_icon`, `callout_title`,
`container`, `definition`, `details`, `code_block`, `code_header`,
`code_body`, `math_block`, `list`, `list_item`, `list_marker`, `table`,
`table_row`, `table_header`, `table_caption`, `table_header_cell`,
`table_cell`, `rule`, `image`, `image_caption`, `footnote_ref`,
`footnote_item`, `footnotes`, `properties`, `property_key`, `property_value`,
`toc`.

## Events

### Links — `on_link`

Receives every link click before built-in navigation and returns `true` when
handled. `LinkEvent` fields: `kind` (`External`, `Anchor`, `Wiki`,
`Footnote`, `Tag`), `href` (raw, as written), `target`, `fragment`, `title`
(markdown link title, when present), and `safe` (validated against
`p.security`; `false` for rejected schemes such as `javascript:`).

```cpp
p.on_link = [&](const markdown::LinkEvent& link) {
    switch (link.kind) {
        case markdown::LinkKind::External:
            if (link.safe) open_url(link.href);
            return true;
        case markdown::LinkKind::Wiki:     open_note(link.target, link.fragment); return true;
        case markdown::LinkKind::Tag:      search_tag(link.target); return true;
        default:                           return false; // anchors/footnotes fallback
    }
};
```

Built-in fallback (when no handler or it returns `false`): anchors and
footnotes call `markdown::scroll_to_anchor(ui, key, id, margin)` (mounted
node or virtual measured anchor map), wiki/tag are consumed, external URLs
open through the host only when `event.safe` is true; unsafe external links
are consumed instead of opened. Raw href is always delivered to your handler,
so validate before opening it.

Link and image titles also attach hover tooltips when the tooltip component
is available; images render titles as visible captions.

### Tasks — `on_task_toggle`

```cpp
p.on_task_toggle = [&](const markdown::TaskEvent& task) {
    markdown::toggle_task(source, task.offset, task.checked);
    save(source);
};
```

`task.offset` is the exact byte of the bracketed character in the source
(tabs included), `task.text` the item text and `task.block_id` the stable block
id. Without a handler, task overrides are stored in `Ui::state()` keyed by
stable block id.

## Content resolution

### Images, SVG, data URLs and async loader

Local relative paths are resolved against `base_path` and sandboxed (lexical
normalization rejects `..` escapes). `resolve_image` wins over `base_path`.
PNG/JPEG/GIF/WebP/BMP headers are read with a bounded thread-safe LRU; SVG
files/data URLs are parsed for width/height/viewBox and rendered inline. The
portrait formula caps height to 460 px and available width preserving aspect.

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
    // Return Pending while the async fetch decodes; call ui.request_repaint()
    // when ready. Ready can carry path, svg, or rgba pixels.
    result.status = markdown::ImageResult::Status::Pending;
    return result;
};
```

Remote URLs and non-SVG data payloads never block the UI thread: without a
loader (or with the policy switch off) a safe placeholder with the alt text
and a blocked/unavailable label is drawn. `resolve_embed` handles `![[note]]`;
`![[image.png]]` is routed to the image pipeline. Every `ViewProps` field
(including parts, labels, render_code, highlighter, code_max_height,
callout_icons, resolve_callout_icon, security, image policy/loader and
extensions) is propagated through `ui::inherit_view_props()`, with an RAII
depth guard bounded by `embed_depth`.

### Code and math hooks

```cpp
p.render_code["mermaid"] = [](Ui& ui, const markdown::CodeBlockInfo& c) {
    return mermaid_view(ui, c.code);
};
p.highlighter = [&](std::string_view lang, std::string_view code) {
    return my_tokens(lang, code); // same TokenKind/byte offset contract
};
p.syntax_provider = &my_syntax_provider; // optional code_editor::SyntaxProvider
p.render_math = [](Ui& ui, const markdown::MathInfo& math) {
    return my_math_view(ui, math.tex, math.block);
};
```

- `render_code` (props) is checked before extension fence renderers; both run
  before the built-in code block.
- Highlighting order: `highlighter` → `syntax_provider` (tree-sitter
  `highlights` query) → extension highlighter → built-in lexer. Tokens are
  cached in a bounded thread-safe LRU keyed by language, code hash and
  provider; palette colors are applied per frame from theme/`SyntaxColors`.
- `render_math` receives inline and block formulas; when absent,
  `tex_to_unicode` covers simple math and structured blocks use the native
  stacked fallback when `math_typeset` is true. `tex_has_structure()` tells
  whether a formula has `\frac`/`\sqrt`/matrix/sum-like structure.

## Extensions — `MarkdownExtension` and `ExtensionRegistry`

Extensions are data callbacks; no language or tool name is hardcoded in the
component.

```cpp
markdown::MarkdownExtension ext;
ext.name = "my-syntax";
ext.inline_rules.push_back({"at", [](std::string_view src, size_t pos,
                                    const markdown::InlineRuleContext&,
                                    markdown::Inline& out, size_t& consumed) {
    if (src.substr(pos, 2) != "@@") return false;
    out.kind = markdown::InlineKind::Text;
    out.text = "hi";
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
    b.text = "custom block";
    out.push_back(b);
    consumed = 1;
    return true;
}});
ext.fence_renderers["my-lang"] = [](Ui& ui, const markdown::CodeBlockInfo& info) {
    return my_fence(ui, info.code);
};
ext.highlighter = [](std::string_view, std::string_view code) {
    return std::vector<markdown::Token>{};
};
ext.emoji["mytag"] = "★";
ext.postprocessors.push_back([](markdown::Document& doc) { /* transform */ });

markdown::register_extension(ext);       // global registry (process-wide)
// or per-view:
p.extensions.push_back(ext);             // merged after the global registry

// Local registry form:
markdown::ExtensionRegistry registry;
registry.add(ext);
p.extensions = registry.snapshot();
markdown::clear_extensions();
```

`BlockRuleContext` carries the full source, depth and max_depth;
`InlineRuleContext` carries options, references, base offset and depth.
Rules are tried in reverse registration order so the newest/local extension
wins. Postprocessors run after parsing and before stable IDs are assigned.

## Parser without UI

```cpp
markdown::Document d = markdown::parse(source);          // or parse(source, opts, exts)
d.headings();        // [{level, text, id, range}]
d.plain_text();      // includes footnotes and visible HTML text
d.properties;        // vector<pair<key, value>> display values
d.property_info;     // typed Property list (String/Number/Boolean/Date/List/Object/Null)
d.tags();            // unique tags (inline + frontmatter), tag_counts()
d.footnotes;         // [{label, number, blocks, range}]
d.references;        // [label]: href "title"
d.options;           // options used to parse (used by reparse)

markdown::walk(d, [](const markdown::Block& b, int depth) { /* … */ });
```

Utilities:

| Function / type | What it does |
| --- | --- |
| `parse(source, options, extensions)` | Full parse with optional extension list |
| `parse_cached(source, options)` | `shared_ptr<const Document>` with a 48-entry LRU used by `view()` |
| `parse_inline(text, options)` | Inline phase only |
| `register_extension / clear_extensions / registered_extensions` | Global `ExtensionRegistry` helpers |
| `ExtensionRegistry` | `add`, `clear`, `snapshot`, `global()` |
| `slug(text)` | GitHub-style Unicode anchor (`"Café, World!" → "café-world"`) + dedup during parse |
| `plain_text(inlines)` | Plain text of an inline tree |
| `toggle_task(source, offset, checked)` | Toggles `[ ]` ↔ `[x]` in the source |
| `tex_to_unicode(tex)` / `tex_has_structure(tex)` | Unicode approximation; structural formula detection |
| `highlight(lang, code)` | Built-in highlighter tokens |
| `repair_stream(source)` | Closes open marks/fences/frontmatter/links at the end |
| `outline(ui, doc, key, max_level)` / `outline(ui, doc, OutlineProps)` | Clickable TOC with active state and virtual anchor jumps |
| `scroll_to_anchor(ui, key, id, margin)` | Scrolls mounted or virtualized heading anchors |
| `clear_virtual_cache()` | Clears bounded virtual height/anchor caches |
| `apply_edit(source, edit)` / `apply_transaction(source, tx)` | Byte edits / non-overlapping back-to-front transaction |
| `delete_block_edit(block)` / `split_block_edit(block, at, sep)` | Editing helpers for host keymaps |
| `reparse(previous, source, edit)` | Incremental top-level suffix reparse (full fallback for globals) |
| `to_markdown` / `to_html` / `export_document` | AST serializers; OutputFormat::{Markdown,Html,Plain} |
| `search(doc, query, SearchOptions)` | Unicode-aware matches with ranges, block index and context |
| `is_safe_url(href, SecurityOptions)` | Scheme policy validation for links |
| `resolve_sandbox_path(base, src, policy)` | Normalizes paths and rejects traversal |
| `parse_cached` / `view` / `outline` | Main UI entry points |

### Model

`Block` carries `kind`, `range` (exact byte offsets), `level`, `inlines`,
`children`, `text`, `info`, `id`, `block_id` (`^id`), `classes`, `stable_id`,
`content_offset`, plus `ordered/start/tight/marker/task/task_offset` (lists),
`fold` (callouts/details), `aligns/rows/caption` (tables). `Inline` carries
`kind`, `text`, `href`, `title`, `children` and `range`. `TableCell` carries
`content` and `range`. Ranges account for tabs via the line model and exact
column→byte mapping; inline maps keep table escapes and container prefixes
exact where byte-mappable.

`BlockKind`: `Paragraph`, `Heading`, `ThematicBreak`, `CodeBlock`,
`MathBlock`, `Quote`, `Callout`, `List`, `ListItem`, `Table`, `Html`,
`Details`, `FootnoteDef`, `Frontmatter`, `Container`, `Definition`, `Toc`.

`InlineKind`: `Text`, `Strong`, `Emphasis`, `Strikethrough`, `Highlight`,
`Code`, `Link`, `Image`, `WikiLink`, `Embed`, `Math`, `Tag`, `FootnoteRef`,
`Kbd`, `Html`, `SoftBreak`, `LineBreak`, `Superscript`, `Subscript`.

### Options and limits

`Options` switches (`gfm`, `obsidian`, `math`, `frontmatter`, `emoji`, `html`,
`containers`, `definitions`, `block_ids`, `heading_attributes`,
`inline_footnotes`, `super_script`, `smart_punctuation`, `email_autolinks`,
`toc`) and limits (`max_depth = 32`, `max_input_bytes = 4 MiB`,
`max_blocks = 100000`, `max_inlines = 200000`, `max_columns = 64`,
`max_table_rows = 50000`, `max_frontmatter_bytes = 1 MiB`,
`max_inline_depth = 32`, `max_math_depth = 64`, `max_footnotes = 4096`,
`max_references = 4096`). Limits are enforced across recursion (quotes,
lists, details, footnotes, inline HTML/math) and exercised by the fuzz
harness.

## Streaming

Two levels:

```cpp
// 1 · Streaming view: repairs open marks and overlays a caret.
p.streaming = true;
p.streaming_caret = markdown::StreamingCaretMode::None; // or Svg + streaming_svg
p.streaming_svg = "<svg xmlns=\"...\" viewBox=\"0 0 24 24\">...</svg>";

// 2 · Incremental document: stable blocks stay shared/immutable.
markdown::Stream stream;
stream.append("La respuesta **llega");
stream.append(" por partes**.");
auto doc = stream.document();    // shared_ptr<const Document>
p.document = doc;                // no copy
```

`Stream` reparses only the last top-level block while the document is
referenced uniquely (the stable prefix vector is reused without deep copies);
when an old snapshot is still held, a new immutable document is produced so
old frames never change. Footnotes/reference definitions and open frontmatter
from byte 0 force a full reparse; frontmatter arriving late is closed in
`repair_stream()` so properties appear as soon as the opening/content exists.
`repair_stream` understands fenced blocks by fence character and length,
closes backtick spans by run length, closes `**`/`*`/`__`/`_`/`~~`/`==`/`$`
groups, partial links `](…`, and open frontmatter. The streaming caret is an
absolute overlay over the last wrapped line of the final text block, and over
the final non-text block (code/table/math/image/HTML/embed) when the document
ends with one.

## Block editing and Live Preview

```cpp
std::string source = note;
markdown::ViewProps p;
p.source = source;
p.editing = true;              // or p.live_preview = true (block-level conceal)
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text);
    save(source);
};
p.key = "note";
Element doc = markdown::view(ui, p);
```

- Click a top-level block (paragraph, heading, list, quote, callout, table,
  fence, HTML, details, container, definition) to edit its raw markdown.
- Every keystroke calls `on_edit(begin, end, text)` with the exact byte range
  in the current source and the complete new block text.
- Esc closes the editor and returns to the rich view.
- UI state (fold/copy/task keys) is keyed by `Block::stable_id` computed from
  content + occurrence, so edits to an earlier block do not reassign state for
  other blocks. The edit session uses a stable session key so focus/text
  buffer survive rebuilds while typing.
- Editing is disabled when `source` is empty (including pre-parsed documents
  with no source) or `on_edit` is absent.
- `markdown::apply_transaction`, `delete_block_edit` and `split_block_edit`
  provide host-side transactions for add/delete/split keymaps. Hosts can call
  `on_property_change` with `properties_editable` for frontmatter fields.
- **Live Preview** here is source-first block-level conceal: the active block
  reveals raw marks while all other blocks render rich. In-node conceal
  (hiding marks inside a single editable text node) and variable-height
  editor lines remain future work on `code_editor`; this component does not
  overclaim them.

## Security, copy-as and search

- `SecurityOptions` validates links (`is_safe_url`): javascript/vbscript are
  rejected by default, `data:` and `file:` and external links are individually
  configurable through `allowed_schemes` / boolean flags; image paths are
  sandboxed via `resolve_sandbox_path`. Raw href is always passed to `on_link`
  with `safe` computed; unsafe external links are never auto-opened.
- Code/table/math Copy buttons use the i18n labels and stable copied keys.
  `export_document(doc, OutputFormat::Markdown|Html|Plain)` provides copy-as
  formats. `to_html` escapes text, raw HTML blocks and unsafe hrefs.
- `ViewProps::search_query` highlights matches in text runs with
  `Typography::search_bg`; `search(doc, query, options)` returns
  `SearchMatch` entries (`range`, `text`, `block_index`, `context`), including
  footnotes and Unicode case folding.

## Virtualization

```cpp
p.scroll = true;
p.virtualize = true;
p.virtual_width = 720.0f;
p.virtual_height = 600.0f;
p.virtual_overscan = 400.0f;
```

1. First frame builds all blocks; a post-layout timer measures exact heights
   (wrapper keys `key#block:N`) and stores them in a bounded, thread-safe LRU
   keyed by the `Ui` instance, view key, complete style hash and width.
2. Following frames mount only `[scroll - overscan, scroll + height + overscan]`
   with exact spacers above and below; mounted heights are remeasured
   incrementally.
3. The style hash covers typography scales/weights/families/colors, options,
   max_width, code settings, labels, search state, part/hook presence and
   target types; `ViewProps::style_version` is an explicit escape hatch for
   custom captured part data. Changing source/style/width invalidates the
   cache and remeasures.
4. `outline()` and internal links jump to unmounted headings through the
   bounded anchor registry (measured offsets), and the outline highlights the
   active heading from the scroll offset.
5. `clear_virtual_cache()` clears height and anchor caches.

Requires `scroll`, `source`, viewport size and editing off; otherwise falls
back to full rendering. 2000-block measurement is a benchmark smoke test in
`tests/markdown_ui_test.cpp` (first frame builds every block by design).

## Tests

```bash
cmake --build build --target bamboo_markdown_tests bamboo_markdown_extended_tests \
    bamboo_markdown_ui_tests bamboo_markdown_conformance_tests bamboo_markdown_fuzz_tests
ctest --test-dir build -R markdown --output-on-failure
```

Targets:

- `markdown` (`tests/markdown_test.cpp`): original parser/utilities/stream/UI smoke suite.
- `markdown_extended`: exact offsets/tabs, tables, details, entities/Unicode,
  frontmatter/TOML/BOM, extensions, stream differential at every byte boundary,
  editing transactions/reparse, callouts, containers/definitions/TOC/footnotes,
  export/search/security, smart punctuation/email/emoji.
- `markdown_ui`: nested highlight runs, inline code backgrounds,
  selectable=false everywhere, code/table scrollbars/parts/copy/i18n, math
  callback/native typeset, local/SVG/data/remote loader images, embed prop
  propagation, streaming caret on non-text blocks, virtualization
  invalidation/style hash/outline jump/2000-block benchmark, editing stable
  state/live preview/raw code, editable properties, search highlighting,
  permalinks, footnote backrefs and TOC.
- `markdown_conformance`: embedded self-contained CommonMark/GFM/Obsidian
  corpus (AST kinds, plain text, HTML, serializer invariants, ranges, option
  toggles, limits, shared text parser).
- `markdown_fuzz`: deterministic mutation/fuzz stress across parse, inline,
  repair, serializers, search, Stream chunks, limits/depth and TeX nesting
  (ASAN-friendly; run under ASAN in CI if desired).

## Honest limits

- **Block-level Live Preview, not in-node conceal**: active block shows raw
  source; hiding marks inside a single editable text node needs variable-height
  lines/widgets in `code_editor` and is not implemented here.
- **Math**: `tex_to_unicode` plus a native stacked fallback for
  fractions/sqrt/matrices; not a full TeX layout engine (scripts/limits/line
  breaking inside math are approximate). Use `render_math` for a real engine.
- **Inline images** inside a sentence render as alt chips; standalone images
  and embeds are real image widgets (the core has no inline-attachment layout).
- **Images**: remote/data payloads need `image_loader` (built-in handles local
  files and data SVG); local header reads are synchronous but tiny and cached,
  full raster decode stays asynchronous in the renderer.
- **Code highlighting**: syntax provider queries are compiled per cache entry;
  no incremental tree edit inside a fenced preview.
- **HTML** is never executed; HTML export escapes raw HTML blocks.
- **Serializers** reconstruct from the AST, not byte-identical source; escapes
  may normalize.
- **Virtual outline active state** relies on the measured anchor registry
  (virtualized views) or explicit `OutlineProps::active_id`; non-virtual
  scroll-derived active styling is best-effort.
- **Streaming** full-reparse fallback applies while global constructs
  (footnotes/reference definitions/open frontmatter) are present.

## Architecture

```
components/markdown/
  syntax/line_model.hpp      tabs/columns; raw bytes + exact byte offsets
  syntax/unicode.{hpp,cpp}   UTF-8, case-fold/lower, entities (data tables)
  syntax/entities_data.inc   generated HTML5 entity table
  syntax/unicode_data.inc    generated case tables
  syntax/unicode_word_data.inc generated word ranges
  syntax/table.{hpp,cpp}     row splitting by code spans/escapes, cell maps
  syntax/frontmatter.{hpp,cpp} YAML/TOML typed properties
  syntax/block.cpp           block parser, details/callouts/containers/tables
  syntax/inline.cpp          shared inline parser (also used by text)
  syntax/math.cpp            TeX -> Unicode + structure detection
  syntax/highlight.cpp       built-in lexers
  syntax/highlight_internal.hpp / highlight_engine.cpp  SyntaxProvider + LRU cache
  syntax/extensions.cpp      ExtensionRegistry + parsing helpers
  logic/document.cpp         Document utilities, slug, cache, tags
  logic/streaming.cpp        repair_stream, Stream, edit transactions/reparse
  logic/export.cpp           Markdown/HTML/plain serializers, search
  logic/security.cpp         URL policy, sandbox paths
  logic/image_size.cpp       image headers incl SVG + bounded LRU
  ui/MarkdownUi.hpp          Ctx/state helpers/declarations
  ui/build.cpp               document, paragraph/list/details/properties/footnotes/outline
  ui/inline.cpp              inline runs, recursive highlight, search split
  ui/code.cpp                code block, cache/provider, wrap, scrollbars
  ui/table.cpp               content-aware widths, scroll, caption/copy
  ui/images.cpp              image pipeline, policy, loader, cache, placeholders
  ui/math.cpp                render_math + native typeset fallback
  ui/parts.cpp               callouts table, containers, embeds, block editor
  ui/labels.cpp              Labels lookup + shared Copy button
  ui/virtual.cpp             bounded height/anchor caches, measurement
  api/api.cpp                view/outline registry entry + manifest mapping
  data/component.json        manifest
```

Core additions used by Markdown and shared by other components:
`TextRun::background/background_radius` (the renderer skips automatic code
background when an explicit run background is present; layout cache keys it),
`TextRun::font_family`, `Element::on_link`. The text component's inline
markdown now delegates to the markdown component's shared inline parser.

## Bound animations

- Role `enter` → clip `markdown/enter/document_reveal`.
- Role `hover` → clip `markdown/feedback/hover_lift`.

They are manifest data: changing them hot-reloads with the window open. Full
catalog in [Animation catalog](../guides/animations-catalog.md).
