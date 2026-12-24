---
title: "CodeEditor (code_editor)"
group: components
order: 40
summary: "Complete editor as a focusable surface: piece-table buffer, own selection, gutter, virtualized scroll, modular tree-sitter decorations via the host SyntaxProvider, read-only mode, built-in diff viewer, and reactive cursor position for host chrome."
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

> 🌐 [Leer en español](../../es/components/code_editor.md)

# CodeEditor — `code_editor`

A complete code editor in a single surface component. It is not a
multiline text field: it owns its buffer (piece-table), its selection, its
history, its virtualized scroll, and its decoration system. Syntax arrives
through an interface the component **requests** and the host implements
(grammars + `.scm` queries); BamboUI ships no compiled languages.

- Manifest: `components/code_editor/data/component.json` (id `code_editor`)
- Typed API: `bamboo::code_editor::build(ui, props)` in
  `include/bamboo/components/code_editor/CodeEditorApi.hpp`
- Registry: `create("code_editor", ui, props)` (no provider: plain text)

## Usage

```cpp
bamboo::code_editor::CodeEditorProps props;
props.name = "code_editor_" + path;   // identidad del documento (clave de estado)
props.value = content;                // valor inicial / recarga externa
props.syntax = "python";              // id de lenguaje para el provider
props.syntax_provider = &my_provider; // host: gramáticas + .scm (o nullptr)
props.on_change = [](const std::string& text) { mark_dirty(); };

Element editor = bamboo::code_editor::build(ui, props);

// Al guardar / cerrar:
std::string text = bamboo::code_editor::buffer_text(props.name);
bamboo::code_editor::close_editor(props.name);
```

State survives across rebuilds under `props.name`. If the host changes
`value` while the buffer has no user edits, the editor reloads
(consumes it); if the user edited, the host's old value is ignored.

## Manifest props

| Prop | Type | Default |
| --- | --- | --- |
| `value` | string | `""` |
| `size` | number | `14` |
| `syntax` | string | `"none"` (no provider: plain) |
| `selectable` | boolean | `true` (legacy, ignored) |
| `read_only` | boolean | `false` |
| `font_family` | string | `"monospace"` (embedded Obel Mono, see below) |
| `selection_bezier` | boolean | `true` (Monaco-style Bézier selection; `false` = square bands) |
| `whitespace` | string | `"selection"` (dots in selection; `"all"` or `"none"`) |
| `caret_animation` | number | `0` (instant caret; `1` = smooth slide between columns) |
| `caret_line_animation` | number | `0` (instant line jump; `1` = smooth slide between rows) |
| `radius` | number | `-1` (theme input radius; `0` = square) |
| `radius_tl` | number | `-1` (inherits `radius`) |
| `radius_tr` | number | `-1` (inherits `radius`) |
| `radius_br` | number | `-1` (inherits `radius`) |
| `radius_bl` | number | `-1` (inherits `radius`) |
| `auto_pair` | boolean | `true` (bracket/quote autopairing, see below) |

## Editor font (mono by default)

The editor **always** uses a monospaced font by default, defined by
the engine — not by the host or the app theme:

- **Obel Mono** is embedded in `libbamboo.so` (the Innerta editor mono
  and scrakk-web), with **Lilex** (Regular/Bold/Italic/BoldItalic)
  as an embedded fallback chain. No files next to the executable and no
  system fonts.
- The generic family `"monospace"` resolves in this order: Obel Mono →
  Lilex → JetBrains Mono → Fira Code → Cascadia Code → Source Code Pro →
  Roboto Mono → Ubuntu Mono → DejaVu Sans Mono → Liberation Mono → any
  registered family with "mono" in its name.
- `CodeEditorProps.font_family` defaults to `"monospace"`. Empty also
  means the engine's default mono. Any other value is an explicit family
  (must be registered via `txt::api::load_*`).

To change it there is the public API (`CodeEditorApi.hpp`):

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>

// Todas las instancias sin familia explícita:
bamboo::code_editor::set_default_editor_font_family("JetBrains Mono");

// Una sola instancia (por props.name):
bamboo::code_editor::set_editor_font_family("mi_editor", "Fira Code");
std::string actual = bamboo::code_editor::editor_font_family("mi_editor");

