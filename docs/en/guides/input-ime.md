---
title: "IME input (Input Method Editor)"
group: guides
order: 52
summary: "Modular, data-driven IME support in BamboUI: composition service, ImeBackend contract, real IBus backend (D-Bus/GIO) and prepared XIM/Windows/macOS backends, inline preedit with theme tokens, integration with input/multilineinput/code_editor/terminal, JSON/env configuration, and tests."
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

> 🌐 [Leer en español](../../es/guides/input-ime.md)

# IME input (Input Method Editor)

BamboUI ships an IME subsystem (`bamboo::ime`) for typing with input
methods that compose text before committing it: Chinese, Japanese, Korean,
Vietnamese, dead keys, emoji, etc. The design rule is the same as
in the rest of the toolkit:

- **The core knows no platform protocols.** Backends translate
  IBus/XIM/IMM32/`NSTextInputClient` into a common contract (`ImeBackend`) and
  `ImeEvent` events; the service (`ImeService`) and components only see
  those types.
- **Everything is data-driven.** Backend, timings, IBus client, auto-detection
  order, and preedit options come from `ImeConfig` (JSON and/or
  `BAMBOO_IME*` variables). Composition colors and styles come from
  `Theme` tokens.
- **Without composition, normal typing is identical to always.** The service
  only intercepts when an IME client is focused and the backend declares it
  consumes the key; `ime.enabled = false` or the `none` backend leave the
  keyboard path untouched.

## Architecture

| Piece | File | Responsibility |
| --- | --- | --- |
| Types and contracts | `include/bamboo/ime/ImeTypes.hpp` | `ImeEvent`, `ImeEventType`, `ImePreedit`, `ImeSurroundingText`, `ImeRect`, `ImeKeyEvent`, `ImeKeyResult`, `ImeCandidateList`, `ImeCapabilities`, `ImeBackendState`. |
| Configuration | `include/bamboo/ime/ImeConfig.hpp`, `src/ime/config.cpp` | `ImeConfig` with named defaults in `bamboo::ime::defaults`, strict JSON parser, environment overrides, and `validate()`. |
| Backend contract | `include/bamboo/ime/ImeBackend.hpp` | `ImeBackend` interface and `ImeBackendRegistry` registry/factory (`register_backend`, `create`, `resolve`). |
| IBus (Linux, D-Bus/GIO) | `include/bamboo/ime/IbusImeBackend.hpp`, `src/ime/ibus_backend.cpp` | Real `org.freedesktop.IBus` client: private bus connection, `InputContext`, signals and methods; optional build with `gio-2.0`. |
| XIM (X11, prepared) | `include/bamboo/ime/XimImeBackend.hpp`, `src/ime/xim_backend.cpp` | `XOpenIM`/`XCreateIC` through dynamic Xlib symbols; `filter_x11_event`/`lookup_utf8` hook for hosts that own the X11 loop. |
| Windows / macOS | `src/ime/windows_backend.cpp`, `src/ime/macos_backend.mm` | IMM32 and `NSTextInputClient`, behind `#ifdef` and added to CMake only on their platform. |
| Deterministic fake | `include/bamboo/ime/FakeImeBackend.hpp`, `src/ime/fake_backend.cpp` | In-process backend for headless tests and demos (preedit/commit/candidate injection and call counters). |
| Service | `include/bamboo/ime/ImeService.hpp`, `src/ime/service.cpp` | Composition state machine, focus between clients, keyboard rules, app/client callbacks, candidates, and context. |
| Text/editing | `include/bamboo/ime/ImeText.hpp`, `src/ime/text.cpp` | UTF-8, `ImeEditableState`, commit/delete_surrounding, undo/redo with coalescing, `ImeEditHistory`, application to the frame node. |
| Keyboard | `include/bamboo/ime/ImeKeyMap.hpp`, `src/ime/keymap.cpp` | GLFW key → X11 keysym (table + `XkbKeycodeToKeysym` if a `Display*` is available), GLFW mods → IBus mask. |
| Host | `src/core/app.cpp` | `Ui::ime()`, key/character routing before global shortcuts, editable/surface focus, caret rect and surrounding text, service `poll()`. |
| Render | `src/render/renderer.cpp`, `components/code_editor/ui/viewport/viewport.cpp` | Inline preedit: the renderer composes the editable node's text; the code editor inserts the preedit run on the caret line. |
| Theme | `include/bamboo/ui/theme.hpp`, `src/ui/theme.cpp` | Tokens `ime_preedit`, `ime_preedit_underline`, `ime_preedit_background`, `ime_preedit_selection`, `ime_candidate_*`. |

