---
title: "Text"
group: guides
order: 30
summary: "Two similarly named paths: the primitive text() node and the text component. Inline markdown, wrap/ellipsis/line_clamp, weights, measurement, and runs."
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

> 🌐 [Leer en español](../../es/guides/text.md)

# Text

There are two things called "text", and confusing them is the number-one newcomer mistake. It is worth separating them calmly:

| | Primitive `text(s)` | Component `"text"` |
| --- | --- | --- |
| What it is | A bare Text node in the frame | A component with manifest, defaults, and markdown |
| How it is created | `text("Hola")` | `ui.components().create("text", ui, Props…)` |
| Style | Whatever you chain by hand (`text_size`, `text_color`) | Typed manifest props + subsequent chaining |
| Markdown | No: a single plain pass, unless you set runs with `text_runs()` | Yes, by default (see below) |

In practice you will mix both: the subtitle in the text example is a component with markdown; a label inside a hand-built button is the primitive. The component also bases its type on `txt::TextProps` (`include/bamboo/components/text/TextTypes.hpp`).

## The text component, in use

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

Manifest props (the full exact table is on the component page): `value`, `size` (15), `weight` (regular), `line_height` (1.35), `letter_spacing`, `align` (start/center/end), `wrap`, `line_clamp`, `markdown` (true), and `selectable` (true).

## Inline markdown

With `markdown: true` (default), `value` is parsed with `txt::markdown::parse` (`include/bamboo/components/text/TextMarkdown.hpp`), a thin adapter over the markdown component's shared inline parser (`components/markdown/syntax/inline.cpp`). What is supported:

- strong with double asterisks, emphasis with single asterisk, and both with triple
- strikethrough and code: ~~like this~~ and `code` (code uses the `monospace` family via `TextRun::font_family`)
- links with parenthesized destinations, images with exclamation mark, reference links, autolinks in angle brackets, and bare URLs
- backslash escapes, the broad HTML5 entity table, and hard breaks

Link spans are clickable and open their href through the system path. With `markdown: false` the string is painted literally, useful for paths, code, or user text that must not be interpreted.

It is inline markdown on purpose: a text node is one paragraph. Blocks (headings, lists, tables, fences, callouts, footnotes) live in the [`markdown`](../components/markdown.md) component, which builds one node per block and adds selection, anchors, outline, and streaming. You can also keep composing subtitles with explicit line breaks, as the example does.

## Wrap, ellipsis, and line_clamp

Three behaviors, and the default is the only one that reflows:

```cpp
Props{}.set("value", texto_largo)
Props{}.set("value", texto_largo).set("wrap", "ellipsis")
Props{}.set("value", texto_largo).set("line_clamp", 2)
Props{}.set("value", "/home/julia/fichero").set("markdown", false)
```

Detail verified in the component's code (`components/text/ui/ui.cpp`): the `wrap` strings it understands are `"nowrap"` and `"none"` (no wrapping), `"ellipsis"`, and anything else as wrap. Balance mode exists in the core (`TextWrap::Balance`) and is reached from `Element` (`.text_wrap(TextWrap::Balance)`), not from the component's string prop. String weights are `regular`, `medium`, `semibold`, and `bold` (any other value falls back to regular).

On an `Element` by hand, the shortcut for the common case is `ellipsis()`: one line and cut, in one call.

## Text and layout animation

`font-size` is an animatable layout channel from CSS: changing the font
size of a text node makes incremental relayout (`layout::relayout_dirty`)
invalidate the subtree's text memo, re-measure/shape with HarfBuzz, and
update the intrinsic height; siblings outside that subtree are not
re-measured. If the node has `height: auto`, height follows the measured
content. See [Layout, auto, and FLIP animations](css-layout-animations.md).

## Measure before placing

`txt::api::measure` (`include/bamboo/components/text/TextApi.hpp`) measures a run with the UI's default font, with or without wrap width:

