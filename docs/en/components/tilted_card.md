---
title: "Tilted Card (`tilted_card`)"
group: components
order: 304
summary: "1:1 3D card ported from React Bits TiltedCard: 240 Hz springs, tilt, scale, radial glare, shadow, tracking tooltip, and intro. Source: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Leer en español](../../es/components/tilted_card.md)

# Tilted Card (`tilted_card`)

**1:1** port of [React Bits TiltedCard](https://reactbits.dev/components/tilted-card) (`src/content/Components/TiltedCard/TiltedCard.jsx`). `TiltedCardState` reproduces the original spring integrator (`omega = 20 * 0.2^smoothness`, `zeta = 1 - 0.3*smoothness`, 240 Hz substeps with snap `|target-value| < 0.001 && |velocity| < 0.01`), targets `rotateX = -inputY*amplitude*sign`, `rotateY = inputX*amplitude*sign`, `lift`, `press`, `floating`, `ty`, radial glare (`gx = 50 + ry/reach*46`, `gy = 50 - rx/reach*46`, `energy = hypot(rx,ry)/reach`, `glare = props.glare * max(lift, energy) * introFade`), projected shadow (`offsetX/Y`, `scale`, `opacity`), and `caption` tooltip with smoothed tracking (`tau 0.035`) and rotation spring (`tip`, `omega 18`, `zeta 0.62`, `clamp(-vx*0.012, ±14)`).

- Manifest: `components/tilted_card/data/component.json`
- Headers: `include/bamboo/components/tilted_card/{TiltedCardTypes,TiltedCardLogic,TiltedCardApi}.hpp`

## Props (real React Bits names in snake_case)

| Prop | Type | Default | Note |
| --- | --- | --- | --- |
| `container_width` / `container_height` | number | `300` / `300` | Pixel mapping of containerWidth/Height |
| `image_width` / `image_height` | number | `300` / `300` | Pixel mapping of imageWidth/Height |
| `caption_text` | string | `""` | Tooltip text (`captionText`) |
| `scale_on_hover` | number | `1.05` | Hover scale |
| `rotate_amplitude` | number | `12` | Maximum tilt degrees |
| `show_tooltip` | boolean | `true` | Shows caption on hover |
| `radius` / `perspective` | number | `15` / `800` | Radius and 3D perspective |
| `smoothness` | number | `0.6` | Controls spring omega/zeta |
| `glare` / `glare_color` | number/string | `0.5` / `#ffffff` | Reflection intensity and color |
| `shadow` | number | `0.5` | Shadow intensity |
| `parallax` | number | `1` | Layer parallax scale (no inner layers in BamboUI) |
| `axis` / `reverse` / `floating` | string/bool/bool | `"both"` / `false` / `false` | Tilt axes, inversion, and floating |
| `intro` | boolean | `true` | Entrance from rx=16°, ty=22px, opacity 0 |
| `title` / `subtitle` / `padding` / `title_size` / `subtitle_size` | extension | `"Tilted Card"` / `""` / `16` / `15` / `11` | Front content |
| `surface` / `border_color` / `title_color` / `subtitle_color` | string | `""` | Theme tokens |
| `paused` / `paint_hz` | bool/number | `false` / `60` | Timer frequency |
| `width` / `height` / `max_tilt` / `scale_hover` | number | `-1` | Legacy alias → container_width/height, rotate_amplitude, scale_on_hover |

## Usage and state

```cpp
auto built = tiltedcard::build_with_state(
    {.container_width = 360, .container_height = 166, .image_width = 360,
     .image_height = 166, .caption_text = "Tilted Card"},
    &ui); // ui live arranca el timer 60 Hz; sin ui: state->step(dt, props)
Element el = built.element;
```
The card uses `Signal<float>` + `bind_style` for rotateX/rotateY, perspective, scale, translateY, opacity, radial glare (4 stops sampled from the original 8), shadow with `filter: blur(20px)`, and caption. Animation roles: `press → global/click/tap_pop`, `enter → global/enter/pop_in`.

## Source and license

1:1 port of **React Bits TiltedCard** — https://reactbits.dev/components/tilted-card · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. No `backContent`/back flip, no `imageSrc` (there is no image pipeline in the card), no gyroscope or `trackWindow`; the border's radial edge is not ported (rim/glare only), and the 8-stop highlight is reduced to 4 by the SDF gradient limit. See [Porting React Bits](../guides/porting-reactbits.md).