### Event flow

```text
 GLFW key/char/focus  ──▶ AppState (src/core/app.cpp)
      │  key                    │  focus_editable / focus_surface
      │                         ▼
      │                  ImeService::focus_client(id, callbacks)
      │                         │ FocusIn / FocusOut / Reset
      │                         ▼
      │                  ImeBackend (IBus / XIM / fake / none)
      │                         │  hilo worker GDBus (IBus) → cola mutex
      │                         │  wake callback (glfwPostEmptyEvent)
      ▼                         ▼
 ImeService::process_key_event   ImeService::poll()
      │  backend->ProcessKeyEvent      │ dispatch_event(ImeEvent)
      │  true → handled + suppress     ├─ PreeditUpdate/Clear → callbacks cliente/app
      │  false → host normal           ├─ Commit → cliente (inserta en buffer) + app
      │  composing: Escape cancela     ├─ DeleteSurroundingText → cliente
      │  printable no manejado se tira ├─ ForwardKeyEvent / Reset
      │  nav/edit no manejado → cancela└─ Candidates → estado + callback app
      ▼
 Render: preedit inline (nodo editable o run del code_editor) con tokens del tema
```

The IBus worker thread only does GDBus I/O, decodes signals, and pushes
`ImeEvent` into a mutex-protected queue; it calls the host's `wake` (in
`App::run`, `glfwPostEmptyEvent`) so the loop wakes up. D-Bus calls
(`ProcessKeyEvent`, `FocusIn`, `SetCursorLocation`,
`SetSurroundingText`, `Reset`, `Destroy`) are synchronous with a
configurable timeout (`ime.ibus.call_timeout_ms`), so `ProcessKeyEvent`
synchronously returns whether the engine consumed the key. `poll()` drains the
queue without blocking on the UI thread.

## Public API

```cpp
#include <bamboo/ime/ImeService.hpp>
#include <bamboo/ime/ImeConfig.hpp>
#include <bamboo/ime/ImeText.hpp>

// En cualquier vista/componente con Ui&:
bamboo::ime::ImeService* ime = ui.ime();   // nullptr en hosts headless que no lo enchufan
```

### Configuration

```cpp
bamboo::ime::ImeConfig cfg;
std::string error;

// 1) defaults nombrados (bamboo::ime::defaults)
cfg = bamboo::ime::ImeConfig::defaults();

// 2) JSON: {"ime": { ... }} o el objeto ime directo, con validación estricta
bool ok = bamboo::ime::ImeConfig::from_file("ime.json", cfg, &error);
if (!ok) std::fprintf(stderr, "ime: %s\n", error.c_str());

// 3) entorno: BAMBOO_IME_CONFIG (si existe) + overrides BAMBOO_IME_*
ok = bamboo::ime::ImeConfig::load_from_env(cfg, &error);
```

JSON schema (unknown keys or invalid types/values fail with
a message):

