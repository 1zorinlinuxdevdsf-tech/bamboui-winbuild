---
title: "Dot Grid (`dot_grid`)"
group: components
order: 308
summary: "Fondo DotGrid 1:1 de React Bits: red de muelles de puntos con puntero y ondas de click, implementada con Canvas2D nativo. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Read in English](../../en/components/dot_grid.md)

# Dot Grid (`dot_grid`)

Fondo DotGrid portado 1:1 de [React Bits DotGrid](https://reactbits.dev/backgrounds/dotgrid) (`src/content/Backgrounds/DotGrid/DotGrid.jsx`). La simulación de muelles, acoplamiento vecinal, velocidad del puntero, ondas de click, energía, intro `backOut` y el cálculo de radio/glow se traducen de JS a C++ (`DotGridState`) y se dibujan con el `Canvas2D` nativo (círculo/cuadrado, stretch por velocidad, halo radial).

- Manifiesto: `components/dot_grid/data/component.json`
- Cabeceras: `include/bamboo/components/dot_grid/{DotGridTypes,DotGridLogic,DotGridApi}.hpp`
- Lógica pura testeable: `components/dot_grid/logic/logic.cpp`

## Props (nombres y defaults reales de React Bits, en snake_case)

| Prop | Tipo | Default | Nota |
| --- | --- | --- | --- |
| `width` / `height` / `radius` / `opacity` | number | `360` / `168` / `0` / `1` | Extensión BamboUI para el box de layout |
| `paint_hz` / `paused` | number / boolean | `60` / `false` | Extensión de cadencia BamboUI |
| `dot_size` | number | `5` | React Bits `dotSize` |
| `gap` | number | `18` | React Bits `gap` |
| `base_color` / `active_color` | string | `#3a3446` / `#ffffff` | React Bits `baseColor` / `activeColor` |
| `proximity` | number | `140` | Radio de arrastre del puntero |
| `strength` | number | `1` | Fuerza del drive por velocidad |
| `bounce` / `tension` / `return_duration` | number | `0.6` / `0.4` / `0.8` | Física de muelles y acoplamiento |
| `shock_radius` / `shock_strength` | number | `320` / `5` | Onda expansiva del click |
| `swell` / `stretch` / `glow` | number | `0.8` / `0.5` / `0.5` | Escala por energía, estiramiento y halo |
| `shape` | string | `circle` | `circle` \| `square` |
| `fade` | number | `0` | Máscara suave en bordes |
| `intro` / `mouse_interaction` / `click_shock` | boolean | `true` | Intro `backOut`, interacción con puntero y click |

## Uso

```cpp
#include <bamboo/components/dot_grid/DotGridApi.hpp>
auto built = dotgrid::build_with_state({.width = 360, .height = 168});
// built.state->set_pointer(x, y, true); built.state->click(x, y);
// built.state->set_now(t); built.state->step(dt);
Element el = built.element;
```

El elemento registra callbacks de hover/click para alimentar `set_pointer`/`click`; el callback animado de `Canvas2D` avanza la simulación y redibuja cada tick.

## Fuente y licencia

Port de **React Bits DotGrid** — https://reactbits.dev/backgrounds/dotgrid · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. El render original usa un shader instanciado con SDF de rectángulo redondeado y halo exponencial; aquí los cuerpos (círculos/elipses) se rasterizan con el **batch instanciado de AA analítico** (`bamboo::gpu::InstancedShapes`, cobertura SDF + `fwidth`), los cuadrados usan el SDF de rect redondeado y los halos usan un gradiente radial de 3 paradas por SDF (ver [Instancing con AA analítico](../guides/instanced-aa.md) y [Portar React Bits](../guides/porting-reactbits.md)).
