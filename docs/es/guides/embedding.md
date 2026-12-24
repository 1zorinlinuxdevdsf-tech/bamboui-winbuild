---
title: "Embebido"
group: guides
order: 120
summary: "BamboUI dentro de la ventana de otra app: offscreen (la vía real de motor, sin ventana ni superficie), overlay flotante y attach, más el ABI C para hosts sin C++/GLFW."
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

> 🌐 [Read in English](../../en/guides/embedding.md)

# Embebido

`App::run()` posee la ventana y el bucle. Cuando tu app ya tiene su
ventana — un motor 3D, un editor previo, cualquier host — pide el modo
embebido: el host conserva su bucle principal y llama a `tick()` una vez
por frame. Nada aquí hace glfwInit ni glfwTerminate: GLFW es del host.

`Embedded` (`include/bamboo/core/embedded.hpp`) ofrece tres modos:

| Modo | Ventana | Cuándo |
| --- | --- | --- |
| `offscreen(theme, build)` | Ninguna, sin superficie | La vía real de embebido: Dawn renderiza a una textura offscreen y render(w,h) devuelve RGBA premultiplicado que el host compone dentro de su propia ventana con su propia API (OpenGL, Vulkan, DirectX…). Funciona headless, sin presentación X11. |
| `overlay(options, theme, build)` | Ventana flotante transparente sobre la foránea | Cómodo, pero es una ventana separada. Útil para prototipos y overlays rápidos. |
| `attach(options, theme, build)` | Una GLFWwindow que el host crea | Solo si esa ventana está dedicada a la UI (su superficie es de BamboUI). |

## Offscreen: el flujo completo

```cpp
#include <bamboo/core/embedded.hpp>

auto ui = bamboo::Embedded::offscreen(bamboo::Theme::dark(),
    [](bamboo::Ui& ui) { return view(ui); });

while (host_running) {
    // El input del host entra por aquí (antes de renderizar el frame):
    ui->set_pointer(mx, my);
    ui->set_mouse_down(down);
    ui->set_wheel(delta);

    std::vector<std::uint8_t> rgba = ui->render(w, h); // 4 bytes/px, top-down
    host_composite_inside_its_window(rgba.data(), w, h);
    host_render_3d();
}
```

`render()` construye, coloca y pinta un frame al tamaño pedido y
devuelve RGBA8 premultiplicado, listo para componer. En modo offscreen el
reloj de animación es monotónico desde la creación del `Embedded` (no depende
de `glfwGetTime()` ni de una ventana), así que las animaciones y los intros de
`shader_surface` progresan también headless. En modo offscreen no
hace falta tick() con ventana: render() es el bombeo. En overlay/attach sí:
`tick()` bombea eventos, reconstruye si está sucio y presenta un frame;
`set_bounds(x, y, w, h)` mueve la ventana del overlay, e
`invalidate()` fuerza un rebuild (p. ej. tras cambiar un token del tema).

## ABI C para hosts sin C++

Para un host nativo puro, `include/bamboo/embedded_c.h` expone handles
opacos: ni GLFW, ni Dawn ni tipos C++ cruzan la frontera.

```c
BambooEmbedded* bamboo_embedded_create(BambooBuildFn build, void* userdata);
int  bamboo_embedded_render(BambooEmbedded* h, int w, int h, uint8_t* rgba, int* out_stride);
void bamboo_embedded_pointer(BambooEmbedded* h, float x, float y);
void bamboo_embedded_mouse(BambooEmbedded* h, int down);
void bamboo_embedded_destroy(BambooEmbedded* h);

/* Helpers para construir la vista sin constructores C++: */
BambooElement* bamboo_element_new(void);
void bamboo_element_set_text(BambooElement* el, BambooUi* ui, const char* value, float size);
void bamboo_element_add_child(BambooElement* parent, BambooElement* child);
```

El host aporta el builder: devuelve un Element del heap de
`bamboo_element_new()`, o NULL para una vista vacía.

## Cuándo volver a App::run

Si la ventana es tuya de principio a fin, `App::run()` es lo correcto:
menos código y el hot-reload de la vista incluido (ver
[Hot-reload](hot-reload.md)). El embebido brilla cuando el dueño del bucle y
de la ventana es otro.

## Límites

- En overlay, el input lo posee la ventana flotante; en offscreen, el host
  reenvía puntero, botón y rueda con las tres llamadas de arriba.
- Un host sin GLFW no puede usar attach/overlay, pero sí offscreen y el ABI C.
- **Destruir un host offscreen:** se ha reportado un crash al destruir el host
  en una herramienta concreta de capturas headless (puntero envenenado dentro
  del destructor del Renderer), esquivable con `_exit()` en vez de destruir.
  No se reprodujo con la librería actual de este árbol (ciclos crear →
  renderizar → destruir, con y sin render previo, terminan limpios), así que
  trátalo como reporte acotado a ese entorno/versión, no como fallo general
  confirmado; si lo ves, captura el backtrace antes de aplicar el workaround.

## Siguientes pasos

- [Hot-reload](hot-reload.md) — editar la vista con la ventana abierta.