```cpp
auto m = txt::api::measure("Hola", 15.0f);
auto w = txt::api::measure(texto, 15.0f, 240.0f);
txt::api::set_default_font("/ruta/fuente.ttf");
txt::api::set_text_scale(1.25f);
```

## System fonts: cost of `scan_system_fonts`

`txt::api::scan_system_fonts()` (in `include/bamboo/components/text/TextApi.hpp`)
recursively walks `~/.local/share/fonts`, `~/.fonts`, `/usr/share/fonts`,
and `/usr/local/share/fonts`, and **loads every** `.ttf/.otf/.ttc/.woff/.woff2` it
finds, synchronously on the calling thread. On machines with many
fonts that takes seconds: it is a real startup cost if you call it from
`main`. Nobody calls it for you (you only find it in the
`examples/font_test/` harness, which invokes it before `App::run`); if you only need
one family, prefer `txt::api::load_font_file(path)` (registers the faces of
one file, including all faces of a TTC) or `set_default_font(path)`,
and use `set_default_family(name)` to resolve by family. To measure with a
specific family and weight there is also the `measure` overload with
`font_family`/`weight`.

**Same family, different faces:** the registry stores a glyph signature
per face (`FaceEntry::glyph_sig`) so that weight/fallback mixing within
a family only combines faces with the same glyph IDs. If an app registers
an embedded Inter and then loads another Inter (Google Fonts or system), switching
between themes/families does not mix glyph tables and does not corrupt text.

## Text runs by hand

When your code produces the text (a highlighter, a diff, an editor), you do not need markdown: build runs (`include/bamboo/ui/text_run.hpp`) and pass them with `text_runs()`. Each run carries weight, italic, underline, strikethrough, code, link (with href), or image, and optionally a chip with a rounded background (mentions, channel pills). The code editor does exactly this: its syntax provider returns runs (see the `code_editor` page).

## Cell mode (terminal)

`cell_grid(w)` (or `Style::cell_width`) changes paragraph layout to **fixed
columns**: each grapheme cluster lands at `column * w`, wide
characters (CJK, emoji) occupy two columns and their continuation cell
contributes no glyph, and ligatures/kerning are disabled. It is still the same
`txt::Layout` and the same glyph atlas: there is no separate terminal renderer.
The `terminal` component and any grid surface use it.

For rectangular per-run backgrounds (cells, highlights, diffs) there is
`TextRun::background` + `background_radius`; `chip` remains the rounded
background for mentions.

## Selection

Text is selectable by default; labels acting as chrome (tabs, buttons) turn it off
with `selectable: false` or `text_selectable(false)` so a click never starts a selection or shows the I cursor. Selected text feeds the host's copy shortcuts (see [Events and input](events.md)).

Native selection spans multiple text nodes in tree order: when
dragging across lines, the host extracts the selection by concatenating intermediate
nodes and adds a line break when the parent changes. The `code_editor` diff
viewer uses this path (code nodes with `text_selectable(true)`)
to allow selecting and copying text across lines in addition to per-number line
selection.

## IME composition (inline preedit)

Editable fields (`input`, `multilineinput`) and `code_editor` integrate
the host IME service (`bamboo::ime::ImeService`): composing text
(preedit) is drawn **inline at the caret**, with committed text behind it, and
on commit it is inserted into the buffer with normal
selection/overwrite/undo/redo. Preedit is stored in the tree (`NodeImeState`, accessible as
`node.ime_state`) and the renderer paints it with theme tokens
`Theme::ime_preedit`, `ime_preedit_underline`, `ime_preedit_background`, and
`ime_preedit_selection`; there are no literal colors in the component. The
`ime_enabled` prop (default `true`) turns IME off per field without touching
normal typing. Architecture, backends, JSON/env configuration, and limits in
[IME input](input-ime.md).

## Next steps

- [State](state.md) — making text derive from readable state.
- [IME input](input-ime.md) — composition, inline preedit, and backends.
- Component page: [text](../components/text.md).
