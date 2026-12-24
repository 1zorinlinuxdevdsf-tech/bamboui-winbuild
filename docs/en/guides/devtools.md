---
title: "Devtools"
group: guides
order: 150
summary: "The inspector is a second BamboUI window running as its own process: laid-out tree, picker in the app window, optional rect/overflow overlay, mirror console, and a one-line-per-message protocol."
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

> 🌐 [Leer en español](../../es/guides/devtools.md)

# Devtools

The inspector is a second window, built with BamboUI, running as
its own process. It shows the tree the app actually laid out — ids,
rectangles, direction, padding, gap, text, and shape kind — plus the frame update
mode (`global`, `structural`, `layout-incremental`,
`paint(bindings)`, or `manual`) and a console mirroring the app's `BAMBOO_*`
output.

Nothing in the app needs to know how data travels: the core publishes the frame
after layout and the inspector reads it over a loopback socket.

```cpp
#include <bamboo/devtools/devtools.hpp>

devtools::open();        // levanta la ventana del inspector y empieza a publicar
devtools::toggle();      // F12 lo hace por ti dentro de App::run
devtools::close();       // deja de publicar y cierra la ventana
devtools::attached();    // ¿está abierta?
devtools::port();        // puerto loopback, o 0 si está cerrada
```

Starting with `BAMBOO_DEVTOOLS=1` opens the inspector at startup, so
a run configuration can request it without touching code. `App::run`
reads that flag, and the core calls `devtools::publish()` on every frame;
calling `open()` by hand is only needed on hosts that draw on their own.

## Element picker

The gesture is that of a browser inspector: you arm it in the inspector
window, move the pointer over the app, and the element under the cursor is outlined in place with its label
and size. A click selects it; Esc leaves the mode.

```cpp
devtools::picking();        // ¿está armado el picker?
devtools::set_picking(on);
devtools::selected();       // NodeId seleccionado, o kInvalidNode
devtools::select(id);       // seleccionar desde código de la app
```

While the picker is armed, clicks belong to the inspector: app buttons,
fields, and links do not see them. The outline is core chrome painted
on the top layer with base primitives, marked so hit-testing
and the published snapshot skip it.

Selection survives rebuilds: the core stores the element's path in the
tree, not the per-frame NodeId, and both windows show it. Selecting a row
in the inspector tree selects the same element in the app.

## Layout and overflow overlay

Besides the picker, devtools can paint a **layout overlay** in the app:
an outline for every laid-out box (theme `primary` color) and, for
children whose rect exceeds their parent's rect, an outline and badge in `danger` with
the excess in px. It is core chrome (`inspector_chrome`), not part of
hit-testing or the published snapshot. It is off by default and controlled in
three ways:

```cpp
devtools::layout_overlay();          // estado actual
devtools::set_layout_overlay(true);  // API de la app
```

- **Recuadros** button in the inspector header: sends the
  `overlay\tmode=1/0` command over the socket (same format as `pick`/`sel`).
- `BAMBOO_DEVTOOLS_LAYOUT_OVERLAY=1` variable when opening devtools.
- The data channel also travels in the snapshot: the `frame` message carries
  `overlay=0/1` and each `node` carries `overflow=0/1` and `overflow_px=<excess>`
  (maximum over the four sides, with tolerance
  `kLayoutOverflowEpsilon = 0.5` px). The inspector canvas paints those nodes
  in `danger` and the header/legend shows the count and excess; the tree
  marks rows with `!`.
- The textual dump (`inspect_tree`, `BAMBOO_INSPECT`) adds ` overflow=+N` on
  lines with real overflow.

For the engine's own overflow warning (`[overflow]` on stderr), use
`BAMBOO_LAYOUT_DEBUG` (see [Layout](layout.md) and
[Environment variables](../reference/environment-variables.md)).

## How it connects

```text
app process                                 devtools process
App                  layout::compute        bamboo_devtools --port=N
publish ───────────── 127.0.0.1:N ───▶ snapshot + logs
set_log_sink ──────── frames/logs ────  view (BamboUI)
```

- The app binds an **ephemeral** loopback port; there is no fixed port or PID
  file. The port travels to the inspector on its command line.
- The inspector binary is looked up next to the app executable, or where
  `BAMBOO_DEVTOOLS_BIN` points. The child starts detached (setsid) and clears
  `BAMBOO_DEVTOOLS` so an inspector never opens another inspector.
- One inspector at a time: a new window replaces the old one.

## Wire format

One message per line, tab-separated fields, key=value pairs:

| Message | Fields |
| --- | --- |
| frame | seq w h scale title hover sel update overlay |
| node | id parent kind x y w h dir gap pad shape caret focused overflow [overflow_px] key text |
| end | closes a frame |
| log | level text |
| bye | the inspector is closing |
| overlay | window→app command: `mode=1/0` turns on the layout overlay |
| pick | window→app command: `mode=1/0` arms the picker |

Frames are throttled to ~25 per second: an inspector reads a tree, not
a frame rate, and publishing slower than paint keeps serialization out of the hot path.
Unread frames are replaced, not queued; log lines are queued (bounded). The `update` field
of the `frame` message is additive and previous fields keep their order; the
value comes from `Frame::update_mode()` and is shown in the canvas header.

## The window

- **Inspector** — left: every node, indented by depth, with its
  key or text; right: the app viewport scaled to fit, with one
  rectangle per node drawn by the shapes component (those exceeding their
  parent in `danger` and with `!` in the tree). The selected node is outlined
  in accent color. The header has the `Recuadros` button for the overlay
  in the app. The layout legend includes
  `update=<mode>` to see whether the frame came from automatic default, an
  incremental relayout, a global/structural rebuild, or the manual
  escape hatch; names and meaning are in the
  [decision guide](paint-only-guide.md).
- **Console** — app log lines, colored by level, newest
  at the bottom.

## Without a window: the textual inspector

For tests and CI captures there is pure frame reading
(`include/bamboo/core/inspector.hpp`), without a window or GPU:

```cpp
std::string dump = inspect_tree(frame);          // una línea por nodo, indentado
auto path = inspect_path_at(frame, x, y);        // ruta raíz→hoja bajo un punto
std::string mode = inspect_update_mode(frame);   // "update=global" / ...
InspectOptions opts;
opts.show_update_mode = true;
std::string with_mode = inspect_tree(frame, opts); // antepone update=<modo>
```

The `BAMBOO_INSPECT` dump in embedded mode already prepends `update=<mode>`. The
update mode also appears in the `[dmg]` line with `BAMBOO_DAMAGE_DEBUG=1`.

## Limits

- Only BamboUI's log sink is mirrored; a printf from your code stays in
  the terminal.
- The tree is capped at 400 rows and the console at 600 lines to keep the
  panel responsive.
- Selection is inspector-side only: it does not drive the app.
- Process spawning is implemented for POSIX; on other platforms
  you can start `bamboo_devtools --port=N` yourself and call
  `open()` to publish.

## Next steps

- [Benchmarks](benchmarks.md) — measuring without the inspector in front.
- [Environment variables](../reference/environment-variables.md) — devtools and diagnostic flags.
