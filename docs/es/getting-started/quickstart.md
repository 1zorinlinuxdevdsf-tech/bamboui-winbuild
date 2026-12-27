---
title: "Quick start"
group: start
order: 20
summary: "La ventana mínima explicada línea a línea: WindowOptions, Theme, la función view(Ui&) y App::run. Sin magia."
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

> 🌐 [Read in English](../../en/getting-started/quickstart.md)

# Quick start

Todo programa BamboUI tiene la misma forma: describes la ventana, eliges un tema y entregas una función vista. El core se encarga de la ventana, la GPU, el layout y el paint. Este es, casi literal, el ejemplo de `examples/border_resize/` reducido a lo esencial:

```cpp
#include <bamboo/bamboo.hpp>

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Hola, BamboUI";
    options.width = 800;
    options.height = 500;
    return options;
}

Theme bamboo_app_theme() {
    Theme theme = Theme::dark();
    theme.bg = rgb(0x1E1E1E);
    theme.surface = rgb(0x2A2A2A);
    return theme;
}

Element view(Ui& ui) {
    const Theme& t = ui.theme();
    Element surface = ui.components().create(
        "base", ui, Props{}.set("padding", 32.0).set("gap", 12.0));
    Element title = ui.components().create(
        "text", ui, Props{}.set("value", "Hola, **BamboUI**").set("size", 28.0));
    title.text_color(t.fg);
    surface.child(title);
    return surface;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), view);
}
```

## 1. Las tres piezas

### La ventana — `WindowOptions`

`include/bamboo/core/app.hpp` lo define. Los campos por defecto son un título `"BamboUI"`, 900×600, `vsync = false` (presentación mailbox cuando la superficie la ofrece: sin judder en scroll) y `native_titlebar = true`. Con `native_titlebar = false` la ventana es frameless y el componente `titlebar` dibuja tu propia barra.

El tamaño de la ventana se limita con `size_limits` (`WindowSizeLimits` en `include/bamboo/core/window_limits.hpp`): `min_width`, `min_height`, `max_width` y `max_height`, donde `0` significa «sin límite» (mapeado a `GLFW_DONT_CARE`). Por defecto hay un mínimo de 320×200 sin máximo; `WindowSizeLimits::fixed(w, h)` fija un tamaño fijo y `unlimited()` quita todo límite. Los mismos límites se aplican al tamaño inicial, al redimensionado nativo y al resize manual/frameless, y pueden cambiarse en ejecución con `Ui::set_window_size_limits`.

`font_path` vacío significa Inter embebida y fallback de sistema; con una ruta TTF/OTF fuerzas tu fuente por defecto.

### El tema — `Theme`

`Theme::dark()` y `Theme::light()` (en `src/ui/theme.cpp`) construyen tokens OKLCH. Puedes partir de uno y sobrescribir campos, como hace el ejemplo monocromo de `examples/text/main.cpp`:

```cpp
Theme mono = Theme::dark();
mono.bg = rgb(0x0B0B0B);
mono.surface = rgb(0x151515);
mono.fg = rgb(0xF5F5F5);
mono.primary = colors::white;
```

Los componentes leen el tema con `ui.theme()` (o `Theme::current()` dentro de un builder). Ver [Estilo y tema](../guides/styling-and-theme.md).

### La vista — `Element view(Ui& ui)`

La vista es una función normal. El host la llama en cada rebuild, le pasa el contexto `Ui` y ella devuelve el árbol del frame. No guardes `Element` entre frames: son handles a una arena por frame (ver [Estructura del proyecto](project-structure.md)).

`ui.components().create(id, ui, props)` es la puerta a los componentes: el registro aplica los defaults del manifiesto `components/<id>/data/component.json` y superpone tus props.

## 2. Ejecutar

```bash
cmake -S . -B build -G Ninja && cmake --build build -j8
./build/bamboo_text_example
```

`App::run` bloquea hasta que la ventana se cierra y devuelve el código de salida del proceso. Hay una sobrecarga sin tema (`App::run(options, build)`) que usa el tema por defecto, y la sobrecarga con tema que usan los ejemplos.

## 3. Dos formas de decir lo mismo

La vista de arriba usa el registro. La API tipada construye el componente directamente cuando quieres callbacks C++ (el camino por Props no puede llevar funciones):

```cpp
#include <bamboo/components/button/ButtonApi.hpp>

button::ButtonProps props;
props.value = "Guardar";
props.compact = true;
props.radius = 8.0f;
Element save = button::build(props);
save.on_click([] { });
```

Ambas rutas terminan en el mismo builder: la tipada convierte a props donde aplica. Cuándo preferir cada una está en el [Índice de componentes](../components/README.md).

## Límites

- `App::run` posee la ventana y el bucle. Si tu app es un motor 3D o ya tiene su ventana, no la uses: [Embebido](../guides/embedding.md).
- Los handles `Element` no sobreviven al frame que los creó.

## Siguientes pasos

- [Tu primera app](your-first-app.md) — estado, slider y switch controlados.
- [Layout](../guides/layout.md) — componer con `div/row/col`.
