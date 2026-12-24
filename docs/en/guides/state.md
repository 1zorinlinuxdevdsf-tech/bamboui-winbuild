---
title: "State"
group: guides
order: 40
summary: "Two stores with different jobs: host Ui::state() (survives rebuild and hot-reload) and Signal<T> for local reactive cells. Plus the controlled-controls pattern."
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

> 🌐 [Leer en español](../../es/guides/state.md)

# State

The view rebuilds when something requests a rebuild, but with the retained scene a rebuild that only changes paint no longer re-measures or re-places, and live bindings update nodes in place without calling the view. Anything that must survive lives outside the view function. BamboUI gives you two places, and they are not interchangeable:

| Store | Lives in | Survives a hot-reload | When |
| --- | --- | --- | --- |
| `Ui::state()` (`State`) | The window (`include/bamboo/core/state.hpp`) | Yes | sliders, filters, texts, switches: everything the user leaves set |
| `Signal<T>` | Your object | No (dies with your module) | A local reactive cell whose change requests repaint |

## State: the host store

`State` stores flat data per key: float, int, bool, and string. It is flat on purpose. A template store would bake every instantiation into the view module and make hot-reload swaps depend on the in-memory layout matching across generations. Four typed accessors keep the boundary at strings and numbers, as the header says.

```cpp
const float volume = ui.state().get_float("volume", 40.0f);
const bool compact = ui.state().get_bool("compact", false);
const std::string query = ui.state().get_string("search", "");
const int tab = ui.state().get_int("tab", 0);

ui.state().set_float("volume", next);
ui.state().set_bool("compact", true);
ui.state().set_string("search", texto);

bool existe = ui.state().has("volume");
ui.state().erase("volume");
```

Three properties that matter day to day:

1. **Writing repaints.** The host installs a change hook (`State::on_change`) and every write requests a rebuild. You do not need to also call `request_repaint()` for a state change to show.
2. **Survives hot-reload.** The view module is unloaded and reloaded; the window and its `State` are not. This is exactly why the text example stores search, volume, and each switch in host keys and not in module variables.
3. **The key is the contract.** Read and write must use the same key and type (a `get_bool` on a key stored as float returns the fallback). There is no key registry: the example convention is lowercase_with_underscores.

## Signal: local reactive cells

`Signal<T>` (`include/bamboo/ui/signal.hpp`) is a minimal cell: reading never assigns, and writing a different value notifies the host with the signal's pointer. If the signal feeds a binding (`bind_text`, `bind_style`, `bind_bounds`), the host updates only those retained nodes; otherwise classic repaint/rebuild is kept.

```cpp
Signal<int> counter{0};
int ahora = counter.get();
counter.set(1);
counter.update([](int v) { return v + 1; });
counter = 5;
```

Use it for state that belongs to a live object of yours (a store, a document model), not for what the view must remember after a reload. A signal captured in a module lambda dies with the module: keep it in the host or convert it to `State` if it must survive.

Honest header detail: there is still no generic `Computed<T>`/`Effect` with implicit tracking; the fine-grained link is declared explicitly when attaching a binding with `{&signal}`. The retained engine already uses that source to classify paint/layout and update nodes without rebuild.

## Controlled controls: the golden rule

BamboUI interactive controls are **controlled**: when activated they report the next value through a callback, but do not store it. The next build must bring the already updated value. Without that round trip, the control stays where it was — and for switch and checkbox, the animation clip does not even start, because the target did not change.

```cpp
toggle::SwitchProps sw;
sw.checked = ui.state().get_bool("wifi", true);
sw.on_change = [&ui](bool next) { ui.state().set_bool("wifi", next); };
row.child(toggle::build(sw, ui));

slider::SliderProps vol;
vol.value = ui.state().get_float("volume", 40.0f);
vol.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
row.child(slider::build(vol));
```

Inputs follow the same idea with text: the field edits a host buffer and notifies with `on_text_change` before the next build, so whoever filters (the gallery search) reacts with the fresh value.

## IME and host state

The IME service (`bamboo::ime::ImeService`) and the edit buffer live in
`AppState` (`src/core/app.cpp`), not in the view: they survive rebuilds and
hot-reload, and are queried through `ui.ime()` (`Ui::ime()` returns `nullptr` on
headless hosts that do not wire it). The composing text (preedit),
`composing()`, `active_client()`, `candidates()`, and `capabilities()` come from
the service; visible preedit is mirrored into `Node::ime_state` for the renderer and
in `code_editor` it is read with `ui.ime()->preedit_for(editor_name)`.

Editable fields store text, caret, selection, overwrite mode,
undo/redo history (`ImeEditHistory`, with per-token coalescing), and preedit in
`ime::ImeEditableState` (`include/bamboo/ime/ImeText.hpp`); the
`ime_editable_commit`, `ime_editable_delete_surrounding`,
`ime_editable_undo/redo`, and `ime_editable_surrounding` operations are the same ones the
host uses and the ones tested headless. Configuration is loaded at startup
(`ImeConfig::load_from_env`) and does not depend on view state; apps
can listen to `ui.ime()->set_on_event`/`set_on_commit`/`set_on_preedit` to
push events into `State` or their own model. Architecture details,
keyboard rules, and limits are in [IME input](input-ime.md).

## Where NOT to store state

- In a static or file global in the view: it dies or resets with the reloadable module, and it is the number-one cause of "everything reset on save".
- In an `Element` kept across frames: the handle points to the old frame's arena.
- In the control itself: it has no memory between builds beyond what you pass it.

## Live bindings

For frequently changing values (counters, progress, status text) the
recommended path — and the one normal apps use — is to stop reading them in
`build()` and attach them to the node with `bind_text`, `bind_style`/`bind_bg`, or
`bind_bounds`. The binding receives its source (`Signal` or `State` key) and the
engine automatically decides whether repaint or layout is needed. Complete example,
classification rules, and limits in
[Retained updates and bindings](retained-updates.md); the comparison
between automatic default, manual paint-only, and legacy rebuild is in the
[Decision guide](paint-only-guide.md).

## Next steps

- [Events and input](events.md) — writing state from gestures.
- [Your first app](../getting-started/your-first-app.md) — the complete pattern.
