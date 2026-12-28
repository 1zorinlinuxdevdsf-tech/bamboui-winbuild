---
title: "Atajos globales"
group: guides
order: 51
summary: "Hook de teclado a nivel ventana: handlers en fase de captura, contexto de foco, supresión de texto y cómo construir encima un keymap, un command palette o un grabador de atajos. BamboUI aporta la plataforma; el sistema de comandos es de la app."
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

> 🌐 [Read in English](../../en/guides/global-shortcuts.md)

# Atajos globales

BamboUI **no** trae un keymap ni un registro de comandos. Trae el enganche de
teclado a nivel ventana y deja que el host construya su sistema de shortcuts
encima. El contrato vive en `include/bamboo/core/keyboard.hpp` y se registra
desde `Ui` (`include/bamboo/core/app.hpp`).

La diferencia con `Element::on_key`:

- `on_key` es de una **superficie enfocable** (`Element::focusable()`): el
  componente que la monta recibe la tecla solo cuando tiene el foco y decide
  qué hacer con ella. Es lo que usan el editor de código y la terminal.
- Un **handler global** corre siempre, sin importar qué tenga el foco, en la
  fase de captura. Es el punto donde una app implementa `Ctrl+S`,
  `Ctrl+Shift+P` o cualquier comando de nivel aplicación.

## Tipos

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

`suppress_text` solo tiene sentido cuando `handled` es `true`. Es lo que
necesita un grabador de atajos: si consumes una tecla imprimible para
grabarla, el carácter no debe acabar dentro de un campo.

## Registro desde `Ui`

```cpp
GlobalKeyHandlerId add_global_key_handler(GlobalKeyHandler handler);
void remove_global_key_handler(GlobalKeyHandlerId id);

// Contexto para decidir si un binding aplica:
std::string_view focused_surface_key() const; // clave de la superficie enfocada
bool text_input_focused() const;              // ¿hay un campo editable enfocado?
bool caret_visible() const;                   // fase del caret (para caret propio)
```

Los handlers corren **en orden de registro** (por id ascendente). El primero
que devuelve `handled = true` consume el evento para el resto. El id devuelto
por `add_global_key_handler` se usa para quitarlo.

## Ejemplo: guardar con Ctrl+S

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

El handler corre antes que el editor, el campo de búsqueda o el atajo del core
que corresponda. Si devuelve `handled = true`, el editor nunca ve el `Ctrl+S`
y no inserta una `s`.

## Ejemplo: grabar una combinación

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

## Orden de despacho

```
PRESS / REPEAT
  ├─ teclas de sistema del host (devtools, hot-reload, autoscroll)
  ├─ handlers globales (en orden de registro)
  │    └─ handled → fin
  ├─ superficie enfocada (Element::focusable + on_key)
  ├─ campos de texto editables
  ├─ atajos del core (SelectAll / Copy / Cut / Paste)
  └─ (Escape no cierra la ventana; la app lo maneja con on_escape / handlers globales)
```

El orden importa: si el handler global no consume la tecla, el resto del flujo
sigue igual que antes. Un handler que solo quiere observar puede devolver
`KeyResult{}` y dejar pasar el evento.

## Qué debe implementar la app

BamboUI no parsea combos ni guarda keymaps. Encima del hook, el host decide:

- representación de combos (`ctrl+shift+p`, `mod+s`), **chords**
  (`ctrl+k ctrl+s`) y prioridades entre acciones;
- persistencia de bindings y presets;
- contexto (`focused_surface_key`, `text_input_focused`) para no robar
  escritura en campos;
- captura de teclas para Ajustes → Atajos, usando `suppress_text`;
- la UI de la paleta de comandos o del panel de atajos.

## Superficies con caret propio

Una superficie enfocable que dibuja su propio cursor (editor de código,
terminal) debe leer `ui.caret_visible()` al construir el nodo del caret. El
host cambia la fase cada 500 ms y rearma el timer al teclear o al cambiar el
foco; no hace falta un timer privado en el componente. Ejemplo:

```cpp
if (focused && ui.caret_visible()) {
    row.child(div().w(px(2.0f)).h(px(line_height)).bg(theme.fg));
}
```

## Ciclo de vida y threading

- Todo corre en el hilo de UI, dentro del callback de teclado del host.
- El handler puede escribir `Ui::state()`, pedir repaint y registrar/quitar
  handlers; no debe destruir la ventana ni el árbol actual.
- `remove_global_key_handler` es seguro desde el propio handler.
- Para varias ventanas, cada `Ui` tiene su propio conjunto de handlers.

## Archivos de referencia

- `include/bamboo/core/keyboard.hpp`: tipos y contrato.
- `include/bamboo/core/app.hpp`: `Ui::add_global_key_handler`,
  `focused_surface_key`, `text_input_focused`, `caret_visible`.
- `src/core/app.cpp`: `glfwSetKeyCallback` (despacho) y
  `glfwSetCharCallback` (supresión de texto).
- `include/bamboo/ui/element.hpp`: `focusable`, `on_key` y `on_char` para
  superficies que consumen teclado por sí mismas.