| Key | Type | Default | What it does |
| --- | --- | --- | --- |
| `ime.enabled` | boolean | `true` | Master switch. `false` leaves normal typing unchanged and uses the `none` backend. |
| `ime.backend` | string (`[a-z][a-z0-9_]*`) | `"auto"` | Requested backend: `auto`, `ibus`, `xim`, `fake`, `none` (and `windows`/`macos` on their platform). An unknown or unavailable name falls back to `auto`/`none` with a log warning. |
| `ime.auto_order` | array of strings | `["ibus","xim","windows","macos","none"]` | Auto-detection order; `auto` cannot appear here. |
| `ime.max_surrounding_chars` | number | `4000` | Maximum size of surrounding text sent to the IME (0 = no limit). |
| `ime.ibus.address` | string | `""` | Explicit D-Bus address; empty = discover (`IBUS_ADDRESS`, `~/.config/ibus/bus/<machine-id>-unix-<display>`, session bus). |
| `ime.ibus.service_name` | string | `"org.freedesktop.IBus"` | D-Bus service name for IBus. |
| `ime.ibus.object_path` | string (starts with `/`) | `"/org/freedesktop/IBus"` | IBus root object path. |
| `ime.ibus.client_name` | string | `"BambooUI"` | `client_name` passed to `CreateInputContext`. |
| `ime.ibus.connect_timeout_ms` | number (1..10000) | `500` | Connection/context creation timeout. |
| `ime.ibus.call_timeout_ms` | number (1..10000) | `100` | Synchronous D-Bus call timeout. |
| `ime.preedit.visible` | boolean | `true` | Shows inline preedit; if `false`, composition is processed but not drawn. |
| `ime.preedit.underline` | boolean | `true` | Underlines composing text. |

Environment variables (applied in `apply_env()`; see also
[Environment variables](../reference/environment-variables.md)):

| Variable | Equivalent |
| --- | --- |
| `BAMBOO_IME_CONFIG` | Path to a JSON loaded before overrides. |
| `BAMBOO_IME` | `enabled` (`1/true/on/yes` vs `0/false/off/no`). |
| `BAMBOO_IME_BACKEND` | `backend`. |
| `BAMBOO_IME_AUTO_ORDER` | Comma-separated list for `auto_order`. |
| `BAMBOO_IME_IBUS_ADDRESS` | `ibus.address`. |
| `BAMBOO_IME_IBUS_SERVICE_NAME` / `BAMBOO_IME_IBUS_OBJECT_PATH` / `BAMBOO_IME_IBUS_CLIENT_NAME` | Equivalent fields of `ime.ibus`. |
| `BAMBOO_IME_IBUS_CONNECT_TIMEOUT_MS` / `BAMBOO_IME_IBUS_CALL_TIMEOUT_MS` | IBus timeouts. |
| `BAMBOO_IME_PREEDIT_VISIBLE` / `BAMBOO_IME_PREEDIT_UNDERLINE` | `ime.preedit` flags. |
| `BAMBOO_IME_MAX_SURROUNDING_CHARS` | `max_surrounding_chars`. |
| `BAMBOO_IME_TRACE` | Diagnostics: prints every received IBus signal at trace level (and call errors). |

CMake detects `gio-2.0` with `pkg-config` as an **optional** dependency
(`BAMBOO_IME_IBUS=ON` by default). If it is missing, everything else builds and the
`ibus` backend reports `available() == false` / a clear error in `start()`.

### Service and callbacks

```cpp
bamboo::ime::ImeService& svc = *ui.ime();  // o creado por el host
svc.set_on_event([](const bamboo::ime::ImeEvent& e) { /* telemetría */ });
svc.set_on_commit([](std::string_view text) { /* texto confirmado */ });
svc.set_on_preedit([](const bamboo::ime::ImePreedit& p) { /* composición */ });
svc.set_on_candidates([](const bamboo::ime::ImeCandidateList& c) {
    // c.visible, c.cursor, c.page_size, c.candidates[i].{text,label}
});
```

`ImeService` also exposes:

- `configure(cfg)`, `start(host)`, `stop()`, `started()`, `enabled()`.
- `backend()`, `backend_name()`, `backend_state()`, `capabilities()`,
  `fake_backend()` / `ibus_backend()` (typed accessors without RTTI across `.so`).
