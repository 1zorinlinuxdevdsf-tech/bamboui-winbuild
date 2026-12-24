---
title: "Shiny Text (`shiny_text`)"
group: components
order: 305
summary: "Texto con brillo 1:1 portado de React Bits ShinyText: barrido JS con gradiente de 14 paradas, blend lineal 2.2 y relleno de glifos multistop. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Read in English](../../en/components/shiny_text.md)

# Shiny Text (`shiny_text`)

Port **1:1** de [React Bits ShinyText](https://reactbits.dev/text-animations/shiny-text) (`src/content/TextAnimations/ShinyText/ShinyText.jsx`). `shinytext::logic` reproduce `extent = shineWidth/2 + (bands-1)*shineWidth*1.3 + 2`, posiciones `entry`/`exit` según `direction`, `ease` (`linear`, `smooth`, `snappy`), el gradiente de `FALLOFF = [0,.2,.4,.6,.8,1]` con `core = half*(1-softness)`, `strength = 1 - band*0.28`, y `blend()` en espacio lineal gamma 2.2. El gradiente resultante (14 paradas por defecto) se pasa al pipeline de texto mediante `TextGradientStops` (hasta 16 paradas en `shaders/text.wgsl`, binding 5) y el motor de bindings actualiza el gradiente a 60 Hz sin rebuild.

- Manifiesto: `components/shiny_text/data/component.json`
- Cabeceras: `include/bamboo/components/shiny_text/{ShinyTextTypes,ShinyTextLogic,ShinyTextApi}.hpp`

## Props (nombres reales de React Bits en snake_case)

| Prop | Tipo | Default |
| --- | --- | --- |
| `text` | string | `"Shiny Text"` |
| `color` / `shine_color` | string | `#b5b5b5` / `#ffffff` |
| `speed` | number | `2` (segundos por barrido completo) |
| `delay` | number | `0` |
| `angle` | number | `120` (grados CSS; se convierte a eje BamboUI `angle - 90`) |
| `shine_width` | number | `40` |
| `softness` | number | `0.8` |
| `bands` | number | `1` (1..3; por encima de 1 se reducen a 16 paradas) |
| `glow` | number | `0` (aceptado; sin capa glow separada en BamboUI) |
| `direction` | string | `left` (`left` \| `right`) |
| `easing` | string | `smooth` (`linear` \| `smooth` \| `snappy`) |
| `trigger` | string | `loop` (`loop` \| `hover` \| `view`) |
| `yoyo` / `follow_pointer` / `pause_on_hover` / `disabled` | boolean | `false` |
| `size` / `bold` / `paint_hz` | extensión BamboUI | `22` / `true` / `60` |

> El clip CSS `shiny_text/loop/shine` se retiró: el componente original anima el gradiente por JS con parámetros (softness, bands, yoyo, followPointer…) que un keyframe de 4 paradas no puede representar.

## Uso

```cpp
#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
shinytext::ShinyTextProps p;
p.text = "SHINY TEXT"; p.shine_width = 40; p.softness = 0.8f;
Element el = shinytext::build(p, &ui); // ui live: timer 60 Hz
// helpers puros testables:
auto stops = shinytext::logic::build_text_gradient(rgb(0xb5b5b5), rgb(0xffffff), 50.0f, p);
```

## Fuente y licencia

Port 1:1 de **React Bits ShinyText** — https://reactbits.dev/text-animations/shiny-text · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. `glow` no se dibuja como capa blur separada y `bands > 1` se desciende a 16 paradas; `follow_pointer` implementa el resorte y retorno al borde más cercano con la fórmula original. Ver [Portar React Bits](../guides/porting-reactbits.md).
