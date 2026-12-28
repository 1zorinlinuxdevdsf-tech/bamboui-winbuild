---
title: "Global shortcuts"
group: guides
order: 51
summary: "Window-level keyboard hook: capture-phase handlers, focus context, text suppression, and how to build a keymap, command palette, or shortcut recorder on top. BamboUI provides the platform; the command system belongs to the app."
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

> 🌐 [Leer en español](../../es/guides/global-shortcuts.md)

# Global shortcuts

BamboUI does **not** ship a keymap or command registry. It provides the
window-level keyboard hook and lets the host build its shortcut system
on top. The contract lives in `include/bamboo/core/keyboard.hpp` and is registered
from `Ui` (`include/bamboo/core/app.hpp`).

The difference from `Element::on_key`:

- `on_key` belongs to a **focusable surface** (`Element::focusable()`): the
  component mounting it receives the key only when it has focus and decides
  what to do with it. That is what the code editor and terminal use.
- A **global handler** always runs, no matter what has focus, in the
  capture phase. It is where an app implements `Ctrl+S`,
  `Ctrl+Shift+P`, or any application-level command.

## Types

```cpp
namespace bamboo {

enum class KeyMod : int {
    Shift = 1 << 0, Control = 1 << 1, Alt = 1 << 2, Super = 1 << 3,
};

enum class KeyAction : int { Press = 1, Repeat = 3 };

struct GlobalKeyEvent {
    int key = 0;        // GLFW_KEY_* (la cabecera no incluye GLFW)
    int scancode = 0;
    int action = int(KeyAction::Press);
    int mods = 0;       // máscara de KeyMod
    bool pressed() const; bool repeat() const;
    bool shift() const; bool ctrl() const; bool alt() const; bool super() const;
};

struct KeyResult {
    bool handled = false;        // no llega a superficies, campos ni al core
    bool suppress_text = false;  // descarta el char que produce esta tecla
};

using GlobalKeyHandler = std::function<KeyResult(const GlobalKeyEvent&)>;
using GlobalKeyHandlerId = uint64_t;

} // namespace bamboo
```

`suppress_text` only makes sense when `handled` is `true`. It is what a
shortcut recorder needs: if you consume a printable key to record it, the
character must not end up inside a field.

## Registration from `Ui`

```cpp
GlobalKeyHandlerId add_global_key_handler(GlobalKeyHandler handler);
void remove_global_key_handler(GlobalKeyHandlerId id);

// Contexto para decidir si un binding aplica:
std::string_view focused_surface_key() const; // clave de la superficie enfocada
bool text_input_focused() const;              // ¿hay un campo editable enfocado?
bool caret_visible() const;                   // fase del caret (para caret propio)
```

Handlers run **in registration order** (by ascending id). The first one
returning `handled = true` consumes the event for the rest. The id returned
by `add_global_key_handler` is used to remove it.

## Example: save with Ctrl+S

```cpp
#include <bamboo/bamboo.hpp>
#include <bamboo/core/keyboard.hpp>
#include <GLFW/glfw3.h>

using namespace bamboo;

Element view(Ui& ui) {
    static GlobalKeyHandlerId save_handler = 0;
    if (save_handler == 0) {
        save_handler = ui.add_global_key_handler([&ui](const GlobalKeyEvent& e) {
            if (e.repeat()) return KeyResult{}; // mantener pulsado no guarda N veces
            if (e.ctrl() && e.key == GLFW_KEY_S) {
                ui.state().set_int("saves", ui.state().get_int("saves", 0) + 1);
                ui.request_repaint();
                return KeyResult{true, false};
            }
            return KeyResult{};
        });
    }
    return div().size_full().child(text("Ctrl+S incrementa el contador"));
}
```

The handler runs before the editor, search field, or core shortcut in play.
If it returns `handled = true`, the editor never sees `Ctrl+S`
and does not insert an `s`.

## Example: record a combination