- `focus_client(id, ImeClientCallbacks)`, `blur_client()`, `has_client()`,
  `active_client()`.
- `set_cursor_rect(ImeRect)`, `set_candidate_rect(ImeRect)`,
  `set_surrounding_text(ImeSurroundingText)`, `cursor_rect()`,
  `candidate_rect()`, `surrounding_text()`.
- `process_key_event(ImeKeyEvent) -> ImeKeyResult`, `cancel_composition()`,
  `reset()`, `poll()`, `dispatch_event(ImeEvent)`.
- State: `composing()`, `has_preedit()`, `preedit()`, `preedit_for(id)`,
  `candidates()`, `candidate_list_visible()`.

`ImePreedit` uses **UTF-8 byte offsets** (`cursor`, `selection_start`,
`selection_end`) inside `text`. `ImeSurroundingText` also uses UTF-8
bytes for `cursor`/`anchor`; backends translate to characters when the
protocol asks for it (IBus). `DeleteSurroundingText(offset,
n_chars)` offsets are Unicode characters, as in IBus: negative `offset` means
before the caret.

### Keyboard rules during composition

`ImeService::process_key_event`:

1. No focused client, no started backend, or `enabled=false` → consumes
   nothing.
2. With active preedit and `Escape` (press) → cancels composition
   (`backend->reset()`), clears preedit, and consumes the key; the field does
   not lose focus.
3. Sends the key to the backend (`ProcessKeyEvent` in IBus). If it consumes it,
   returns `handled=true, suppress_text=true`: the raw GLFW character is not
   inserted, global shortcuts and editor shortcuts do not run.
4. If it does not consume it and there is composition:
   - a printable key is discarded (never inserted raw while
     composing);
   - `Backspace`, `Delete`, arrows, `Home/End`, `PageUp/Down`, `Enter`, and
     `Tab` cancel composition and are returned **unhandled** so
     the editor can apply them;
   - any other key is consumed to avoid leaking shortcuts during
     composition.
5. No composition and no backend capture → returns unhandled and the
   host follows its normal path.

In `App::run`, IME routing happens before global keyboard hooks,
focusable surfaces, and editing handling, right after
F12/hot-reload/autoscroll. The `glfwSetCharCallback` callback ignores
raw characters while `composing()`.

## BamboUI integration

### Editable fields (`input`, `multilineinput`)

`AppState` (`src/core/app.cpp`) keeps an
`ime::ImeEditableState` per field (text, caret, selection, overwrite,
undo/redo history, preedit). When focusing an editable with `ime_enabled`:

- `ImeService::focus_client(field_key, callbacks)` does `FocusIn`,
  sends `set_surrounding_text` and `set_cursor_rect`, and registers callbacks.
- `on_preedit` stores preedit in the field and copies it to the node with
  `ime_editable_apply_node`; `sync_editable` rewrites it after every rebuild
  into `NodeImeState` (`node.ime_state`). The renderer (`src/render/renderer.cpp`)
  composes `text_before + preedit + text_after`, paints preedit with
  `theme.ime_preedit`, background `theme.ime_preedit_background`, underline
  `theme.ime_preedit_underline`, and preedit selection
  `theme.ime_preedit_selection`, and places the caret at `preedit.cursor`.
- `on_commit` calls `ime_editable_commit`: respects active selection,
  replaces the next codepoint in overwrite mode (`Insert` toggles it),
  converts `\n`/`\t` to a space in single-line fields, preserves line breaks in
  multiline, records undo with coalescing token `"ime"`, and notifies with
  `on_text_change`. `Ctrl+Z`/`Ctrl+Shift+Z`/`Ctrl+Y` also undo/redo
  IME commits (and normal typing, which coalesces with token `"type"`/`"erase"`).
- `on_delete_surrounding` deletes `n_chars` characters at `offset_chars` from the
  caret with `ime_editable_delete_surrounding`.
