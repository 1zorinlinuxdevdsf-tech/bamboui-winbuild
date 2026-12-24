---
title: "Waves (`waves`)"
group: components
order: 310
summary: "Fondo Waves 1:1 de React Bits: líneas con twist Perlin, campo de muelles 2D con ondas de puntero/click, muestreo Catmull-Rom/tanh y revelado, dibujado con Canvas2D. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Read in English](../../en/components/waves.md)

# Waves (`waves`)

Fondo Waves portado 1:1 de [React Bits Waves](https://reactbits.dev/backgrounds/waves) (`src/content/Backgrounds/Waves/Waves.jsx`). `WavesState` traduce el `perlin` con gradientes hash, la deformación `wave()` (amplitud/twist/frecuencia/drift), el campo 2D de muelles (`CELL=12`, `STEP=4`, drive por velocidad del puntero, ripples de click con `RIPPLE_SPEED=640`, `RIPPLE_WIDTH=64`, `RIPPLE_IMPULSE`), el muestreo Catmull-Rom con límite `tanh` y el revelado intro. La UI reconstruye el trazado por línea y lo pinta con `Canvas2D` como cinta poligonal rellena (color base `0.62`, acentos por energía y overlay dashed) para mantener líneas continuas de 1 px.

- Manifiesto: `components/waves/data/component.json`
- Cabeceras: `include/bamboo/components/waves/{WavesTypes,WavesLogic,WavesApi}.hpp`

## Props (nombres y defaults reales de React Bits, en snake_case)

| Prop | Tipo | Default |
| --- | --- | --- |
| `width` / `height` / `radius` / `opacity` / `paint_hz` / `paused` | extensión BamboUI | `360` / `168` / `0` / `1` / `30` / `false` |
| `line_color` / `accent_color` / `background_color` | string | `#ffffff` / `""` / `transparent` |
| `line_style` | string | `solid` (`solid` \| `dashed`) |
| `spacing` / `line_width` / `rotation` | number | `10` / `1` / `0` |
| `amplitude` / `scale` / `twist` / `speed` / `variation` | number | `32` / `1` / `1` / `1` / `0` |
| `mouse_interaction` / `mouse_radius` / `mouse_strength` | bool/number | `true` / `175` / `1` |
| `bounce` / `return_duration` | number | `0.5` / `1.4` |
| `click_ripple` / `intro` / `fade` / `light_mode` | bool/number | `true` / `true` / `0` / `0` |

## Uso

```cpp
#include <bamboo/components/waves/WavesApi.hpp>
auto w = waves::build_with_state({.width = 360, .height = 168,
                                  .line_color = "#ffffff", .accent_color = "#8b7cff"});
Element el = w.element; // hover/click conectados a set_pointer/click
```

## Rasterizado AA

Las cintas base (polígonos de >8 puntos) usan la triangulación con máscara de borde AA existente; los tramos con energía y las líneas discontinuas se emiten como cápsulas AA por segmento en el batch instanciado (`InstancedShapes`). Ver [Instancing con AA analítico](../guides/instanced-aa.md).

## Fuente y licencia

Port de **React Bits Waves** — https://reactbits.dev/backgrounds/waves · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. El original dibuja cintas instanciadas con cobertura AA y alpha por vértice; BamboUI dibuja cintas poligonales Canvas2D con el mismo trazado y superpone tramos calientes con el color de acento (el estilo `dashed` se aproxima por tramos y `fade` de bordes no se aplica; ver [Portar React Bits](../guides/porting-reactbits.md)).
