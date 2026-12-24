---
title: "Canvas 2D (`canvas`)"
group: components
order: 301
summary: "Superficie Canvas2D nativa en C++ compilada al batch SDF/triángulos/glifos/imágenes existente, con API imperativa, preset declarativo y modos de refresco manual/paint_hz/estático."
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

> 🌐 [Read in English](../../en/components/canvas.md)

# Canvas 2D (`canvas`)

Superficie Canvas2D nativa en C++ compilada al batch SDF/triángulos/glifos/imágenes existente, con API imperativa, preset declarativo y modos de refresco manual/paint_hz/estático.

- Manifiesto: `components/canvas/data/component.json`
- Cabecera pública: `include/bamboo/components/canvas/`

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `preset` | string | `"rings"` |
| `width` | number | `0` |
| `height` | number | `0` |
| `radius` | number | `-1` |
| `opacity` | number | `1` |
| `paint_hz` | number | `-1` |
| `paused` | boolean | `false` |


## API y modos de refresco

```cpp
#include <bamboo/components/canvas/CanvasApi.hpp>
auto c = std::make_shared<canvas::Canvas2D>();
c->set_fill(rgb(0x7c5cff));
c->fill_round_rect(0, 0, 200, 100, 12);
c->set_fill_linear(0, 0, 200, 0, {{0.f, rgb(0x7c5cff)}, {1.f, rgb(0x2ee6d6)}});
c->set_font(14, true); c->fill_text("hola", 12, 80);
canvas::CanvasProps cp; cp.width = 200; cp.height = 100; cp.canvas = c;
Element el = canvas::build(cp);
```
`Canvas2D` registra primitivas y el renderer las compila a `RectInstance`, triángulos, glifos e imágenes (ver [Canvas 2D](../guides/canvas-2d.md)). `request_redraw()` cambia la firma estática; `set_paint_hz()` + `set_animation_callback()` redibujan por tick; si nada cambia, la textura retenida conserva el nodo. El preset por defecto del registro es `rings` (`canvas/rings.json`).

## Límites

Blend normal premultiplied (sin multiply/screen/add), clip rectangular, paths sin even-odd holes, texto/imagen sin rotación (se aproximan por AABB), gradiente de texto resuelto a color muestreado en el ancla.

