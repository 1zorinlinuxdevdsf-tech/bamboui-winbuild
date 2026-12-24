---
title: "Count Up (`count_up`)"
group: components
order: 306
summary: "Contador 1:1 portado de React Bits CountUp: from/to/direction, easeOut/expo/spring, formato compacto con umbral 0.9995 y Signal+bind_text. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Read in English](../../en/components/count_up.md)

# Count Up (`count_up`)

Port **1:1** de [React Bits CountUp](https://reactbits.dev/text-animations/count-up) (`src/content/TextAnimations/CountUp/CountUp.jsx`). `countup` reproduce `decimal_places`, `unitFor`/`scaleFor` (umbral `size * 0.9995`; compacto con 1 decimal automático cuando `|value|/size < 100`), `splitNumber` (relleno de decimales), `group` (separador cada 3 dígitos) y las curvas `linear`, `easeOut` (`cubic-bezier(0.33,1,0.68,1)`), `expo` (`(1-2^-10t)/(1-2^-10)`) y `spring` (`makeSpring(0.06)`: `zeta`, `damped = pi/0.52`, `natural = damped/sqrt(1-zeta²)`, residuo `1-raw(1)` y `+ residual*t³`). El valor se actualiza con `Signal<double>` + `bind_text` y un timer de 60 Hz (`Ui::schedule_after`).

- Manifiesto: `components/count_up/data/component.json`
- Cabeceras: `include/bamboo/components/count_up/{CountUpTypes,CountUpApi}.hpp`

## Props (nombres reales de React Bits en snake_case)

| Prop | Tipo | Default |
| --- | --- | --- |
| `from` / `to` | number | `0` / `1000` |
| `direction` | string | `up` (`up` \| `down`) |
| `delay` / `duration` | number | `0` / `2` |
| `start_when` | boolean | `true` |
| `separator` / `prefix` / `suffix` | string | `""` |
| `mode` | string | `count` (`roll` se acepta pero usa el modo count) |
| `easing` | string | `easeOut` (`linear` \| `easeOut` \| `expo` \| `spring`, alias `out_cubic/out_expo` y CSS) |
| `decimals` | number | `-1` (automático) |
| `format` | string | `standard` (`standard` \| `compact`) |
| `trigger` | string | `view` (`view`/`load` arrancan al montar) |
| `replay_on_hover` | boolean | `false` |
| `name` / `value` / `size` / `bold` / `color` / `auto_play` | extensión BamboUI | `"count_up"` / `-1` / `28` / `true` / `""` / `true` |
| `on_start` / `on_end` | callbacks C++ (API tipada) | `nullptr` |

## Uso

```cpp
using namespace bamboo::countup;
Element live = build({.name = "kpi", .from = 0, .to = 12345, .duration = 2.0,
                      .easing = "easeOut"}, ui); // (sin compound)
std::string s = format_count(1234567.8, {.separator = ",", .decimals = 1}); // 1,234,567.8
double v = sample_count({.from = 0, .to = 100, .easing = "linear"}, 0.5f); // 50
```
`mode: "roll"` (columnas con blur) no se implementa: se comporta como `count`. En hosts sin `Ui::anim().live()` el componente muestra el valor inicial (o `value` fijo) y el estado puede avanzarse con `CountUpState::advance_seconds()`. `trigger: "view"` no tiene IntersectionObserver en BamboUI: montar el componente equivale a estar en viewport.

## Fuente y licencia

Port 1:1 de **React Bits CountUp** — https://reactbits.dev/text-animations/count-up · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Ver [Portar React Bits](../guides/porting-reactbits.md).
