---
title: "Spotlight Card (`spotlight_card`)"
group: components
order: 307
summary: "Tarjeta SpotlightCard 1:1 portada de React Bits: falloff radial, proximity, smoothing, presence/flare, formas circle/beam, borderGlow y ambient. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Read in English](../../en/components/spotlight_card.md)

# Spotlight Card (`spotlight_card`)

Port **1:1** de [React Bits SpotlightCard](https://reactbits.dev/components/spotlight-card) (`src/content/Components/SpotlightCard/SpotlightCard.jsx`). `spotlightcard::logic::falloff_alpha` implementa `core = (1-softness)^1.5 * 0.85` y `smooth + (glow - smooth) * softness` con `g = (t-core)/(1-core)` y `glow = exp(-4.6 g²)(1-g⁶)` (la curva original tiene 15 paradas; el renderer usa 4 paradas muestreadas en `0, core, (core+1)/2, 1`). El estado reproduce las constantes originales: follow `1 - exp(-dt/(0.015 + smoothing*0.22))`, presencia `tau 0.1 / 0.32`, flare `tau 0.05 / 0.28`, `proximity` fuera de la tarjeta `(1-gap/proximity)²`, `ambient` drift senoidal y `flare` que escala tamaño `size*(1+0.2*flare)` y boost de opacidad `1+0.7*flare`.

- Manifiesto: `components/spotlight_card/data/component.json`
- Cabeceras: `include/bamboo/components/spotlight_card/{SpotlightCardTypes,SpotlightCardLogic,SpotlightCardApi}.hpp`

## Props (nombres reales de React Bits en snake_case)

| Prop | Tipo | Default |
| --- | --- | --- |
| `spotlight_color` | string | `""` → `palette.light` (`#ffffff` en dark, `#18181b` en light) |
| `intensity` | number | `0.15` |
| `spotlight_size` | number | `240` |
| `softness` | number | `0.7` |
| `shape` | string | `circle` (`circle` \| `beam`) |
| `border_glow` | number | `0.6` |
| `proximity` | number | `80` (px fuera de la tarjeta; el timer lee `Ui::pointer_position()`) |
| `smoothing` | number | `0.3` |
| `ambient` / `flare` | boolean | `false` / `true` |
| `grain` | number | `0` (aceptado; grano SVG no dibujado) |
| `theme` | string | `dark` (`dark` \| `light`, paletas THEMES originales) |
| `width` / `height` / `radius` / `padding` | number | `280` / `170` / `24` / `32` |
| `title` / `subtitle` / `title_color` / `subtitle_color` / `surface` / `border_color` / `title_size` / `subtitle_size` / `paused` / `paint_hz` | extensión BamboUI | `"Spotlight Card"` / `"Hover to move the light"` / `""` / `""` / `""` / `""` / `15` / `11` / `false` / `60` |

## Uso y estado

```cpp
auto built = spotlightcard::build_with_state(
    {.width = 360, .height = 160, .title = "SpotlightCard"}, &ui);
// sin ui: built.state->set_target(x, y, w, h, proximity, true);
//         built.state->step(dt, props); built.state->pulse_flare();
```
La luz es un hijo absoluto con `Gradient` radial (4 paradas) movido por `Signal` + `bind_style`; el borde con glow usa un overlay de 1 px con el color de `spotlight_color` y la opacidad `presence * borderGlow * edge * (1+0.7*flare)`. Roles: `enter → global/enter/fade_up`, `click → global/css/ripple_expand`.

## Fuente y licencia

Port 1:1 de **React Bits SpotlightCard** — https://reactbits.dev/components/spotlight-card · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Límites: falloff de 4 paradas por el shader de gradientes SDF (el original usa 15), borde sin máscara radial (color uniforme modulado por presencia/glow), grano SVG y foco por teclado (`focus-visible`) no portados. Ver [Portar React Bits](../guides/porting-reactbits.md).
