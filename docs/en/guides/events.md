---
title: "Events and input"
group: guides
order: 50
summary: "How the user gets in: clicks, hover, per-node cursor control, drag, editable text, Enter/Escape, core shortcuts, focus, and clipboard. Everything attaches to the Element and writes before the next build."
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

> 🌐 [Leer en español](../../es/guides/events.md)

# Events and input

Events attach to the node with fluent `Element` methods and fire on the UI
thread. The rule that orders everything else: **a callback runs before the next build**, so inside it you can safely write state and the view will see it when rebuilding.

## Click and hover

```cpp
Element save = ui.components().create("button", ui, Props{}.set("value", "Guardar"));
save.on_click([&ui] { ui.state().set_bool("saved", true); });

// Botón derecho: recibe la posición local del press (x, y).
zone.on_right_click([&ui](float x, float y) {
    ui.state().set_float("menu_x", x);
    ui.state().set_float("menu_y", y);
    ui.state().set_bool("menu_open", true);
});

// Press fuera de este subárbol: cómo se cierra un menú o un popover.
panel.on_click_outside([&ui] {
    ui.state().set_bool("menu_open", false);
    ui.request_repaint();
});

target.on_hover_enter([&ui] { ui.state().set_bool("over", true); });
target.on_hover_leave([&ui] { ui.state().set_bool("over", false); });
```

`on_click_outside` does not consume the press: the press keeps reaching
whatever is under the pointer. That is why a menu can close and open something else
with the same click.

For visual hover you do not need a callback: components with hover style
(button, menu rows) apply their `hover_style` by themselves. Hover-enter/leave
callbacks are for when hover must change *state*.

### Middle button

