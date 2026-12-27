---
title: "Superficie Nativa (`native_surface`)"
group: components
order: 305
summary: "Nodo host que incrusta una superficie nativa de plugin externo mediante bamboo::native::NativeSurface: props width/height/radius/opacity/paint_hz/paused, attach tipado con foco y reenvío de puntero/rueda/teclado/carácter/commit IME, y chrome de registro cuando no hay plugin."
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

> 🌐 [Read in English](../../en/components/native_surface.md)

# Superficie Nativa (`native_surface`)

Nodo host que incrusta una superficie nativa de una librería compartida externa mediante `bamboo::native::NativeSurface`: un plugin puede pintar PIXELS, importar una SHARED_TEXTURE, emitir PRIMITIVES convertidas a Canvas2D o emitir GPU_COMMANDS con la tabla GPU C. El nodo es una fuente `CustomPaintKind::NativeSurface` compuesta con radio/opacidad/clip/transform de Style y daño local.

- Manifiesto: `components/native_surface/data/component.json`
- Cabecera pública: `include/bamboo/components/native_surface/NativeSurfaceApi.hpp`
- Guía completa del contrato: [Superficies nativas](../guides/native-surfaces.md)

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `width` | number | `320` |
| `height` | number | `180` |
| `radius` | number | `0` |
| `opacity` | number | `1` |
| `paint_hz` | number | `0` |
| `paused` | boolean | `false` |

## API tipada

```cpp
#include <bamboo/components/native_surface/NativeSurfaceApi.hpp>
#include <bamboo/native/NativeModule.hpp>
#include <bamboo/native/NativeSurface.hpp>

std::string error;
auto module = bamboo::native::NativeModule::load("/ruta/a/plugin.so", &error);
bamboo::native::NativeSurfaceOptions options;
options.mode = bamboo::native::NativeSurfaceMode::Primitives;
options.width = 320;
options.height = 180;
options.paint_hz = 30.0f;
auto surface = bamboo::native::NativeSurface::create(module, options, &error);

bamboo::native_surface::NativeSurfaceProps props;
props.width = 320;
props.height = 180;
props.radius = 12;
props.opacity = 1.0f;
props.paint_hz = 30.0f;
props.paused = false;
bamboo::Element node = bamboo::native_surface::build(props, surface);
// O adjuntar a un elemento existente:
// bamboo::native_surface::attach(node, surface);
```

`attach()` fija `custom_paint(surface)`, `focusable(true)`, una clave estable si el nodo no tiene, sincroniza el tamaño en layout y reenvía:
- pointer down/move/up (px lógicos locales) y hover move (`pointer_move`),
- wheel (`on_wheel` devuelve el resultado del plugin para que los eventos consumidos no hagan scroll),
- key y char (`on_key`/`on_char` devuelven el resultado del plugin),
- IME commit (`on_ime_commit`); IME preedit y pointer-leave están disponibles directamente en `NativeSurface` pero el componente no los cablea.

Llamar a `surface->set_repaint_callback([&ui]{ ui.request_repaint(); })` para que las llamadas `host->invalidate()/wake()` del plugin repinten la ventana. El foco lo controla la app (`Ui::request_focus`, `Element::focusable`); llamar a `surface->set_focus(bool)` cuando cambie el foco.

## Forma de registro

`ui.components().create("native_surface", ui, props)` construye el mismo nodo con tamaño/radio/opacidad **sin** plugin: pinta un chrome placeholder (fondo surface del tema, borde y etiqueta "Native Surface"). Montar contenido de plugin mediante `native_surface::attach()` / `build(props, surface)`.