// Volver al default embebido (Obel Mono):
bamboo::code_editor::set_default_editor_font_family("");
```

Precedence: per-instance override > explicit `props.font_family` >
engine default. The UI default font
(`txt::api::set_default_family`, e.g., the one a theme applies) does **not**
reach the editor: if an app wants its theme to govern the editor too, call
`set_default_editor_font_family()` explicitly when activating the theme.

## Zoom and rebindable shortcuts

Zoom is a per-instance scale over `props.size` (1.0 = 100%, range
`kEditorMinZoom`..`kEditorMaxZoom`), applied on each editor build. Changing it rescales
the scroll offset (same content anchored) and marks the tree for immediate
rebuild: the change is visible instantly,
without needing another gesture.

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
using namespace bamboo::code_editor;

zoom_editor_in(ui, "mi_editor");            // x1.1
zoom_editor_out(ui, "mi_editor");           // /1.1
reset_editor_zoom(ui, "mi_editor");         // 1.0
set_editor_zoom(ui, "mi_editor", 1.5f);     // escala exacta (clamp)
float z = editor_zoom("mi_editor");
global_default_zoom: set_default_editor_zoom(1.25f); // instancias nuevas
```

Keys that trigger zoom live in a **component shortcut registry**
(global to all instances, rebindable by the app):

| Action | Default combos |
| --- | --- |
| `ZoomIn` | Ctrl+=, Ctrl+KP_Add, Ctrl+RightBracket |
| `ZoomOut` | Ctrl+-, Ctrl+KP_Subtract, Ctrl+Slash |
| `ZoomReset` | Ctrl+0, Ctrl+KP_0 |

GLFW identifies keys by US position, so on layouts where `+`/`-`
are elsewhere they arrive as RightBracket/Slash (e.g., LatAm: the physical
`+` key is reported as RightBracket); that is why the defaults cover
both. Holding the key repeats (continuous zoom).

```cpp
using namespace bamboo::code_editor;
// Reemplazar, agregar o quitar bindings (se aplican a todas las instancias):
set_editor_shortcuts(EditorShortcutAction::ZoomIn,
                     {{GLFW_KEY_EQUAL, kShortcutModControl}});
add_editor_shortcut(EditorShortcutAction::ZoomOut,
                    {GLFW_KEY_KP_SUBTRACT, kShortcutModControl});
clear_editor_shortcuts(EditorShortcutAction::ZoomReset);
auto combos = editor_shortcuts(EditorShortcutAction::ZoomIn); // consultar
```

A combo is `{key, mods}`: `key` = GLFW code (`GLFW_KEY_*`) and `mods` =
required bits (`kShortcutModShift/Control/Alt/Super`, same values as
`GLFW_MOD_*`). It matches if the key is exact and all bits are
present in the event; it is best to include modifiers so as not to override
typing.

## Autopairing

Typing an opening character inserts its closing pair with the caret in the
middle; typing the closer when it is already the next character skips over it;
Backspace between the pair deletes both; Enter between the pair expands it
(opening, indented new line, closer on its own line). The logic
lives in `logic/autopairing/` as a data-driven engine with one folder
per pair type (`brackets/`, `quotes/`, `angle/`, `comment/`, each
with its `logic.cpp`) added by `registry.*` (`AutopairRule
{open, close}` as strings, so multi-character rules work), not in
input commands: adding a pair is adding a rule.

Defaults per type folder (`brackets/`, `quotes/`, `markdown/`,
`comment/`): `()`, `[]`, `{}`, fullwidth/CJK, straight and curly quotes
(`"`, `'`, backtick, `“”`, `‘’`, `«»`), `**`, `__`, `~~`, `/*...*/`, and
`<!--...-->`; plus dynamic `tags/`: `>` after `<name ...>` inserts
`</name>` (does not trigger on comparisons `a<b` or self-closing `<br/>`). Symmetric
quotes never auto-close after a word character (apostrophes
like in `don't` stay plain). With an active selection there is never pairing
(typing replaces, as always).