```cpp
bool recording = false;
std::string binding;

// El host decide cómo nombrar el combo; esto es solo un ejemplo mínimo.
auto combo_from = [](const GlobalKeyEvent& e) {
    std::string combo;
    if (e.ctrl()) combo += "ctrl+";
    if (e.alt()) combo += "alt+";
    if (e.shift()) combo += "shift+";
    if (e.super()) combo += "super+";
    combo += std::to_string(e.key);
    return combo;
};

ui.add_global_key_handler([&ui, &recording, &binding, &combo_from](const GlobalKeyEvent& e) {
    if (!recording) return KeyResult{};
    if (e.key == GLFW_KEY_ESCAPE) {
        recording = false;
        return KeyResult{true, false};
    }
    if (e.key == GLFW_KEY_BACKSPACE || e.key == GLFW_KEY_DELETE) {
        binding.clear();
        recording = false;
        return KeyResult{true, false};
    }
    if (e.key == GLFW_KEY_LEFT_CONTROL || e.key == GLFW_KEY_RIGHT_CONTROL ||
        e.key == GLFW_KEY_LEFT_SHIFT || e.key == GLFW_KEY_RIGHT_SHIFT ||
        e.key == GLFW_KEY_LEFT_ALT || e.key == GLFW_KEY_RIGHT_ALT ||
        e.key == GLFW_KEY_LEFT_SUPER || e.key == GLFW_KEY_RIGHT_SUPER) {
        return KeyResult{true, false}; // esperar una tecla real
    }
    binding = combo_from(e);
    recording = false;
    // La tecla grabada no debe escribir nada en el campo que tenía el foco.
    return KeyResult{true, true};
});
```

## Dispatch order

```
PRESS / REPEAT
  ├─ teclas de sistema del host (devtools, hot-reload, autoscroll)
  ├─ handlers globales (en orden de registro)
  │    └─ handled → fin
  ├─ superficie enfocada (Element::focusable + on_key)
  ├─ campos de texto editables
  ├─ atajos del core (SelectAll / Copy / Cut / Paste)
  └─ (Escape does not close the window; apps handle it via on_escape / global key handlers)
```

Order matters: if the global handler does not consume the key, the rest of the flow
continues as before. A handler that only wants to observe can return
`KeyResult{}` and let the event pass.

## What the app must implement

BamboUI does not parse combos or store keymaps. On top of the hook, the host decides:

- combo representation (`ctrl+shift+p`, `mod+s`), **chords**
  (`ctrl+k ctrl+s`), and priorities between actions;
- persistence of bindings and presets;
- context (`focused_surface_key`, `text_input_focused`) so as not to steal
  typing in fields;
- key capture for Settings → Shortcuts, using `suppress_text`;
- the command palette or shortcut panel UI.

## Surfaces with their own caret

A focusable surface that draws its own cursor (code editor,
terminal) must read `ui.caret_visible()` when building the caret node. The
host toggles the phase every 500 ms and re-arms the timer on keypress or focus change; the component does not need a private timer. Example:

```cpp
if (focused && ui.caret_visible()) {
    row.child(div().w(px(2.0f)).h(px(line_height)).bg(theme.fg));
}
```

## Lifecycle and threading

- Everything runs on the UI thread, inside the host keyboard callback.
- The handler can write `Ui::state()`, request repaint, and register/remove
  handlers; it must not destroy the window or the current tree.
- `remove_global_key_handler` is safe from inside the handler itself.
- For multiple windows, each `Ui` has its own set of handlers.

## Reference files

- `include/bamboo/core/keyboard.hpp`: types and contract.
- `include/bamboo/core/app.hpp`: `Ui::add_global_key_handler`,
  `focused_surface_key`, `text_input_focused`, `caret_visible`.
- `src/core/app.cpp`: `glfwSetKeyCallback` (dispatch) and
  `glfwSetCharCallback` (text suppression).
- `include/bamboo/ui/element.hpp`: `focusable`, `on_key`, and `on_char` for
  surfaces that consume keyboard themselves.
