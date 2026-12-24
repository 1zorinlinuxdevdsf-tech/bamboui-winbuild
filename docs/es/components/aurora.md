---
title: "Aurora (`aurora`)"
group: components
order: 303
summary: "Fondo Aurora 1:1 portado de React Bits sobre el preset WGSL `aurora` (OKLCH, snoise2, capas, puntero). Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Read in English](../../en/components/aurora.md)

# Aurora (`aurora`)

Fondo Aurora portado **1:1** de [React Bits Aurora](https://reactbits.dev/backgrounds/aurora) (`src/content/Backgrounds/Aurora/Aurora.jsx`). El componente envuelve el preset `shader_surface` `aurora` (WGSL, `shaders/surfaces/aurora.wgsl`), traducido directamente del fragment shader GLSL original: `snoise2` con permute/mod289, conversión sRGB→OKLab→OKLCH con `unwrapHues`, 3 capas de cortinas, `smootherstep`, `glow`/`brightness`/`blend`/`wave_height`/`scale`, reach del puntero y dither de salida premultiplicado.

- Manifiesto: `components/aurora/data/component.json`
- Cabeceras: `include/bamboo/components/aurora/{AuroraTypes,AuroraLogic,AuroraApi}.hpp`

## Props (nombres reales de React Bits en snake_case)

| Prop | Tipo | Default | Nota |
| --- | --- | --- | --- |
| `color_stop_1` .. `color_stop_5` | string | `#5227FF`, `#7cff67`, `#5227FF`, `#7cff67`, `#5227FF` | `colorStops` (hasta 5); por defecto 3 activas |
| `stop_count` | number | `3` | Número de paradas activas (1..5) |
| `amplitude` | number | `1` | Amplitud de las ondas de la cortina |
| `blend` | number | `0.5` | Suavidad del borde de cada capa |
| `speed` | number | `1` | Multiplicador temporal (`uTime = time * speed`) |
| `wave_height` | number | `0.45` | Mapea React Bits `height` (altura de la cresta) |
| `scale` | number | `1` | Escala del ruido |
| `glow` | number | `0.6` | Resplandor/softness de la cortina |
| `brightness` | number | `1` | Brillo final (0..2) |
| `layers` | number | `1` | Capas (1..3) |
| `direction` | string | `"top"` | `top` \| `bottom` (flip vertical) |
| `mouse_interaction` | boolean | `true` | Reach que sigue al puntero |
| `intro` | boolean | `true` | Revelado de 2.4 s |
| `opacity` | number | `1` | Opacidad global |
| `light_mode` | boolean | `false` | Salida para fondo claro |
| `width` / `height` / `radius` / `paused` / `paint_hz` | number/bool | `360` / `200` / `0` / `false` / `-1` | Extensión BamboUI |
| `color_a` / `color_b` / `color_c` | string | `""` | Alias legacy → `color_stop_1..3` si no están vacíos |
| `intensity` | number | `-1` | Alias legacy → `brightness` si `>= 0` |

## Uso y mapeo

```cpp
#include <bamboo/components/aurora/AuroraApi.hpp>
aurora::AuroraProps p;
p.width = 360; p.height = 160; p.color_stops[0] = "#5227FF";
p.layers = 2; p.wave_height = 0.45f;
Element el = aurora::build(p);
// registro:
Element reg = ui.components().create("aurora", ui,
    Props{}.set("width", 360.0).set("height", 160.0).set("speed", 1.0));
```
Mapeo desde la versión aproximada anterior: `color_a/b/c → color_stop_1..3`, `intensity → brightness`, `density` eliminado (React Bits no lo tiene), `background` eliminado (el fondo es transparente salvo `light_mode`), `height` (píxeles del box) → `wave_height` (altura de cresta) + `width/height` para el layout.

## Fuente y licencia

Port 1:1 de **React Bits Aurora** — https://reactbits.dev/backgrounds/aurora · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Ver [Portar React Bits](../guides/porting-reactbits.md).
