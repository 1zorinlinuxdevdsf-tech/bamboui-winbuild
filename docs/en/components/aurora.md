---
title: "Aurora (`aurora`)"
group: components
order: 303
summary: "1:1 Aurora background ported from React Bits onto the `aurora` WGSL preset (OKLCH, snoise2, layers, pointer). Source: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Leer en español](../../es/components/aurora.md)

# Aurora (`aurora`)

Aurora background ported **1:1** from [React Bits Aurora](https://reactbits.dev/backgrounds/aurora) (`src/content/Backgrounds/Aurora/Aurora.jsx`). The component wraps the `shader_surface` preset `aurora` (WGSL, `shaders/surfaces/aurora.wgsl`), translated directly from the original GLSL fragment shader: `snoise2` with permute/mod289, sRGB→OKLab→OKLCH conversion with `unwrapHues`, 3 curtain layers, `smootherstep`, `glow`/`brightness`/`blend`/`wave_height`/`scale`, pointer reach, and premultiplied output dither.

- Manifest: `components/aurora/data/component.json`
- Headers: `include/bamboo/components/aurora/{AuroraTypes,AuroraLogic,AuroraApi}.hpp`

## Props (real React Bits names in snake_case)

| Prop | Type | Default | Note |
| --- | --- | --- | --- |
| `color_stop_1` .. `color_stop_5` | string | `#5227FF`, `#7cff67`, `#5227FF`, `#7cff67`, `#5227FF` | `colorStops` (up to 5); 3 active by default |
| `stop_count` | number | `3` | Number of active stops (1..5) |
| `amplitude` | number | `1` | Curtain wave amplitude |
| `blend` | number | `0.5` | Smoothness of each layer's edge |
| `speed` | number | `1` | Time multiplier (`uTime = time * speed`) |
| `wave_height` | number | `0.45` | Maps React Bits `height` (crest height) |
| `scale` | number | `1` | Noise scale |
| `glow` | number | `0.6` | Curtain glow/softness |
| `brightness` | number | `1` | Final brightness (0..2) |
| `layers` | number | `1` | Layers (1..3) |
| `direction` | string | `"top"` | `top` \| `bottom` (vertical flip) |
| `mouse_interaction` | boolean | `true` | Reach that follows the pointer |
| `intro` | boolean | `true` | 2.4 s reveal |
| `opacity` | number | `1` | Global opacity |
| `light_mode` | boolean | `false` | Output for a light background |
| `width` / `height` / `radius` / `paused` / `paint_hz` | number/bool | `360` / `200` / `0` / `false` / `-1` | BamboUI extension |
| `color_a` / `color_b` / `color_c` | string | `""` | Legacy alias → `color_stop_1..3` if non-empty |
| `intensity` | number | `-1` | Legacy alias → `brightness` if `>= 0` |

## Usage and mapping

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
Mapping from the earlier approximate version: `color_a/b/c → color_stop_1..3`, `intensity → brightness`, `density` removed (React Bits does not have it), `background` removed (the background is transparent unless `light_mode`), `height` (box pixels) → `wave_height` (crest height) + `width/height` for layout.

## Source and license

1:1 port of **React Bits Aurora** — https://reactbits.dev/backgrounds/aurora · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. See [Porting React Bits](../guides/porting-reactbits.md).
