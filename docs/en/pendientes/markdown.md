---
title: "Obsidian / NSH-level Markdown"
group: pendientes
order: 20
summary: "Historical plan and delivered status for the Obsidian/NSH-level markdown component: parser with AST/positions, block reading renderer with streaming and per-part styles, extensions, images/math/tables/virtualization, block-level Live Preview editing, and the remaining in-node conceal work on code_editor. References: Obsidian, NSH TextView/RichEditor, and Zed."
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

> 🌐 [Leer en español](../../es/pendientes/markdown.md)

# Obsidian / NSH-level Markdown

> **Status:** implemented in the [markdown component](../components/markdown.md).
> Phases 0–3 and 5 are delivered, and phase 4 has block-level source editing,
> block-level Live Preview (conceal), stable block ids and edit transactions.
> In-node conceal / variables-height lines inside `code_editor` remain future
> work. The component page lists the honest limits and the current API; the
> proposed API snippets later in this page are historical design notes.

## Phase status

| Phase | Status | Where |
| --- | --- | --- |
| 0 · Parser | Done with our own parser (CommonMark + GFM, no external dependency) and one shared inline parser also used by the text component | `components/markdown/syntax/{inline,block,table,frontmatter,unicode,extensions}.cpp` |
| 1 · Basic reading | Done | `ui/build.cpp` |
| 2 · Full reading | Done: content-aware tables with horizontal scroll/copy/caption, highlighted code + provider cache + Wrap + Copy + scrollbars, data-driven callouts, footnotes with inline footnotes/backrefs, anchors, parse cache, images with SVG/SVG-data/async loader/policy, math callback + native stacked fallback, variable-height virtualization with bounded caches and anchor jumps | `ui/{build,code,table,images,math,parts,virtual}.cpp`, `logic/{document,image_size,security}.cpp` |
| 3 · Obsidian and streaming | Done: wikilinks, embeds with full ViewProps propagation and image embeds, `==mark==`, tags API, YAML/TOML frontmatter with typed properties and editable UI, Unicode math, incremental `Stream` with immutable snapshots and differential-safe `repair_stream` | `syntax/*`, `logic/{streaming,export}.cpp` |
| 4 · Editing | Block-level delivered: raw block editing (`editing`/`live_preview` + `on_edit`), stable block-id state keys, edit transactions/add/delete/split helpers, editable properties. Still pending: in-node conceal and variable-height lines in `code_editor` | `ui/{build,parts}.cpp`, `logic/streaming.cpp` |
| 5 · Third-party extensions | Done: `MarkdownExtension` + `ExtensionRegistry` (inline/block rules, fence renderers, highlighters, emoji overrides, postprocessors), plus `render_code`, `highlighter`, `syntax_provider`, `render_math`, `resolve_image`, `image_loader`, `resolve_embed`, `labels`, events and security policy | `MarkdownTypes.hpp`, `MarkdownApi.hpp`, `syntax/extensions.cpp` |

## Where we are

| Piece | Today |
| --- | --- |
| Parser | `components/markdown/syntax/*`: blocks (headings, setext, lists/tasks, quotes/callouts, tables, fences, HTML/details, containers, definitions, footnotes, frontmatter, TOC), inline tree with exact source offsets and a line model that preserves tabs, Unicode case-fold/entities data tables, shared with `components/text/syntax/markdown.cpp`. |
| Blocks | All block kinds are real `Block` variants with ranges, task offsets, table cell ranges, stable ids and depth limits. |
| Render | Per-block builders using text runs/backgrounds, flex rows/grids, scroll viewports; runs always cover the plain string; selectable=false reaches every text node; parts and i18n labels on every part. |
| Selection | Exists across nodes (`TextSelection::anchor_node/focus_node`, multi-node copy); chrome/checkboxes/markers use `text_selectable(false)` and disable the I-beam. |
| Long lists | Variable-height virtualization (opt-in), thread-safe Ui-scoped bounded LRU height cache, complete style hash + `style_version`, measured anchor map for outline/unmounted headings, incremental remeasurement. |
| Editing | Block-level raw editing and block-level Live Preview conceal (active block source, rest rich), edit session stable keys, transactions and delete/split helpers, editable frontmatter properties. `code_editor` still has uniform line height and no conceal/widgets. |
| Extensions | Formal `MarkdownExtension` / `ExtensionRegistry` with data callbacks; no hardcoded tool/language names. |