Per host, per instance: `set_editor_autopairs` replaces the table,
`add_editor_autopair` adds/replaces by opening character,
`clear_editor_autopairs` empties it, and `set_editor_autopair_enabled` is the
master switch (above `props.auto_pair`, which only seeds
initial state). Bézier selection is controlled separately with
`set_editor_selection_bezier`.

## Caret animation

The caret has two optional and **independent** movements, each with its
type `1: slide`. Instead of jumping, the bar travels the distance with
a short curve:

- **Columns** (`caret_animation`): deleting a character moves the caret
  smoothly left instead of snapping.
- **Rows** (`caret_line_animation`): when changing line (arrows, Home/End,
  click) the caret travels vertically to the destination row.

Time and curve **do not live in C++**: they are in the clips
`animations/code_editor/caret.json` and `animations/code_editor/caret_line.json`,
linked by the component manifest:

```json
"animations": {
  "caret": "code_editor/state/caret",
  "caret_line": "code_editor/state/caret_line"
}
```

They are normal state clips: the component passes the caret's **x** and **absolute
y** as targets and the runtime interpolates from the previous value. The y is measured in document space, so the offset remains
correct if the viewport scrolls during the trip. Both clips last the
same (80 ms, like VS Code's `transition: all 80ms`) and share a
curve, so a simultaneous line **and** column change travels diagonally.
Tweaking duration, easing, or `tick_rate` is editing the JSON (with
hot reload). There is no hardcoded timing in the editor.

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
using namespace bamboo::code_editor;

CodeEditorProps props;
props.name = "mi_editor";
props.value = "...";
props.caret_animation = CaretAnimation::Slide;          // columnas, tipo 1
props.caret_line_animation = CaretLineAnimation::Slide; // filas, tipo 1
```

| Type | Value | What it does |
| --- | --- | --- |
| `Off` | `0` | The caret is painted exactly at the text position (default). |
| `Slide` | `1` | Animates that axis with the clip linked to its role. |

With row animation active, a line change also animates x (even if
column animation is disabled) if the column changes at the same time: it is the diagonal
trip. With column animation only, a row change does a horizontal
*snap*. On the same line, column animation covers any caret movement
(typing, Backspace, arrows, click), like VS Code's smooth caret. Animation does not touch blinking: the caret still reads
`ui.caret_visible()` and the player stops when it arrives.

It can also be changed per instance from the API, with the same
precedence as `whitespace` (the setter wins over the prop):

```cpp
set_editor_caret_animation(ui, "mi_editor", CaretAnimation::Slide);
set_editor_caret_line_animation(ui, "mi_editor", CaretLineAnimation::Slide);
CaretAnimation eje_x = editor_caret_animation("mi_editor");
CaretLineAnimation eje_y = editor_caret_line_animation("mi_editor");
// Desactivar solo el salto de línea, dejando el de columnas:
set_editor_caret_line_animation(ui, "mi_editor", CaretLineAnimation::Off);
```

To add another type in the future: a new enum value, its role in
`animations`, and the corresponding JSON clip. The painter does not change.

## Automatic caret scroll

Independently of animations, after every movement or edit the editor
checks the caret against the scroll viewport and adjusts offsets
if it fell outside (Enter at the end of the viewport, arrows, PageDown, paste, undo…).
The calculation uses the metrics of the last laid-out frame, so it does not
need to wait for another build or the host to call `reveal_offset`.

**Horizontal axis:** when a line overflows the visible width, the same
reveal pans horizontally following the caret when typing, clicking,
with arrows, and with Home/End (including Ctrl+Home/End), without depending on the
horizontal bar being visible. Content keeps its natural width
(intrinsic) so the viewport computes the real `scroll_max_x`; long lines
also accept Shift+wheel / horizontal trackpad.

**When changing lines** (vertical arrows, PageUp/PageDown, click on another
row, etc.) the horizontal offset returns to the left: the smallest valid
pan is chosen to show the caret. If the new line is normal, scroll
stays at 0; if the caret is truly far away due to nested indentation (`{ }`) or
a very long line, it pans only as needed for the caret to enter the
viewport.

The horizontal scope uses the same viewport and the same BambooUI bar as
vertical (same width, hover, radius, proportional thumb, drag, and hit-testable lane,
now rotated at the bottom instead of the right). It is configured with
`CodeEditorProps::scroll` / `set_editor_scroll_options()` just like the
vertical one; `mode_x = ScrollbarMode::Hidden` (or `scrollbar_x: "hidden"` in the
manifest) hides only the horizontal bar while keeping automatic caret
panning.

Horizontal scroll width covers the **entire document** (cached per
buffer revision + font size/family), not only the rows of the virtualized
window: when scrolling vertically the horizontal bar keeps
its thumb and range even if longer or shorter lines enter or leave the
built window.

The content also reserves **eight blank lines below the last
line**, like any editor: you can keep scrolling well past it and the
caret never sticks to the bottom edge. When the caret enters that zone,
reveal goes straight to max scroll, so the blank block stays
whole instead of being consumed line by line when pressing Enter.

## Radius

`CodeEditorProps::radius` (prop `radius` in the manifest) rounds the
editor's entire surface **and** its internal viewport:

| Value | Effect |
| --- | --- |
| `-1` (default) | Uses `Theme::radius_input` |
| `0` | Square corners |
| `> 0` | Explicit radius in logical px |

Each corner can be overridden with `radius_tl`, `radius_tr`,
`radius_br`, and `radius_bl`: `-1` inherits `radius` and `0` makes that corner
square. For example, an editor living below a breadcrumb bar:

```cpp
p.radius = 10.0f;
p.radius_tl = 0.0f;   // arriba cuadrado
p.radius_tr = 0.0f;
// abajo conserva 10
```

To make the editor flush with its container, pass it the same radius as the
card/panel containing it:

```cpp
code_editor::CodeEditorProps p;
p.name = "editor";
p.value = source;
p.radius = 12.0f;                 // el radio del contenedor
container.child(code_editor::build(ui, p));
```

Both the root and the scroll viewport background are rounded, so no square
corner covers the radius. The gutter, lines, and scrollbar stay inside. The **Code editor**
card in the example uses `8` at the bottom and `0` at the top to
match the host. Scroll content leaves a bottom margin and a right
margin the size of the corner, so lines do not paint over the radius when scrolling.

## Whitespace and tabs

Spaces and tabs are painted as an editor **decoration**
(`WhitespaceDecoration`, in `logic/decorations/whitespace/`), not as a
special case of the line painter. The decoration emits `LineDecor::Marker` (x,
width, color, and whether it is a tab) and the viewport draws them: a dot for each space
and an arrow across each tab.

| Mode (`WhitespaceMode`) | What it shows |
| --- | --- |
| `Selection` (default) | Only spaces and tabs inside the current selection |
| `All` | All spaces and tabs on visible lines |
| `None` | None |

Through typed props:

```cpp
code_editor::CodeEditorProps p;
p.name = "editor";
p.whitespace = code_editor::WhitespaceMode::All;   // Selection / None
```

Through the registry, the manifest accepts the string:

```cpp
Props{}.set("whitespace", "all")   // "selection" (default) o "none"
```

At runtime, per editor, the override wins over the prop:

```cpp
code_editor::set_editor_whitespace(ui, "editor",
                                   code_editor::WhitespaceMode::Selection);
code_editor::WhitespaceMode actual = code_editor::editor_whitespace("editor");
```

Color comes from `theme.fg_muted` with alpha: there is no hardcoded gray. The
decoration only reads the buffer and selection, so offsets, caret, and
copying do not change. In `Selection` with no selection nothing is emitted; in `All`
it walks only the visible window (the editor is already virtualized), with an
early-out per line without spaces.

In the example: **Code editor** card in `bamboo_text_example`, with **Off / Selection / All**
buttons that call the API.

## Host API

`include/bamboo/components/code_editor/CodeEditorApi.hpp` — what the
component exposes to the owning app. Everything is addressed by `props.name` (an
unknown name returns empty values or the default, without crashing):

| Function | What it does |
| --- | --- |
| `build(ui, props)` | Builds the complete editor surface |
| `buffer_text(name)` | Current buffer text, with user edits |
| `close_editor(name)` | Discards the instance state (when closing its tab/document) |
| `document_symbols(name)` | Flat document symbols: `{kind, name, start_offset, end_offset, line, end_line}` (0-based lines, inclusive `end_line`), in document order |
| `breadcrumb_trail(name)` | Chain of symbols containing the caret, from outside in: `{kind, name, offset}` |
| `caret_offset(name)` / `caret_line(name)` | Caret offset and line (0-based) |
| `cursor_position(name)` | `EditorCursorPosition` snapshot: offset, 1-based `line`/`column` for display, 0-based/byte coordinates, and selection range |
| `cursor_position_signal(name)` | Reactive cursor signal to bind any retained binding (`bind_text`, `bind_style`, `bind_bounds`) without polling or rebuild |
| `bind_cursor_text(el, name, formatter)` | Shortcut: registers `bind_text` on `el` using the cursor signal and a host formatter |
| `reveal_offset(ui, name, offset)` | Places the caret at an offset, focuses the editor, and scrolls until the line is visible |
| `set_editor_zoom` / `editor_zoom` / `zoom_editor_in` / `zoom_editor_out` / `reset_editor_zoom` | Per-instance zoom (see previous section) |
| `set_editor_shortcuts` / `add_editor_shortcut` / `clear_editor_shortcuts` / `editor_shortcuts` | Rebindable shortcut registry (ZoomIn/ZoomOut/ZoomReset) |
| `set_editor_autopairs` / `add_editor_autopair` / `clear_editor_autopairs` / `editor_autopairs` / `set_editor_autopair_enabled` / `editor_autopair_enabled` | Per-instance autopairing rule table (see next section) |
| `set_editor_selection_bezier` / `editor_selection_bezier` | Selection shape: Bézier polygon (Monaco) or square bands |
| `set_editor_underlines(ui, name, spans)` / `clear_editor_underlines(ui, name)` / `editor_underlines(name)` | Replaces the instance's diagnostic underlines (`EditorUnderline`), or clears them |
| `syntax_issues(name)` | `ERROR`/`MISSING` nodes from the last tree-sitter parse (`SyntaxIssue`) |
| `editor_undo(ui, name)` / `editor_redo(ui, name)` | Undo/redo the last edit (respects `read_only` and notifies `on_change`) |
| `editor_cut(ui, name)` / `editor_copy(ui, name)` / `editor_paste(ui, name)` | Cut/copy/paste using the editor's own selection and the host clipboard |
| `editor_select_all(ui, name)` | Selects the entire document |
| `editor_has_selection(name)` / `editor_can_undo(name)` / `editor_can_redo(name)` / `editor_read_only(name)` | State for enabling menu rows |

- `document_symbols` comes from the provider's `tags.scm` query (`@definition.*`
  + `@name`); without tags for the language, the engine falls back to a generic node
  walk with a declarative `name` field (class/struct/function/
  method/enum/…). Cached per buffer revision.
- `breadcrumb_trail` is the containing chain already resolved: the host only
  paints the crumbs. Click navigation is `reveal_offset` on the symbol's
  offset.
- Typical consumer: breadcrumbs and outline read `document_symbols` +
  `caret_line` on every frame and navigate with `reveal_offset` (example:
  `features/breadcrumbs/` in Scrakk Studio native).
- The font is changed with `set_default_editor_font_family` /
  `set_editor_font_family` / `editor_font_family` (previous section).

### Cursor position for the status bar

`cursor_position(name)` returns an `EditorCursorPosition` with 1-based `line` and
`column` ready for display, plus offset, 0-based/byte coordinates, and
selection. For an indicator to follow the caret without rebuilding the view, use
the reactive signal or the text shortcut:

```cpp
Element pos = text("");
code_editor::bind_cursor_text(pos, editor_name,
    [](const code_editor::EditorCursorPosition& c) {
        return "Ln " + std::to_string(c.line) + ", Col " +
               std::to_string(c.column);
    });
statusbar.child(pos);
```

The format, labels, colors, and placement belong to the host: BamboUI
only provides the data and updates bindings linked to
`cursor_position_signal(name)` (also works for `bind_style`/`bind_bounds`).
See the guide [Editor cursor for status bars](../guides/editor-cursor-statusbar.md).

## Underlines and diagnostics

The editor does not invent diagnostics: the host computes and pushes them. Two
independent APIs cover the local case (tree-sitter) and the generic case (LSP,
search, extensions):

```cpp
std::vector<bamboo::code_editor::EditorUnderline> spans;
spans.push_back({.start_line = 4, .start_column = 8,
                 .end_line = 4, .end_column = 13,
                 .color = red, .style = bamboo::code_editor::UnderlineStyle::Wavy,
                 .message = "unexpected ';'"});
bamboo::code_editor::set_editor_underlines(ui, props.name, std::move(spans));
```

- Lines and columns are 0-based, and columns are **bytes** within the
  line, same as the buffer and tree-sitter `TSPoint`s.
- An empty range is painted with a minimum width so it remains visible.
  A span crossing lines is clipped to each line's segment.
- `UnderlineStyle` offers `Wavy` (error/warning), `Straight`, `Dotted`
  (hints), and `Double`. The host picks the color from its theme.
- `set_editor_underlines` compares against the current set and repaints only when
  it changed; calling it every frame is cheap. `clear_editor_underlines` is the
  shortcut to empty it.
- `syntax_issues(name)` exposes what the parser already found while editing: `ERROR`/`MISSING`
  nodes with offsets, start/end line/column, and a message (`Syntax error` or
  `Missing 'x'`). Problems on the same line are merged so a typo does not generate dozens of rows.
- The host decides what to do with both: paint `EditorUnderline`, list them in
  a Problems panel, count them in the status bar, etc. BamboUI only paints
  the spans it receives.
- The stroke is **one SDF instance per span**: the pattern (wave, dots,
  double line) comes from the box width in the shader, not from a node per
  point. A 200,000 px underline costs the same as a 2 px one, and the
  text measured to compute the width is bounded for huge lines
  (single-line minified files).

### Host context menu

`CodeEditorProps::on_context_menu` lets the app paint its global menu
(Scrakk uses the same `context_menu` as the rest of the IDE). If the callback is
present, the editor:

- places the caret at the click point (if it falls outside the current selection),
- gives focus to the instance,
- and calls the host with `EditorContextMenuRequest`:

```cpp
struct EditorContextMenuRequest {
    std::string editor;
    float x, y;                 // ventana, px lógicos
    bool has_selection;
    bool can_undo, can_redo;
    bool read_only;
};
```

The host builds rows with `editor_undo`/`editor_redo`, `editor_cut`/`copy`/
`paste`, `editor_select_all`, and the state getters. Without a callback, the click
keeps bubbling to the generic menu the app has at the root. Details of the
actions are in the table above.

## Provider interface (requested by BamboUI)

`include/bamboo/components/code_editor/SyntaxProvider.hpp`:

```cpp
class SyntaxProvider {
  virtual GrammarHandle grammar_for(std::string_view lang_id) const = 0;
  virtual std::optional<std::string> query_for(std::string_view lang_id,
                                               std::string_view kind) const = 0;
  virtual LangConfig config_for(std::string_view lang_id) const;
};
```

- `grammar_for` returns an opaque host handle (e.g., `const TSLanguage*`
  of a tree-sitter grammar loaded with dlopen). The engine never compiles
  grammars: each app decides which languages it ships and how.
- `query_for(kind)` returns the `.scm` text: `highlights`, `indent`,
  `folds`, `injections`… Without a query of a type, that decoration does not exist.
- `config_for` provides comments, brackets, and indent unit.

In Scrakk Studio the implementation lives behind its extension system
(type `langs`, builtin and user `.sef` packages with `parser.so` +
`queries/*.scm`): the editor asks, the app answers. WHICH languages exist is
the host's decision; HOW they are requested is the component contract.

## Read-only

Besides `CodeEditorProps::read_only`, an existing instance can be
locked or unlocked hot:

```cpp
bamboo::code_editor::set_editor_read_only(ui, "mi_editor", true);
bool ro = bamboo::code_editor::editor_read_only("mi_editor"); // true
bamboo::code_editor::clear_editor_read_only(ui, "mi_editor"); // vuelve a props.read_only
```

In read-only mode the buffer accepts no keyboard, paste, cut, undo/redo, or
`set_editor_text` / `insert_editor_text` / `replace_editor_range`; caret,
scroll, copy, and selection remain available. Diff mode always forces
`read_only`, above any host override.

## Diff viewer

The `code_editor` component can present a diff document instead of the
editable buffer. There is no hardcoded content: everything arrives through data types
and APIs in `CodeEditorApi.hpp`.

### Diff data and construction

`CodeDiff` contains `files` (`CodeDiffFile`). Each
file carries path, old path for renames, `status` (Modified / Added /
Deleted / Renamed / Copied), `binary`, `hunks`, and full texts
`old_text`/`new_text` when the diff is source-backed (allows expanding
context without changes). Each `CodeDiffHunk` has a unified header
(`old_start`, `old_count`, `new_start`, `new_count`, `section`) and
`CodeDiffLine` lines with `kind` (Context / Added / Removed), optional line
numbers, text, intra-line change ranges, and a `no_newline` flag.

Two constructors cover the usual cases:

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>

// 1. Dos textos completos -> un archivo con hunks, emparejamiento y
//    resaltado de palabras intra-línea.
auto file = bamboo::code_editor::diff_file_from_texts(
    "src/net/backoff.rs", old_text, new_text, /*context_lines=*/3);

