---
title: "Creating a component"
group: components
order: 5
summary: "The complete contract: data/api/syntax/logic/ui folder, component.json manifest, single C entry, CMake discovery, and the rules that keep the core generic."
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

> 🌐 [Leer en español](../../es/components/creating-a-component.md)

# Creating a component

A component is a self-contained folder in `components/`. The core
discovers it through its `data/component.json`, reads its metadata, and calls a
single C entry point. No core file includes a component header
or names an id: that is the property that makes adding a
component not touch the core.

```text
components/<id>/
  data/component.json      manifiesto: id, name, version, entry, props, animaciones
  api/                     superficie imperativa para otros componentes
  syntax/                  ayudantes fluidos/de estilo de este componente
  logic/                   estado puro, sin GPU, testeable
  ui/                      construye el árbol Element y exporta el entry point
```

Public headers live in
`include/bamboo/components/<id>/`. Other code can talk to a
component only through its `Api` (and its `Types`); `ui/`,
`logic/`, and `syntax/` are private to the folder.

## The manifest

`data/component.json` is the contract between the folder and the core. It is
embedded literally in the build and parsed by `bamboo::parse_manifest`.

```json
{
  "id": "button",
  "name": "Button",
  "version": "0.1.0",
  "entry": "button",
  "description": "Clickable action.",
  "props": {
    "label": { "type": "string", "default": "Continue" },
    "size": { "type": "number", "default": 14 },
    "disabled": { "type": "boolean", "default": false }
  }
}
```

| Field | Meaning |
| --- | --- |
| `id` | Unique. Must match the folder name and the [a-z][a-z0-9_]* pattern |
| `name` | Human-readable name, for logs. Default: the id |
| `version` | Manifest version. Default: 0.0.0 |
| `entry` | Entry suffix. Must match the id; the C symbol derives from it |
| `description` | Optional, informational |
| `props` | Schema of the data the component accepts |
| `animations` | Optional: role → clip id (animation binding) |

Each prop declares `type` (string, number, boolean), an optional `default`,
and an optional `required`. The core applies defaults, overlays the caller's
values, and warns about missing required ones; it never interprets a key.

The complete field-by-field (including clips) table is in the
[manifest reference](../reference/manifests.md).

## The entry point

`ui/ui.cpp` maps the generic `Props` bag to the component's typed props
and exports the C entry that registers the builder:

```cpp
#include <bamboo/component/entry.hpp>

namespace {
bamboo::Element build_button(bamboo::Ui& ui, const bamboo::Props& props) {
    // Lee props.string("label"), props.number("size"), props.boolean("disabled")
}
} // namespace

BAMBOO_COMPONENT_ENTRY(button, build_button)
```

The macro expands to the declaration of the C symbol that calls
`registry.register_builder("button", build_button)`. A component
registers exactly one builder for exactly one manifest id.

## Discovery and distribution

`cmake/BambooComponents.cmake` looks for
`components/*/data/component.json`, validates that each component has
`data/ api/ syntax/ logic/ ui/` and that id == folder, and generates the registry
table in the build. At runtime, `App` owns a
`ComponentRegistry`, loads the table, and the window builds with
`ui.components().create(id, ui, props)`. The registry:

1. registers id + JSON + entry **without parsing the manifest or calling the C entry** (parsing happens on first use of the manifest),
2. on the first `create(id)`, calls the C entry to get the builder (lazy loading: remaining manifest parsing happens after loading the app, in idle via `preload_parsed()`; a component that is never created never registers its builder),
3. fills manifest defaults (warning about missing required ones),
4. overlays the caller's props and invokes the builder.

The manifest is data: with the window open, the app rereads it from disk
when it changes, and the next build picks up new defaults and bindings without
recompiling. Identity is not data: adding or removing a component still
requires a rebuild, and a malformed edit whose id no longer matches its
folder keeps the last good manifest.

## Layer anatomy

| Layer | What goes there | What does not |
| --- | --- | --- |
| `data/` | The manifest (the only contract file) | Code |
| `api/` | The public typed surface (`build(props)` and the like) | Direct painting |
| `syntax/` | How to apply style/props to an existing `Element` | Owned state |
| `logic/` | Pure value resolution (clamps, derived defaults) | GPU, window, frames |
| `ui/` | Tree construction and the C entry | Logic reusable by others |