- On field change or focus loss (`blur_editing`, `clear_surface_focus`,
  `Escape` without composition, window focus change), the service performs
  `Reset`/`FocusOut`, clears preedit, and unfocused fields clear it on
  the next rebuild. On resize/caret motion/scroll, `SetCursorLocation` and
  `SetSurroundingText` are recalculated.

The `ime_enabled` prop (boolean, default `true`) exists in `input`,
`multilineinput`, `code_editor`, and `terminal`; `false` leaves the field/surface
without an IME client and normal typing untouched. There is also
`Element::ime_enabled(bool)`.

### `code_editor`

The editor root is a focusable surface with:
`on_ime_commit`, `on_ime_delete_surrounding`, `on_ime_reset`,
`on_ime_cursor_rect`, and `on_ime_surrounding_text`. Commit replaces the
selection with `EditRecord` + `UndoStack` (the `UndoStack` already coalesces consecutive
insertions), `delete_surrounding` deletes by character offsets with undo, and
context providers feed `SetCursorLocation`/`SetSurroundingText`.
Preedit is drawn on the caret line by inserting a run with
`Theme::ime_preedit`, underline, and `Theme::ime_preedit_background` background in
`components/code_editor/ui/viewport/viewport.cpp`; the caret moves to the
preedit cursor. Normal keyboard handling (`on_key`/`on_char`) is unchanged when there is
no composition.

### `terminal`

`terminal` accepts IME commits (decodes UTF-8 and delivers it to libvterm as
typed text) and exposes `ime_enabled`. It does not draw inline preedit or support
`delete_surrounding` (returns `false`): it is commit-only integration, declared
as such in the limits matrix.

### Custom surfaces

Any focusable component can use the `Element` mutators:

```cpp
Element surface = div().key("mi_campo").focusable().ime_enabled(true);
surface.on_ime_commit([](std::string_view utf8) { /* insertar texto */ });
surface.on_ime_delete_surrounding([](int offset, int n) -> bool {
    return borrar_alrededor(offset, n);
});
surface.on_ime_reset([] { /* cancelar estado local */ });
surface.on_ime_cursor_rect([](float& x, float& y, float& w, float& h) -> bool {
    x = ...; y = ...; w = 1.0f; h = 18.0f; return true;
});
surface.on_ime_surrounding_text([](std::string& text, uint32_t& cursor,
                                   uint32_t& anchor) -> bool {
    text = ...; cursor = ...; anchor = ...; return true;
});
```

To paint preedit outside the standard editables, the component can
read `ui.ime()->preedit_for(key)` in its build (as `code_editor` does) or
write the node with `Element::ime_preedit(text, cursor, underline)` /
`clear_ime_preedit()` and the `NodeImeState` fields (`node.ime_state`).

## Theme: composition styles

No literal colors in preedit; `Theme` adds:

| Token | Use |
| --- | --- |
| `ime_preedit` | Composing text color and preedit caret. |
| `ime_preedit_underline` | Composition underline color. |
| `ime_preedit_background` | Soft background of the composing span (also `code_editor` run). |
| `ime_preedit_selection` | Background of the preedit's internal selection. |
| `ime_candidate_background` / `ime_candidate_text` / `ime_candidate_selected` | Candidate palette exposed by the service (`candidates()`/`on_candidates` list; the core does not yet paint a candidate window). |

Default values in `Theme::dark()`/`Theme::light()` derive from
`primary`/`fg`/`surface_alt`; a custom theme can override them with
`Theme::set()`.

## Backends: contract, registry, and real status

### `ImeBackend` contract