// 2. Un parche unificado / git diff -> lista de archivos.
std::vector<bamboo::code_editor::CodeDiffFile> files =
    bamboo::code_editor::parse_diff_patch(patch_text);

bamboo::code_editor::CodeDiff doc;
doc.files.push_back(std::move(file));
```

### State API

```cpp
bamboo::code_editor::set_editor_diff(ui, "diff_editor", std::move(doc));
bool active = bamboo::code_editor::editor_has_diff("diff_editor");

bamboo::code_editor::set_editor_diff_mode(
    ui, "diff_editor", bamboo::code_editor::DiffViewMode::Split);
auto mode = bamboo::code_editor::editor_diff_mode("diff_editor");

bamboo::code_editor::clear_editor_diff(ui, "diff_editor");
```

`set_editor_diff` switches the instance to review mode and leaves it read-only.
`clear_editor_diff` returns to the normal editor while keeping the read-only
override or `props.read_only`.

### View mode without its own chrome

The viewer paints no top bar, title, or mode buttons: it fills the full
available height. Unified/Split layout is controlled from the host chrome
with `set_editor_diff_mode` / `editor_diff_mode`, for example as
options of the context menu of the tab hosting the diff (in Scrakk the diff
tab uses the global `context_menu` with Unified / Split options and
a check on the active one). The default mode is **Unified** (the
`Unificado` button in the menu).

### Summary for any component

The API exposes computed totals (no hardcoded numbers) so tabs, badges, status bars,
or other app chrome can paint them as they like:

```cpp
bamboo::code_editor::DiffSummary total =
    bamboo::code_editor::diff_summary(doc);          // antes de set_editor_diff
