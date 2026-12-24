---
title: "Editor cursor for status bars"
group: guides
order: 65
summary: "code_editor delivers caret position and selection as a snapshot and as a bindable reactive signal; the host decides format, labels, theme, and placement without hardcoding data or rebuilding the view."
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

> 🌐 [Leer en español](../../es/guides/editor-cursor-statusbar.md)

# Editor cursor for status bars

BamboUI's `code_editor` exposes the live caret position so the app can
build its own chrome (status bar, inspector, floating indicator, etc.). The
library **only delivers the data**; text, labels, language, colors, and placement are the host's decision.

## What it delivers

`EditorCursorPosition` (`include/bamboo/components/code_editor/CodeEditorTypes.hpp`):

| Field | Unit | Use |
| --- | --- | --- |
| `offset` | byte in buffer | exact caret offset (`focus`) |
| `line` | 1-based | line number for display (e.g., `Ln 8`) |
| `column` | 1-based, Unicode characters | column for display (e.g., `Col 10`); a multi-byte character counts 1, a tab counts 1 |
| `line_index` | 0-based | line for indexes/syntax (`caret_line`) |
| `column_bytes` | 0-based, bytes within line | column for decorations/tree-sitter/`SyntaxIssue` |
| `has_selection` | bool | there is a non-empty selection |
| `selection_start` / `selection_end` | bytes | selection range (start inclusive, end exclusive) |

`line`/`column` are human-facing coordinates ready to format; the 0-based/byte fields avoid conversions when the host already works in buffer space. There is no `"Ln"`/`"Col"` text or fixed format in BamboUI.

## On-demand snapshot

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
using namespace bamboo::code_editor;

EditorCursorPosition pos = cursor_position("code_editor_" + path);
uint32_t offset = pos.offset;
uint32_t line = pos.line;       // 1-based
uint32_t column = pos.column;   // 1-based
```

`cursor_position(name)` returns the current state even if the editor has not yet
painted a frame. Legacy functions `caret_offset(name)` and `caret_line(name)` remain available (offsets and 0-based line).

## Reactive signal and binding

For the indicator to follow the caret without polling or logic in `view()`, the
editor keeps a `Signal<EditorCursorPosition>` cell per instance:

```cpp
const Signal<EditorCursorPosition>& sig = cursor_position_signal("editor");
```

The signal updates on every caret movement, click/drag, edit,
undo/redo, and editor API action (`reveal_offset`, `set_editor_text`,
`insert_editor_text`, `replace_editor_range`, `editor_select_all`, etc.).
Like any `Signal`, it can be used with any retained binding
(`bind_text`, `bind_style`, `bind_bounds`) or read with `sig.get()`.

Shortcut for host-formatted text:

```cpp
Element pos = text("");
bind_cursor_text(pos, "editor", [](const EditorCursorPosition& c) {
    return "Ln " + std::to_string(c.line) + ", Col " + std::to_string(c.column);
});
statusbar.child(pos);
```

`bind_cursor_text` registers a `bind_text` depending on the signal: when the
caret moves, only the linked node is re-evaluated (and its damage repainted) without the
app storing state or rebuilding the status bar. The signal keeps
its pointer when closing and reopening the editor; if the document closes, the host
decides whether to hide the chip or show a placeholder.

## Example: BorealChat-style status bar chip

Presentation is assembled in the host with theme tokens and the format it chooses
(here `Ln X, Col Y` with both numbers 1-based):

```cpp
Element chip = div().flex().items_center().gap(4.0f).h(px(22.0f)).px(8.0f)
                   .rounded(ui.theme().radius_sm).bg(colors::transparent);
Element text_pos = text("");
bind_cursor_text(text_pos, editor_name, [](const EditorCursorPosition& c) {
    return "Ln " + std::to_string(c.line) + ", Col " + std::to_string(c.column);
});
text_pos.text_color(ui.theme().fg_muted).font_family("monospace").font_size(12.0f);
chip.child(text_pos);
```

For states without a cursor (for example files open but with no editor built yet),
the host can store a placeholder or combine the signal with its own state; BamboUI
does not impose that behavior.

## Semantics and limits

- Displayed line and column are **1-based**; the first character of the first
  line is `Ln 1, Col 1`.
- `column` counts Unicode characters (UTF-8 code points) within the line,
  not visual tab columns or grapheme clusters. If the host needs
  another unit, it has `column_bytes`, `offset`, `selection_start/end` and can
  convert with its own logic.
- The signal keeps no history: it always reflects the editor's current caret.
- Formatters and labels live in the host, so the same editor works
  for any language or status bar style.