Reference components for copying the shape without copying the content:
`components/base/` (the window surface) and `components/text/`
(text with markdown; see its page). Each documents its layer split
in its `api/` and `ui/`.

## Rules

1. **The core is generic.** If a key or an id appears in `src/` or
   `include/bamboo/component/`, it belongs to the component folder.
2. **Types are POD.** No owned resources in the type surface;
   a string for text and numeric for the rest.
3. **Logic is headless.** If it needs a GPU or window, it goes in `ui/` or the
   core renderer.
4. **Syntax writes through the frame.** `Element` mutators
   store in the current frame's arena; do not keep a `Style&` across frames.
5. **Theme, not hardcode.** Read `Theme::current()` for colors, radii, and
   spacing tokens.
6. **One folder, one entry.** Exactly one builder registered per manifest.

## Checklist for publishing a new one

1. Create `components/<id>/data/api/syntax/logic/ui/` with the manifest.
2. Write the C entry with `BAMBOO_COMPONENT_ENTRY`.
3. Reconfigure and build: CMake discovers the folder without touching any file.
4. Add its public header under `include/bamboo/components/<id>/`.
5. Create its page in `docs/en/components/<id>.md` with the prop table
   generated from the manifest and link it from the index.

## Components that are complete apps

Some components are not widgets: they are surfaces with their own state, buffer, and
input (a code editor, a terminal, a canvas). The contract
remains the same (one folder, one entry), but internally they are
organized like a mini-application. The editor (`components/code_editor/`)
is the canonical example; what the core makes available to it:

### Focusable surface

`Element::focusable()` marks a node as a surface with its own keyboard.
When pressed (or a descendant is pressed), it takes focus through its `key()`;
events arrive in this order:

1. `on_key(key, action, mods)` — GLFW `GLFW_KEY_*`/`GLFW_MOD_*`. Returning
   `true` consumes it: neither editable fields nor window shortcuts see it.
2. `on_char(codepoint)` — committed text (includes `\t`).
3. `on_pointer_down/move/up(x, y)` — local px, with capture until release.

Focus survives rebuilds by key (`sync` in the host, same as edit focus).
`Ui::request_focus(key)` requests it from the app;
`Ui::surface_focused(key)` queries it (e.g., to paint the caret only
when the surface has focus). A press outside the surface releases it, and focusing an editable field replaces it.

### State that survives rebuilds

Components are stateless build functions: state lives in the component's
registry keyed by `name` (stable C++ objects behind a `unique_ptr`), never in
the tree. The host syncs its initial value against
a "last accepted value" copy: if the buffer diverges, the buffer wins.
`bamboo::code_editor::buffer_text(name)` / `close_editor(name)` are the
read and teardown pattern.

### Painting without rebuild

Keystrokes, caret, and decorations do not rebuild the whole app: they are
expressed as node data (`LineDecor`: runs, rects, vertical lines, gutter
suffixes) that the viewport turns into Elements already clipped by the
layout. A state change is announced by touching a `ui.state()` slot
(the host already marks dirty on state change), and the next build paints the
complete, consistent result — with no flicker between layers.

### Virtualization of long content

For huge documents/lists: build only the visible window (with generous
overscan) between two spacers of exact height, mark the viewport
with `virtualized(true)` + `virtual_row_height(h)`, and read the offset with
`ui.scroll_offset(key)` / `scroll_offset_x(key)` on each build. Smooth scrolling
offsets rects without rebuild; the host rebuilds the window when leaving
±12 rows of the built offset.

### Syntax and decorations (host contract)

The component defines the interface it **requests**; the host implements it from
its sources (grammars, extension packages, WASM…). In the editor:
`SyntaxProvider` (`grammar_for` / `query_for(kind)` / `config_for`). Each
capability is an independent decoration in its own folder, instantiated
by a registry only if the provider feeds it. Adding a language is the host's
job; adding a decoration is a new folder in the component.

## Next steps

- [Component index](README.md) — the 25 that already exist.
- [Architecture: component system](../architecture/component-system.md) — the registry inside.