bamboo::code_editor::DiffSummary live =
    bamboo::code_editor::editor_diff_summary("diff_editor"); // estado vivo
std::vector<bamboo::code_editor::DiffFileSummary> per_file =
    bamboo::code_editor::editor_diff_files("diff_editor");
// total.files, total.additions, total.deletions
```

In Scrakk the file tab uses `editor_diff_summary` to show
`+N` in green and `−M` in red next to the name, and other components
can query `diff_summary` / `editor_diff_summary` without depending on the
viewer.

### Viewer behavior

- **No top bar:** the viewer paints no title container ("Changes"),
  totals, or buttons; diff rows start at the top edge.
- **Unified / Split:** `set_editor_diff_mode` changes the row layout; added
  or deleted files use a single full-width column in Split. The change keeps the
  document data and rebuilds the rows.
- **File header:** in multi-file documents there is a per-file header
  with path, status, and `+N / −M`; it is not collapsible. In a single-file
  document no repeated header is painted: the name lives in the tab,
  avoiding duplicating the name inside the diff.
- **Highlighting:** syntax via `SyntaxProvider` (captures cached per old/new
  side, including multiline spans) and intra-line changes by matching
  removed/added lines with token diff; line backgrounds, gutter,
  3 px side bar, and line numbers colored from the active
  `Theme` (red/green with theme roles).
- **Folded context:** unchanged ranges between hunks collapse with
  `N unmodified lines`; gutter buttons expand 20 lines
  (up/down or both ends) or the whole range, and the text also
  expands. Without full texts (patch-only patch) the range is shown
  but cannot be expanded.
- **Selection and copy:** dragging over code text selects real text
  across lines, and `Ctrl+C` copies that selection (or the line selected
  by number with a click in the gutter). `↑`/`↓` move the line
  selection and `Esc` clears it. Text selection uses BamboUI's native
  model: code nodes are `text_selectable(true)` and text is
  extracted with syntax runs included.
- **Virtualization:** rows are built in a window around the scroll
  offset with 24-row overscan; the viewport is marked
  `virtualized(virtual_row_height = line)` to rebuild the window
  when scroll leaves the span. Horizontal scroll walks long lines
  with its own bar.
- **Read-only:** in diff mode the editable editor's keyboard/pointer
  handlers are not attached; `set_editor_text`, undo/redo, cut/paste, and
  any editing API return false.

## Internal anatomy (app component)

```text
logic/buffer/        piece-table (original + add buffer, undo por inversión)
                     line-index incremental, revision + rango sucio por edit
