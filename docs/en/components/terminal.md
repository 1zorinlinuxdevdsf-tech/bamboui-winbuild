---
title: "Terminal (terminal)"
group: components
order: 41
summary: "Real terminal: POSIX PTY / ConPTY + libvterm 0.3.3 + cell grid painted with the normal text renderer in cell mode. API, props, keyboard, mouse, scrollback, selection and limits."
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

> 🌐 [Leer en español](../../es/components/terminal.md)

# Terminal — `terminal`

A real terminal inside BamboUI: an interactive process on a
**POSIX PTY** (or **ConPTY** on Windows 10 1809+), its VT sequences parsed
by **libvterm 0.3.3** (the MIT copy also vendored by InnertaEngine) and a
**cell grid** painted by the **same text renderer** as the rest of the UI. There is no separate terminal renderer: the core learned a cell mode and the component only provides the
grid, backgrounds, cursor, and box-drawing geometry.

- Manifest: `components/terminal/data/component.json` (id `terminal`)
- Typed API: `include/bamboo/components/terminal/TerminalApi.hpp`
- Host session: `include/bamboo/components/terminal/TerminalSession.hpp`
- Registry: `create("terminal", ui, props)`

## Minimal usage

```cpp
#include <bamboo/components/terminal/TerminalApi.hpp>

terminal::Props props;
props.name = "build_shell";   // identidad de la sesión (sobrevive rebuilds)
props.cwd = project_root;
props.font_size = 12.0f;
props.line_height = 1.25f;
props.padding = 8.0f;

Element term = terminal::build(ui, props);
```