On any scroll viewport, the middle button enables autoscroll:
moving the pointer away from the anchor scrolls up or down at proportional speed; another middle
click, `Esc`, the wheel, or losing focus stops it. Details and limits in
[Scroll](scroll.md#middle-button-autoscroll).

### Hover semantics: one target, the deepest

There is no CSS-style ancestor hover. Hit-testing (`hoverable_recursive` in
`src/input/input.cpp`) returns **a single node**: the deepest hoverable
under the pointer (the one declaring `hover_style`, `on_hover_enter/leave`, or
motion-on-hover). Practical consequences:

- A **card's `hover_style` and callbacks do not fire when the
  pointer is over a hoverable row inside it** — only the row fires. The card does get hover when the pointer is over its own
  surface (outside any hoverable descendant).
- An editable under the pointer captures the target even if it declares no hover
  (so nothing painted underneath lights up through a field).
- The paint change is **instantaneous**: on entering, the host snaps the blend
  to the target at once (snap in `begin_hover_transition`); there is no
  time interpolation of hover in `App::run`.

The only exception that walks ancestors is **motion/lift**: motion-on-hover
evaluation walks up parents in both directions, so a lift on an ancestor activates with
the pointer over a descendant, and a lift on a child activates with the pointer over its
ancestor. If you need "row hover lights up the card", model the whole card as a lift/motion
target, not as ancestor `hover_style`.

## Pointer cursor

The host picks the cursor based on what is under the pointer: hand over
clickable things and links, I-beam over selectable text, editable fields, and
focusable surfaces, resize arrows over grips and splitters, and the normal arrow
elsewhere. Each node can change that choice for **its entire subtree**
(`include/bamboo/ui/cursor.hpp`):

| Call | Effect |
| --- | --- |
| `cursor(Cursor::Hand)` | Forces a shape. The nearest ancestor that forces one wins. `Cursor::Auto` returns the choice to the host. |
| `disable_cursor(Cursor::IBeam)` | Forbids a shape: where the host would put it, the arrow is shown instead. |
| `disable_cursors({Cursor::IBeam, Cursor::Hand})` | Forbids several at once (`CursorSet`). |
| `disable_all_cursors()` | Forbids all shapes: the pointer is hidden over the subtree. |

Shapes: `Arrow`, `Hand`, `IBeam`, `ResizeH`, `ResizeV`, `ResizeNWSE`,
`ResizeNESW`, `Crosshair`, and `Hidden` (hides the pointer).

Resolution rules (`input::resolve_cursor`, over the deepest node under the
pointer):

1. The nearest ancestor with a forced shape replaces the host choice.
2. Forbidden shapes **accumulate** downward: what an ancestor forbids applies
   to all its descendants, and also applies to a forced shape.
3. A forbidden shape falls back to the arrow; if the arrow is also forbidden,
   the pointer is hidden.

```cpp
// Un párrafo que no muestra el I-beam (y no deja seleccionar).
Element note = text("Solo lectura").text_selectable(false).disable_cursor(Cursor::IBeam);

// Una tarjeta clicable entera con mano, aunque tenga texto dentro.
card.cursor(Cursor::Hand);

// Un lienzo propio que dibuja su cursor: ocultar el del sistema.
canvas.disable_all_cursors();   // o canvas.cursor(Cursor::Hidden)

// Una barra lateral sin manos ni I-beams, solo la flecha.
sidebar.disable_cursors({Cursor::Hand, Cursor::IBeam});
```

`text_selectable(false)` still controls **selection**; the cursor is
independent. Resize borders of a window without a native titlebar and the devtools
picker keep their cursor: they belong to the host, not the tree.

## Modifiers in pointer gestures

`Ui::held_modifiers()` returns the `KeyMod` bitmask of modifiers currently held
(Shift/Control/Alt/Super). It is for gestures that are not keys: a `Ctrl+click` on a list
or an additive drag. The modifier-to-action map still belongs to the host (for example the
app's keybinding system), not the component:

```cpp
ui.add_global_key_handler([&ui](const GlobalKeyEvent&) { /* atajos */ });

// Dentro de on_click / on_pointer_*:
const int held = ui.held_modifiers();
const bool additive = (held & int(KeyMod::Control)) != 0;
```

On a `focusable()` surface, a press on an ancestor with
`on_pointer_down` is observed without capturing the click; only the focusable node
that is also the deepest surface captures the pointer until release.
That lets you distinguish "click on a row" from "drag in empty area"
with both handlers in the same tree.
## Dragging a control

`on_drag` gives a normalized coordinate (0..1) over the node; it is
what a slider uses. `on_drag_xy` gives 2D (x, y) for surfaces
like the color picker square. The initial press also arrives this way, so a 2D pad can jump to the pressed point.

```cpp
pad.on_drag_xy([&ui](float nx, float ny) {
    ui.state().set_float("pad_x", nx);
    ui.state().set_float("pad_y", ny);
});
```

Dragging *items between containers* (not a continuous value) is another system:
see [Drag and drop](drag-and-drop.md).

## Links in text

A `TextRun` with `link = true` becomes a hit box after layout
(`LinkRegion`, with its owning node). Clicks resolve from inside out:

1. `Element::on_link` of the nearest text node that has one.
2. Its ancestors, up to the root.
3. If nobody consumes it, `platform::open_url(href)`.

```cpp
doc.on_link([](std::string_view href) {
    if (href.starts_with("wiki:")) { open_note(href.substr(5)); return true; }
    return false;   // el resto lo abre el sistema
});
```

The [markdown](../components/markdown.md) component uses it for its wiki links,
tags, anchors, and footnotes.

## Editable text

An editable node (`editable()`, or the `input` / `multilineinput` /
`code_editor` components) keeps its buffer in the host.
Three callbacks cover almost everything:

```cpp
Element field = ui.components().create(
    "input", ui, Props{}.set("name", "search").set("placeholder", "Buscar…"));
field.on_text_change([&ui](const std::string& value) {
    ui.state().set_string("search", value);   // filtrar con el valor fresco
});
field.on_enter([&ui] { submit(ui); });        // Enter consume, no inserta salto
field.on_escape([&ui] { ui.state().set_string("search", ""); });
```

- `on_text_change` receives the complete updated UTF-8 buffer. If the
  field is a composite component (`input`, `multilineinput`), the event
  bubbles from the internal editable node to the `Element` the builder returns,
  so attaching it to that `Element` works the same way.
- `on_enter` runs when Enter is pressed with focus on this node or a
  descendant (a field's editor, for example).
- `on_escape` runs on Escape with focus here. Escape is an ordinary key: the
  core does not close the window on Escape; the app decides what it means.

## Editing shortcuts

The core handles four shortcuts (`Shortcut` in
`include/bamboo/core/shortcuts.hpp`): select all, copy, cut, and
paste. They can be disabled at two layers, and both must allow them:

```cpp
shortcuts::set_enabled(Shortcut::Paste, false);       // global, toda la app
field.disable_shortcut(Shortcut::SelectAll);          // solo este nodo
field.shortcuts_enabled(false);                       // los cuatro, en este nodo
```

Field components expose the same policy as props
(`enable_select_all`, `enable_copy`, `enable_cut`,
`enable_paste`).

For **application** shortcuts (Ctrl+S, open a palette, layout toggles) the
core exposes a global keyboard hook in the capture phase:
[Global shortcuts](global-shortcuts.md).

## Focus, selection, and clipboard via Ui

`Ui` (`include/bamboo/core/app.hpp`) is also the gateway to the host's text
actions, the same ones shortcuts trigger:

```cpp
ui.focus_edit("composer_key");       // enfoca el editable con esa clave
ui.request_focus("editor_key");      // enfoca una superficie focusable (Element::focusable)
bool foc = ui.surface_focused("editor_key"); // ¿tiene el foco esa superficie?
std::string clip = ui.get_clipboard_text();  // texto actual del portapapeles (fuente de paste)
auto picked = ui.pick_file("Imagen", "*.png"); // diálogo nativo; nullopt = cancelado/sin toolkit
std::string sel = ui.selected_text(); // selección del editable activo (o vacío)
bool can_cut = ui.can_cut_text();    // habilita filas de menú contextual
bool caret = ui.caret_visible();     // fase del caret (para caret propio)
ui.cut_text(); ui.copy_text(); ui.paste_text();
ui.set_clipboard_text(ruta);         // texto arbitrario al portapapeles del sistema
```

`ui.caret_visible()` toggles every 500 ms while an editable or a focusable
surface has focus. Components drawing their own cursor use that value; they
do not need their own timer.

Focusable surfaces (`Element::focusable()` + `on_key`/`on_char`/`on_pointer_*`, see the `Element` reference) receive keyboard before host fields; `request_focus`/`surface_focused` are their gateway from `Ui`.

An editor context menu is built with these three questions
`can_cut/copy/paste` to enable its rows, and each row calls the same-named
action: menu and keyboard never diverge.

## IME input during the keyboard

`App::run` starts the `bamboo::ime::ImeService` (`Ui::ime()` exposes it);
configuration comes from `BAMBOO_IME_CONFIG`/`BAMBOO_IME*` (see
[IME input](input-ime.md) and [Environment variables](../reference/environment-variables.md)).
When an editable field or a focusable surface with `ime_enabled` has
focus:

- Keys pass first through `ImeService::process_key_event`, **before**
  global keyboard hooks, surfaces, and the editor. If the IME backend
  consumes the key, the raw GLFW character is discarded and no shortcuts
  fire.
- During composition (`composing()`), `Escape` cancels and is consumed without
  removing focus; a printable character the engine does not handle is discarded;
  `Backspace`/arrows/`Home`/`End`/`Enter`/`Tab` that the engine does not consume
  cancel composition and continue their normal path to the editor.
- On commit (`CommitText`), text enters through the field or
  surface callback (`on_ime_commit`), not through `glfwSetCharCallback`.
- On field change, blur, window focus loss/gain, or cancel,
  the service performs `Reset`/`FocusOut`, clears preedit, and updates
  `set_surrounding_text`/`set_cursor_rect`.

Editable components expose `ime_enabled` (boolean prop and
`Element::ime_enabled(bool)`); `false` leaves the normal path untouched. Custom
surfaces use `on_ime_commit`, `on_ime_delete_surrounding`,
`on_ime_reset`, `on_ime_cursor_rect`, `on_ime_surrounding_text`, and
`Element::ime_preedit()`/`clear_ime_preedit()` (see
[Element API](../reference/element-api.md)). App callbacks are
`ui.ime()->set_on_event/set_on_commit/set_on_preedit/set_on_candidates` and the
state query `composing()`, `preedit()`, `preedit_for()`, `candidates()`.

## Timers

`Ui::schedule_after(seconds, callback)` runs a callback on the UI thread
after some seconds and returns an id cancelable with
`cancel_scheduled(id)`. It is the mechanism behind a tooltip's delay
(`delay` default 0.4 s) and works for any "show this for a
while" without building your own loop.

## Requesting a repaint

`ui.request_repaint()` marks the window for the next frame. You
need it when you change something the host cannot see on its own (hover, a
value that only exists in your model); if you write to `State`, repaint
is already included.

## Raw core types

For embedded hosts that drive their own input, the core exposes
`PointerEvent` / `KeyEvent`
(`include/bamboo/core/events.hpp`): pointer action/button with
position and delta, modifiers, and key with codepoint. And a utility method
for windowless hosts:

```cpp
// En modo offscreen (ver Embebido) estos tres alimentan el gesto:
embedded->set_pointer(x, y);
embedded->set_mouse_down(true);
embedded->set_wheel(delta);
```

## Next steps

- [Scroll](scroll.md) — the continuous gesture that does not pay for layout.
- [Drag and drop](drag-and-drop.md) — moving items, not values.