logic/selection/     selección propia (anchor/focus, multi-cursor futuro)
logic/movement/      motions: palabra/línea/página con goal column
logic/history/       undo/redo con coalescing de tecleo y borrado
logic/syntax_client/ tree-sitter incremental (ts_tree_edit + reparse)
logic/diff/          modelo de datos, motor LCS/tokens, parser de parches,
                     estado de filas/piegues y resaltado por lado
logic/decorations/   contrato común + registry + una carpeta por decoración
  highlight/         highlights.scm -> runs por línea (captura -> token de tema)
  indent_guides/     modelo whitespace (estilo Innerta): columna visual del
                     prefijo real medida en la fuente del editor (tab = unidad
                     renderizada, espacios = unidad inferida del archivo),
                     líneas en blanco heredan el mínimo vecino; conteo
                     ceil(columna/unidad), guías en columnas múltiplo de la unidad
  folds/             folds.scm (@fold) -> chevron en el gutter
  bracket_match/     pareja de brackets del config alrededor del caret
  word_highlight/    ocurrencias de la palabra bajo el caret en la ventana
ui/viewport/         líneas visibles + gutter + spacers (virtualización)
ui/diff/             visor diff: filas virtualizadas, gutter, cabeceras,
                     pliegues y selección
ui/input/            teclado/char/puntero → comandos del buffer
```

Rules that make this efficient and maintainable:

- **One decoration = one folder = one query (or config) + one data painter.**
  The registry only instantiates those the provider feeds. Adding one is a new
  folder and one line in the registry; nothing else knows about it.
  Decorations paint as data (`LineDecor`: runs, rects, vlines, gutter
  suffix) and the viewport turns them into Elements clipped by its clip.
- **Incremental invalidation**: each edit bumps the revision and declares its
  dirty range; the tree is reparsed with `ts_tree_edit` and each decoration
  only recomputes if its cached range overlaps.
- **Own selection, not global**: per-document anchor/focus, bands
  clipped to the tab viewport by layout construction. No frame selection:
  no flicker or escapes from the container.
- **Virtualization**: only window lines are built
  (±40 overscan, 140 max) with exact-height spacers; the scroll
  host rebuilds the window when leaving the declared overscan
  (`virtual_overscan_rows`, 24 in the editor; default 12 in the engine).

## Focus and events

The editor root is a **focusable surface** (`Element::focusable()`):
a press gives it keyboard focus (by `key()`), and key/char/pointer arrive at
its handlers before the host's text fields. See the guide
[Creating a component](creating-a-component.md) §"Components that are complete apps".

## Bound animations

- Role `caret` → clip `code_editor/state/caret` (consumed by the component/host with `ui.components().animation()`).
- Role `caret_line` → clip `code_editor/state/caret_line` (consumed by the component/host with `ui.components().animation()`).
- Role `caret_loop` → clip `code_editor/loop/caret_pulse` (consumed by the component/host with `ui.components().animation()`).
- Role `enter` → clip `code_editor/enter/editor_reveal` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
- [Surfaces and focus](../guides/events.md)