```cpp
class ImeBackend {
public:
    virtual std::string_view name() const = 0;
    virtual bool available() const = 0;
    virtual bool start(const ImeConfig&, const ImeHostContext&, std::string* error) = 0;
    virtual void stop() = 0;
    virtual bool started() const = 0;
    virtual ImeBackendState state() const = 0;
    virtual ImeCapabilities capabilities() const = 0;
    virtual void focus_in() = 0;
    virtual void focus_out() = 0;
    virtual void reset() = 0;
    virtual bool process_key_event(const ImeKeyEvent&) = 0; // true = consumida
    virtual void set_cursor_rect(const ImeRect&) = 0;
    virtual void set_surrounding_text(const ImeSurroundingText&) = 0;
    virtual void set_capabilities(const ImeCapabilities&) = 0;
    virtual void poll(std::vector<ImeEvent>& out) = 0; // no bloqueante
    virtual void set_wake_callback(WakeCallback) {}
};
```

`ImeBackendRegistry::resolve(config, &error, &used_fallback)`:
- `backend == "auto"`: tries `auto_order` in order and returns the first
  available one; if none, `none`.
- Unknown or unavailable explicit backend: fills `error`, sets
  `used_fallback=true`, logs `BAMBOO_WARN`, and falls back to `auto` (excluding the
  one that failed if `start()` fails) or `none`.
- `none` is always available and does nothing; `fake` is always available
  and deterministic.

### Support matrix and honest status

| Backend | Platform | Status | Tested on this host |
| --- | --- | --- | --- |
| `ibus` | Linux/X11 (IBus private D-Bus, `gio-2.0`) | Real implementation: `CreateInputContext`, `SetCapabilities`, `FocusIn/Out`, `Reset`, `SetCursorLocation`, `SetSurroundingText` (serialized `IBusText` variant), `ProcessKeyEvent`, signals `CommitText`, `UpdatePreeditText`/`UpdatePreeditTextWithMode`, `ShowPreeditText`, `HidePreeditText`, `DeleteSurroundingText`, `ForwardKeyEvent`, `UpdateLookupTable`/`HideLookupTable`, `Destroy`. | **Yes** (connection, real `InputContext` creation, focus in/out, cursor, surrounding, key, reset, destroy without crashes). The host has IBus 1.5.29 with XKB engine `xkb:us::eng` and `ibus-engine-simple`, **without a composition engine** installed: real `CommitText`/`UpdatePreeditText` from an engine could not be observed; their decoding and the state machine are covered by the `fake` backend. It was found that IBus 1.5.29 crashes if `SetSurroundingText` receives a plain string with a focused context; the backend sends the correct serialized `IBusText`. |
| `xim` | Linux/X11 | Prepared: opens IM/IC with `XOpenIM`/`XCreateIC` through `dlopen` of libX11, focus, and `filter_x11_event(XEvent*)`/`lookup_utf8(XKeyEvent*)` hooks. **Not enabled in `auto`** unless `BAMBOO_IME_XIM_FORCE=1` and `DISPLAY`: GLFW owns the X11 event loop and does not expose `XEvent` before translating them, so `XFilterEvent` cannot be interleaved without patching/forking GLFW; `process_key_event` returns `false`. | Compiled; not tested against a real XIM server (there is no filter integration with GLFW). |
| `windows` | Windows | Real IMM32 structure (`ImmAssociateContextEx`, `ImmGetContext`, `ImmSetCompositionWindow`, `ImmSetCandidateWindow`, `ImmNotifyIME` cancellation); the app's WndProc must translate `WM_IME_*` into events/commit (GLFW does not expose them). | **Not tested on this Linux host**; file added to CMake only on `WIN32`. |
| `macos` | macOS | `NSTextInputClient` structure: attaches the host's `NSView` to `NSTextInputContext` and exposes `push_commit`/`push_preedit` so the view can implement `setMarkedText:`/`insertText:` and forward `interpretKeyEvents:`. | **Not tested on this Linux host**; `src/ime/macos_backend.mm` is only compiled on Apple. |
| `fake` | Any | Full implementation for tests/headless demos: preedit injection (with cursor/selection), commit, delete_surrounding, forward_key, reset, candidates; records keys, focus, rect, surrounding; controls key responses. | **Yes**, covered by `bamboo_ime_tests`. |
| `none` | Any | No-op; used with `enabled=false` or as a fallback. | **Yes** in tests. |