## How the references do it

### Obsidian

- **Two engines, not one.** The editor (CodeMirror 6) uses an incremental
  Lezer-style parser (`@lezer/markdown`) and paints with decorations. The reading
  view renders separately, by **sections** (one top-level block per
  section), and **virtualizes**: it only mounts sections near the viewport.
- **Live Preview** = the source text remains the truth. Marks
  (`**`, `#`, `[[ ]]`) are **hidden** when the caret is not in their range, and
  certain ranges are **replaced by widgets** (checkboxes, images, formulas,
  callouts, embeds). When the caret enters, the range goes back to source.
- **Custom syntax** over CommonMark + GFM: `[[wikilinks]]`, `![[embeds]]`,
  callouts `> [!note] Title` (collapsible with `+`/`-`), `#tags`, `==highlight==`,
  `%%comments%%`, YAML frontmatter (Properties), `$math$`/`$$blocks$$`,
  `^blocks` and footnotes.
- **Extension API:** `registerMarkdownPostProcessor` (tweaks rendered output),
  `registerMarkdownCodeBlockProcessor(lang, fn)` (a ```` ```mermaid ```` fence
  is painted by a plugin), and `registerEditorExtension` (extends
  the editor).

### NSH (`TextView` and `RichEditor`)

- **`TextView`** (reading and streaming AI responses): Markdown, HTML, or
  its own `Document` → `Document / Block / Inline` model (markdown-rs +
  its own layers: `:::` containers, CJK, autolinks, math). Each block is a
  **keyed row (position + type)**: during streaming only the growing row is
  rebuilt, and previous rows keep their nodes (blocks shared by `Rc`).
- Everything is **built on its `Text` primitive**: a paragraph, a heading, or
  a cell is a single text with spans. Inline code is a span with a background,
  links are clickable spans, and images are inline attachments.
- **Per-part style** (`TextViewParts`: `heading1`, `code`, `link`,
  `alertTip`, `listMarker`…) over a default reading typography
  taken from theme tokens.
- **Render functions** (`render_code_block`, `render_table_actions`, custom
  nodes), declared syntax **extensions**, events (`on_link_press`), and
  **single selection** across all blocks, excluding "chrome"
  (bullets, numbers, icons).
- Robustness: maximum nesting depth, streaming repair (unclosed marks at
  the end), and deferred long lists.
- **`RichEditor`** is another path: a structured ProseMirror-style editor
  (schema, transactions, steps, plugins), with Markdown import/export.
- Zed does something similar to Obsidian: tree-sitter-markdown in the editor and
  `pulldown-cmark` in the preview.

**Conclusion:** all three separate **reading** from **editing**, and share a
**document model** with source positions.

## Proposed architecture (historical plan; delivered pieces summarized above)

Four layers, in the project's component pattern (the core parses
nothing: `text_run.hpp` says so; components decide):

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

### 1 · Parser and model (`md::Document`)

- **CommonMark + GFM base with positions.** Options evaluated:
  - **cmark-gfm** (C, BSD): AST with line and column per node, tables, tasks,
    strikethrough, autolinks, and footnotes, plus a C syntax extension API.
    **Recommended** as the base for the reading view.
  - **md4c** (C, MIT): the fastest, includes wikilinks and math spans, but it is
    SAX, without convenient positions and without footnotes. Worse for Live Preview and
    for an AST.
  - **Own parser**: total control, but reaching CommonMark compliance
    (more than 600 spec cases) is a lot of work. Only worth it if
    the previous two do not fit.
- **Own extension layer** (as NSH does over markdown-rs): wikilinks
  `[[a|b]]`, embeds `![[x]]`, callouts/alerts `> [!tip]` (collapsible), `==mark==`,
  `#tags`, `%%comment%%`, YAML frontmatter, math `$…$` / `$$…$$` / `\(…\)`,
  `^block-id`, `:::` containers, and CJK emphasis rules.
- **Model:** `Block` variants (Paragraph, Heading, List/Item with task,
  Quote, Callout, CodeBlock, Table, ThematicBreak, Html, Math, Footnote,
  Frontmatter, Custom) and `Inline` (Text, Strong, Emph, Strike, Mark, Code,
  Link, WikiLink, Image, Embed, Math, Tag, FootnoteRef, Break, Custom). All
  carry a **`SourceRange`** (byte offsets in the original source), because
  Live Preview, search, and scroll sync need it.
- **Incremental and streaming:** the document is split into top-level
  blocks. On a change, only dirty blocks are reparsed (plus the
  following ones until state resynchronizes: an open fence changes everything after it).
  On an append (streaming), it reparses from the last stable block and repairs
  open marks at the end. Unchanged blocks keep their identity (hash), and the UI
  reuses their build.
- **Limits:** maximum nesting (32 levels, like NSH) and non-recursive traversal
  of anything exceeding the limit.
- **Single truth:** inline parsing in the `text` component switches to the
  `markdown` inline parser (same result, no dual implementations).

### 2 · Reading renderer (`markdown` component)

- **One builder per block type**, built on existing primitives:
  - paragraph, heading, and cell → one `text` node with `TextRun` (free
    selection and wrap);
  - lists → row with a marker (chrome, not selectable) and a column;
  - code → box with horizontal scroll and highlighting reusing the
    `code_editor` `SyntaxProvider`/tree-sitter in read-only mode, plus a
    copy button;
  - tables → content-aware column widths with horizontal scroll, caption and copy;
  - callouts → box with icon, per-type color, and folding;
  - images → `image_path` node;
  - math → phase 3.
- **Per-block cache.** BamboUI rebuilds the tree every frame, so a block's
  build is memoized by (block hash, width, theme, style generation). A document
  with thousands of blocks cannot be rebuilt entirely every frame.
- **Variable-height virtualization.** Implemented: each block is measured, its
  height is stored in a bounded Ui-scoped LRU with a complete style hash, and
  only blocks near the viewport are mounted, like Obsidian sections.
- **Selection and copy:** cross-node selection excludes chrome via
  `text_selectable(false)` and `disable_cursor(Cursor::IBeam)`; copy-as formats
  are delivered through `export_document()` / Copy buttons.
- **Heading anchors** (slug) and `scroll_to(anchor)` for internal links.

### 3 · Core additions needed

| Addition | Purpose | Also benefits |
| --- | --- | --- |
| **Inline attachments in text** (an `Element` or image filling a gap within a line) | inline math, task checkboxes, large emoji, mentions as widget, streaming caret | chat, editor, any rich text |
| **Span background with radius and padding** (generalize `chip`) | inline code | mentions, labels |
| **Variable-height virtualization** | long documents | chat lists, feeds |
| **Cheap text measurement** (min/max width of a block without full layout) | table column floors | layout in general |
| **Typed link events** (href, type, range) | `on_link`, wikilinks | `text` |
| **Copy as format** (plain/markdown/HTML to clipboard) | copy | editor |
| **Variable-height lines + soft wrap in `code_editor`** | large headings in Live Preview | prose editor |
| **Replacement decorations (widgets) and conceal in `code_editor`** | Live Preview | any language (inlay hints, folding) |

### 4 · Live Preview editor (Obsidian level)

On top of `code_editor`, not a new editor, following Obsidian's model:
source is the truth and the view is decorated.

- **Syntax:** `tree-sitter-markdown` (block and inline grammars, the ones
  Neovim and Zed use) through the existing `SyntaxProvider`, which already does
  incremental reparse. It gives ranges for conceal and widgets without relying on
  the reading parser (two engines, like Obsidian and Zed).
- **New decorations** in `components/code_editor/logic/decorations/`:
  - **conceal**: hide marks outside the caret range;
  - **replace**: a widget `Element` instead of a range (checkbox, image,
    formula, callout, embed);
  - **line style**: per-line size and weight (headings).
- **Needs** variable-height lines and soft wrap in the editor viewport
  (today `line_height_for(size)` is uniform). It is the biggest structural change in the plan.
- **Alternative discarded for now:** a structured ProseMirror-style editor
  (NSH's `RichEditor`). It is better for non-markdown documents (own schemas),
  but for markdown notes Obsidian's model preserves the exact source and reuses
  `code_editor`.

## Delivered API

The production API is documented in the [markdown component](../components/markdown.md).
The original sketch below has been superseded by the real surface:

```cpp
#include <bamboo/components/markdown/MarkdownApi.hpp>

markdown::ViewProps p;
p.source = note_text;                      // or p.document = markdown::parse_cached(note_text)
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
p.extensions.push_back(my_extension);
Element doc = markdown::view(ui, p);

markdown::Document parsed = markdown::parse(text, p.options);
auto next = markdown::reparse(parsed, new_text, markdown::Edit{at, removed, inserted});
auto matches = markdown::search(parsed, "query");
std::string html = markdown::to_html(parsed);
```

## Phases (original plan; see status above)

| Phase | Deliverable | Exit criterion |
| --- | --- | --- |
| 0 · Parser decision | Prototype with vendored cmark-gfm and conversion to `md::Document` | Passes the CommonMark and GFM spec; measures MB/s on this machine |
| 1 · Basic reading | `markdown` component: paragraphs, headings, lists, tasks, quotes, code (no highlighting), separators, images, links, and per-part styles | The repo README looks good in `bamboo_text_example`; `text` inline uses the new parser |
| 2 · Full reading | Tables, tree-sitter code and copy, callouts, footnotes, anchors, per-block cache, variable-height virtualization, and copy as markdown | A 10,000-block document scrolls smoothly on the HD 2500 |
| 3 · Obsidian and streaming | Wikilinks, embeds, `==mark==`, tags, frontmatter, math (inline and block, with inline attachments in the core), streaming with repair | A streaming AI response only rebuilds the last block |
| 4 · Live Preview | `code_editor` with variable-height lines and soft wrap, conceal, widgets, and line styles, and `tree-sitter-markdown` | Editing a note feels like Obsidian: marks only appear under the caret |
| 5 · Third-party extensions | Public extension API, code-block processors and post-processors; documentation and examples | A mermaid or mentions plugin without touching the component |

## Risks

- **Per-frame rebuild.** Without a per-block cache, a large document costs
  milliseconds per frame. The cache is a phase 2 requirement, not an optional
  optimization.
- **Live Preview** depends on big changes in the editor viewport
  (variable height and wrap). It should be done as a general improvement to
  `code_editor`, not as a markdown patch.
- **Math:** rendering TeX needs an engine (MicroTeX or a RaTeX-like port,
  which is what NSH uses) and inline attachments. It is the piece with the most external
  dependency.
- **Two parsers** (reading and editor) can diverge. Obsidian and Zed accept it;
  here it is mitigated with a shared test corpus.

## References

- Obsidian: [post-processing](https://docs.obsidian.md/Plugins/Editor/Markdown+post+processing), [`registerMarkdownCodeBlockProcessor`](https://docs.obsidian.md/Reference/TypeScript+API/Plugin/registerMarkdownCodeBlockProcessor), [its parser architecture](https://mnaoumov.dev/obsidian-markdown-parser/guides/architecture/), [`@lezer/markdown`](https://github.com/lezer-parser/markdown).
- NSH: [TextView](https://nsh.dev/elements/text-view), [TextView internal design](https://github.com/longbridge/nsh/blob/main/docs/dev/text-view.md), [RichEditor](https://nsh.dev/elements/rich-editor.md).
- BamboUI today: `components/markdown/syntax/{inline,block,table,frontmatter,unicode,extensions}.cpp`, `include/bamboo/ui/text_run.hpp`, `docs/en/guides/text.md`, `docs/en/components/code_editor.md`.