The view fills the box layout gives it and derives `cols`/`rows` from its real
size on the first frame (the core's `on_layout` delivers the final rect). The
PTY receives `TIOCSWINSZ` on POSIX and `ResizePseudoConsole` on Windows, so
`vim`, `htop`, and `less` see the correct size on both platforms.

## Manifest props

| Prop | Type | Default | What it does |
| --- | --- | --- | --- |
| `name` | string | `"terminal"` | Session/registry identity |
| `shell` | string | `""` | Empty = `$SHELL` or `/bin/bash` |
| `command` | string | `""` | Runs as `shell -c command` |
| `cwd` | string | `""` | Initial directory (empty = `$HOME`) |
| `font_family` | string | `"monospace"` | Embedded Obel Mono by default |
| `font_size` | number | `13` | Glyph size and cell base |
| `line_height` | number | `1.3` | Row height = `font_size * line_height` |
| `padding` | number | `0` | Inner view margin |
| `radius` | number | `0` | Corner radius of the terminal surface, in logical px |
| `radius_tl` / `radius_tr` / `radius_br` / `radius_bl` | number | `-1` | Per-corner overrides; negative inherits `radius`, `0` keeps that corner square |
| `cols` / `rows` | number | `0` | `0` = automatic from the laid-out area |
| `scrollback` | number | `2000` | History lines |
| `cursor` | string | `"block"` | `block`, `bar`, or `underline` |
| `copy_on_select` | boolean | `false` | Copies on releasing the drag |
| `mouse` | boolean | `true` | Forwards mouse if the app requests it |
| `keyboard` | boolean | `true` | Keys, IME commit and paste shortcuts reach the PTY |
| `pointer` | boolean | `true` | Master pointer switch; `false` makes the terminal transparent to hit-testing |
| `clicks` | boolean | `true` | Left/right/middle/extra button reports to the CLI |
| `motion` | boolean | `true` | Pointer motion reports to the CLI while `mouse` is on |
| `scroll` | boolean | `true` | Wheel forwarding to the CLI and local scrollback |
| `selection` | boolean | `true` | Left-drag text selection (works even with `clicks = false`) |
| `ime_enabled` | boolean | `true` | Accept host IME composition/commit |

### Interaction policy

All interaction switches default to `true`, so the terminal behaves normally
out of the box. Each category is independent:

```cpp
terminal::Props output;
output.scroll = false;        // only the wheel is disabled; clicks/selection/keys still work

terminal::Props inert;
inert.keyboard = false;       // no keys/IME/paste
inert.pointer = true;         // keep hit-testing (e.g. to allow selection)
inert.clicks = false;         // no press/release, no CLI mouse buttons
inert.motion = false;         // no pointer motion reports
inert.scroll = false;
inert.selection = false;

terminal::Props click_through;
click_through.pointer = false; // no clicks, wheel, hover, cursor or scroll capture at all
```

`pointer = false` marks the view as transparent to hit-testing so pointer
events pass to the parent/underlying widgets. With `pointer = true`, the
terminal ports InnertaEngine's terminal interaction rules: button reports use
xterm 1-based numbering (left/middle/right and extra buttons 8..11) with
shift/alt/ctrl modifiers; click presses and releases are offered to libvterm
when the CLI enabled mouse tracking, while a left press still anchors local
selection; middle click pastes the selection and right click clears it; wheel
deltas accumulate so one notch emits one xterm wheel press (button 4/5, never
a release), forwarded only when the app tracks the mouse, otherwise local
scrollback moves three lines per notch (skipped in the alternate screen).

The ANSI16 palette, fg/bg, cursor, and selection tint come from the theme
with `Palette::from_theme(ui.theme())`. A host can pass its own
`terminal::Palette` and `palette_from_theme = false`. Callbacks
(`on_title`, `on_bell`, `on_exit`) go through the typed API, not the manifest.

## What it added to the core (and why)

| Piece | Where | Purpose |
| --- | --- | --- |
| `Style::cell_width` + `Element::cell_grid(w)` + `TextProps::cell_width` | `include/bamboo/ui/style.hpp`, `element.hpp`, `components/text/TextTypes.hpp` | Cell layout: each cluster lands at `column * w`, widths 1/2, no ligatures or kerning. It still returns `txt::Layout`, so the usual renderer paints the glyphs. |
| `TextRun::background` + `background_radius` | `include/bamboo/ui/text_run.hpp` | Rectangular per-run background (terminal cell). The existing chip is rounded and line-height; it did not work. |
| `Element::on_layout(fn(Rect))` | `core/frame.hpp`, `layout.cpp` | The terminal derives `cols`/`rows` from the final box, not from a guess. |
| `Element::on_wheel(fn(dx, dy))` | `core/frame.hpp`, `core/app.cpp` | Raw wheel arrives: if the app enabled mouse tracking it is forwarded; if not, it moves scrollback. Previously the wheel only went to scroll containers. |
| `txt::shape_cells` | `src/text/font_db.cpp` | Shaping with `liga/clig/calt` off: a terminal cannot place an `fi` ligature across two columns. |

Cell mode uses the same width rules as libvterm: combining marks,
VS15/VS16 and ZWJ are zero; East Asian Wide/Fullwidth and emoji-presentation emoji are two
columns; VS16 converts a 1 cell into 2 (TR51); the rest,
including ambiguous ones (`→ ─ ●`), occupy one.

## Rendering

Each visible row is **one text node** with `cell_grid(cell_w)` and runs per
style. `cells::build_row` groups contiguous cells with the same fg/bg/weight/
italic/underline/strikethrough into a single `TextRun`; that produces a background per span,
not per cell. Continuation cells of a wide character are skipped (the
wide glyph already covers two columns).

- **Cursor**: the cursor cell swaps fg/bg inside the run (block); in
  `bar`/`underline` a rect is painted over the row. Only when focused and without
  scrollback offset.
- **Selection**: translucent rects per row, with its own grid selection
  (drag). `Ctrl+Shift+C` copies without trailing spaces.
- **Box drawing** (`U+2500..U+257F`): drawn as geometry on exact cell
  edges, not as glyphs. Includes rounded corners (`╭╮╰╯`)
  with a real arc, thick lines, doubles with both rails connected at the
  corners, and diagonals (`╱╲╳`). The cell grid rounds to device
  pixels (like Innerta) so there are no seams.
- **Blocks and quadrants** (`U+2580..U+259F`, except the
  `░▒▓` shades): the engine fills them with exact cell rectangles, not the
  font. That is what makes TUI block logos solid and tight;
  shades still use the glyph.
- **Scrollback**: `Shift+PageUp/Down`, wheel (when the app does not capture mouse),
  and `Ctrl+Shift+Home/End`. The parser mixes scrollback and screen in the same
  visible grid; there is no reflow when width changes (same as Innerta).
- **Alt screen**: `vim`/`htop` use the alternate screen; scrollback is not
  polluted and the cursor is shown normally.

## Keyboard, mouse, and clipboard

- GLFW → `VTermKey` map: Enter, Tab, Backspace, Escape, arrows, Insert,
  Delete, Home/End, PageUp/Down, and F1–F12, with Shift/Alt/Ctrl.
- `Ctrl+letter` is sent as a C0 byte (`Ctrl+C` = `0x03`), not as a UI
  shortcut. `Ctrl+Shift+C/V` are copy/paste.
- Committed text (including IME) arrives via `on_char` and goes to
  `vterm_keyboard_unichar`.
- Pasting uses `vterm_keyboard_start_paste`/`end_paste`: it respects the bracketed
  paste the shell has enabled.
- Mouse: if the application requested tracking, buttons/wheel/motion are
  forwarded through libvterm and written to the PTY; otherwise the wheel moves
  scrollback and dragging selects.

## Host sessions (builds, tests)

```cpp
terminal::SessionOptions options;
options.shell = "/bin/bash";
options.command = "cargo test";
options.cwd = root;

auto session = terminal::Session::spawn(options);
session->on_output = [](std::string_view bytes) { log(bytes); };
session->on_exit = [](int code) { mark_failed(code != 0); };

terminal::Props props;
props.name = "test_output";
props.session = session;  // la vista se ata al proceso del host
Element view = terminal::build(ui, props);
```

`Session` is a pimpl: the parser and PTY do not appear in the public header.
The session stays alive when the view closes (`terminal::close` only deletes the
registry entry; the host keeps its `shared_ptr`).

## Control API

```cpp
terminal::write(ui, "build_shell", bytes);       // stdin
terminal::resize(ui, "build_shell", cols, rows); // grilla + TIOCSWINSZ
terminal::close("build_shell");                  // cierra PTY y olvida la sesión
std::string screen = terminal::screen_text("build_shell", /*scrollback=*/false);
std::string all    = terminal::screen_text("build_shell", /*scrollback=*/true);
std::string sel    = terminal::selected_text("build_shell");
auto live          = terminal::session("build_shell");
```

## Architecture

```
components/terminal/
  data/component.json
  api/api.cpp                  entrada del componente + API pública
  syntax/syntax.{hpp,cpp}      Props del manifiesto -> terminal::Props
  logic/pty/                   PtySession POSIX + ConPTY (Windows)
  logic/parser/                VtParser sobre libvterm 0.3.3
  logic/session/               sesión, registro, pump, selección, resize
  logic/cells/                 grid -> runs, box/block geometry
  ui/ui.cpp                    filas, cursor, selección, punteros, teclado
  ui/theme.cpp                 ANSI16 + fg/bg/cursor/selección del tema
include/bamboo/components/terminal/
  TerminalApi.hpp
  TerminalTypes.hpp
  TerminalSession.hpp
third_party/libvterm/          libvterm 0.3.3 vendorizado (MIT)
```

## Example

`examples/text/cards/terminal.cpp` opens a real shell in the "Terminal" card of the
text example. Click to focus, type directly,
`Ctrl+Shift+C/V` copies and pastes, and `Shift+PageUp/Down` scrolls the history.

## Manual tests

- `ls --color`, `git log --color`, `printf` with SGR/truecolor.
- `vim`, `htop`, `less`, `tmux`, `mc`: alt screen, resize, mouse.
- `cargo build` / `npm test` in a host session, with `on_exit`.
- CJK/emoji/VS16/combining: columns do not drift.
- Box drawing (`tree`, `htop`) joins across cells.
- Paste multiline, `Ctrl+C` to a process, `Ctrl+Shift+Home/End`.

Automatic: `tests/terminal_test.cpp` (target `bamboo_terminal_tests`, ctest
`terminal`) covers cell layout (ASCII, CJK, VS16, combining,
ligatures), grid → runs, box drawing as geometry, PTY spawn, ANSI
colors, screen text, resize, and selection.

## Known limits

- No scrollback reflow when width changes (the screen itself is handled by
  libvterm).
- No OSC 8 links, OSC 52 (remote clipboard), OSC 7, or OSC 133 yet; the
  OSC tap remains a next phase. Title (OSC 0/2) and BEL do work.
- No blinking cursor or history scrollbar.
- On Windows the backend is ConPTY: `CreatePseudoConsole`,
  `ResizePseudoConsole`, and `ClosePseudoConsole` are loaded dynamically from
  `kernel32`, so the DLL builds with old SDKs and fails with a clear message
  on systems older than Windows 10 1809.
- The palette resolves when each cell is entered: changing theme hot does not
  recolor accumulated scrollback.
- No IME preedit: committed text arrives via `on_char`, but in-progress
  composition is not drawn.
- No screen reader; terminal text does not participate in the core's global
  selection (the terminal has its own).

## Bound animations

- Role `enter` → clip `terminal/enter/boot_fade` (automatic wiring by the registry).
- Role `loop` → clip `terminal/loop/cursor_glow` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).
