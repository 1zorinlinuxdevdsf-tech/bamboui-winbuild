---
title: "Tilted Card (`tilted_card`)"
group: components
order: 304
summary: "Tarjeta 3D 1:1 portada de React Bits TiltedCard: muelles 240 Hz, tilt, escala, glare radial, sombra, tooltip con seguimiento e intro. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Read in English](../../en/components/tilted_card.md)

# Tilted Card (`tilted_card`)

Port **1:1** de [React Bits TiltedCard](https://reactbits.dev/components/tilted-card) (`src/content/Components/TiltedCard/TiltedCard.jsx`). El estado `TiltedCardState` reproduce el integrador de muelles del original (`omega = 20 * 0.2^smoothness`, `zeta = 1 - 0.3*smoothness`, subpasos a 240 Hz con snap `|target-value| < 0.001 && |velocity| < 0.01`), los objetivos `rotateX = -inputY*amplitude*sign`, `rotateY = inputX*amplitude*sign`, `lift`, `press`, `floating`, `ty`, el glare radial (`gx = 50 + ry/reach*46`, `gy = 50 - rx/reach*46`, `energy = hypot(rx,ry)/reach`, `glare = props.glare * max(lift, energy) * introFade`), la sombra proyectada (`offsetX/Y`, `scale`, `opacity`) y el tooltip `caption` con seguimiento suavizado (`tau 0.035`) y resorte de rotación (`tip`, `omega 18`, `zeta 0.62`, `clamp(-vx*0.012, ±14)`).

- Manifiesto: `components/tilted_card/data/component.json`
- Cabeceras: `include/bamboo/components/tilted_card/{TiltedCardTypes,TiltedCardLogic,TiltedCardApi}.hpp`

## Props (nombres reales de React Bits en snake_case)

| Prop | Tipo | Default | Nota |
| --- | --- | --- | --- |
| `container_width` / `container_height` | number | `300` / `300` | Pixel mapping de containerWidth/Height |
| `image_width` / `image_height` | number | `300` / `300` | Pixel mapping de imageWidth/Height |
| `caption_text` | string | `""` | Texto del tooltip (`captionText`) |
| `scale_on_hover` | number | `1.05` | Escala en hover |
| `rotate_amplitude` | number | `12` | Grados máximos de tilt |
| `show_tooltip` | boolean | `true` | Muestra el caption en hover |
| `radius` / `perspective` | number | `15` / `800` | Radio y perspectiva 3D |
| `smoothness` | number | `0.6` | Controla omega/zeta de los muelles |
| `glare` / `glare_color` | number/string | `0.5` / `#ffffff` | Intensidad y color del reflejo |
| `shadow` | number | `0.5` | Intensidad de la sombra |
| `parallax` | number | `1` | Escala de parallax de capas (sin capas internas en BamboUI) |
| `axis` / `reverse` / `floating` | string/bool/bool | `"both"` / `false` / `false` | Ejes de tilt, inversión y flotación |
| `intro` | boolean | `true` | Entrada desde rx=16°, ty=22px, opacity 0 |
| `title` / `subtitle` / `padding` / `title_size` / `subtitle_size` | extensión | `"Tilted Card"` / `""` / `16` / `15` / `11` | Contenido del front |
| `surface` / `border_color` / `title_color` / `subtitle_color` | string | `""` | Tokens de tema |
| `paused` / `paint_hz` | bool/number | `false` / `60` | Frecuencia del timer |
| `width` / `height` / `max_tilt` / `scale_hover` | number | `-1` | Alias legacy → container_width/height, rotate_amplitude, scale_on_hover |

## Uso y estado

```cpp
auto built = tiltedcard::build_with_state(
    {.container_width = 360, .container_height = 166, .image_width = 360,
     .image_height = 166, .caption_text = "Tilted Card"},
    &ui); // ui live arranca el timer 60 Hz; sin ui: state->step(dt, props)
Element el = built.element;
```
La tarjeta usa `Signal<float>` + `bind_style` para rotateX/rotateY, perspectiva, escala, translateY, opacidad, glare radial (4 paradas muestreadas de las 8 originales), sombra con `filter: blur(20px)` y caption. Roles de animación: `press → global/click/tap_pop`, `enter → global/enter/pop_in`.

## Fuente y licencia

Port 1:1 de **React Bits TiltedCard** — https://reactbits.dev/components/tilted-card · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Sin `backContent`/flip de dorso, sin `imageSrc` (no hay pipeline de imagen en la tarjeta), sin giroscopio ni `trackWindow`; el edge radial del borde no se porta (sólo rim/glare) y el resaltado de 8 paradas se reduce a 4 por el límite del gradiente SDF. Ver [Portar React Bits](../guides/porting-reactbits.md).