### Writing a new backend

1. Implement `ImeBackend` in `src/ime/<name>_backend.cpp` (and its public
   header if the host needs typed access).
2. If it needs its own thread, it should only enqueue events in a mutex queue,
   call `wake` on enqueue, and drain in `poll()`.
3. Register the factory in `ImeBackendRegistry::register_backend("name",
   [](const ImeConfig&) { ... })` (built-ins are registered in
   `src/ime/backend_registry.cpp`); add it to `auto_order` via config if
   you want auto-detection. The core, `ImeService`, and components are not
   touched.
4. Add tests with `FakeImeBackend` or a D-Bus test server.

## Tests

`tests/ime_test.cpp` → target `bamboo_ime_tests` (ctest `ime`):

- JSON parsing/validation, named defaults, environment overrides, unknown keys, and ranges;
- backend registry, `auto`, unknown, and fallback to `none`; `enabled=false`
  does not change key handling;
- `fake` backend contract: focus in/out, cursor rect, surrounding text,
  preedit with cursor/selection, candidates, commit, delete_surrounding,
  forward_key, reset;
- state machine: Escape cancels and is consumed, unhandled printable is
  discarded during composition, unhandled navigation/backspace cancel and
  pass to the editor, field change resets and refocuses, blur clears;
- text helpers: UTF-8 byte/character, commit with selection/overwrite/
  multiline, undo/redo and coalescing, delete_surrounding with positive/negative
  offsets, surrounding with truncation;
- real headless integration with `input`/`multilineinput` (`ime_enabled` props,
  preedit in `NodeImeState`/tree, commit/undo/redo/selection/
  overwrite shared with `AppState`) and with `code_editor` (inline preedit run
  in the tree with theme color/underline, commit/undo/redo, selection,
  delete_surrounding, normal `on_char`, cursor rect, and surrounding);
- real IBus smoke test: if the bus and build are available, creates a context,
  does focus in, cursor, surrounding, key, focus out, and stop; otherwise prints
  documented `SKIP`.

```bash
cmake --build build -j2
ctest --test-dir build --output-on-failure
./build/bamboo_ime_tests
```

## Known limits

- **IBus without a composition engine on this host**: the real `CommitText`/preedit
  signal path could not be triggered with an installed engine; it is
  covered by the implemented decoding + `fake` backend in tests.
- **Candidates**: `UpdateLookupTable` is parsed into `ImeCandidateList` and
  exposed via `candidates()`/`on_candidates()`, but BamboUI does not paint its own
  candidate window; `candidate_rect` is in the contract so the app can place it.
- **XIM**: prepared module but not hooked into GLFW's loop; not used in
  `auto` without `BAMBOO_IME_XIM_FORCE`.
- **Windows/macOS**: prepared implementation not compiled/tested on this
  Linux host; they require the host's WndProc/`NSTextInputClient` to translate
  native composition.
- **`terminal`**: commit only; no inline preedit or delete_surrounding.
- **Preedit in single-line `input`**: the renderer draws inline preedit on
  the line, but the node's intrinsic width and horizontal scroll are measured
  on committed text; very long compositions may be clipped at the viewport
  edge until commit. In `code_editor` preedit participates in the painted line.
- **IBus `SetCursorLocation`**: approximate screen coordinates are sent
  (window origin + scaled logical rect); sufficient for panels/candidates
  on X11, not intended to match GTK exactly.

## Next steps

- [Events and input](events.md) — keyboard order, focus, and surfaces.
- [Text](text.md) — text node, runs, and measurement.
- [State](state.md) — `Ui::state()` and state that survives rebuilds.
- [Environment variables](../reference/environment-variables.md) — complete
  table of `BAMBOO_IME*`.
