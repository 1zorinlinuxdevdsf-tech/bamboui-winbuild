---
title: "Waves (`waves`)"
group: components
order: 310
summary: "1:1 Waves background from React Bits: lines with Perlin twist, 2D spring field with pointer/click waves, Catmull-Rom/tanh sampling and reveal, drawn with Canvas2D. Source: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Leer en español](../../es/components/waves.md)

# Waves (`waves`)

Waves background ported 1:1 from [React Bits Waves](https://reactbits.dev/backgrounds/waves) (`src/content/Backgrounds/Waves/Waves.jsx`). `WavesState` translates the `perlin` with hash gradients, the `wave()` deformation (amplitude/twist/frequency/drift), the 2D spring field (`CELL=12`, `STEP=4`, pointer-velocity drive, click ripples with `RIPPLE_SPEED=640`, `RIPPLE_WIDTH=64`, `RIPPLE_IMPULSE`), Catmull-Rom sampling with `tanh` limit, and the intro reveal. The UI rebuilds the path per line and paints it with `Canvas2D` as a filled polygon ribbon (base color `0.62`, energy accents, and dashed overlay) to keep continuous 1 px lines.

- Manifest: `components/waves/data/component.json`
- Headers: `include/bamboo/components/waves/{WavesTypes,WavesLogic,WavesApi}.hpp`

## Props (real React Bits names and defaults, in snake_case)

| Prop | Type | Default |
| --- | --- | --- |
| `width` / `height` / `radius` / `opacity` / `paint_hz` / `paused` | BamboUI extension | `360` / `168` / `0` / `1` / `30` / `false` |
| `line_color` / `accent_color` / `background_color` | string | `#ffffff` / `""` / `transparent` |
| `line_style` | string | `solid` (`solid` \| `dashed`) |
| `spacing` / `line_width` / `rotation` | number | `10` / `1` / `0` |
| `amplitude` / `scale` / `twist` / `speed` / `variation` | number | `32` / `1` / `1` / `1` / `0` |
| `mouse_interaction` / `mouse_radius` / `mouse_strength` | bool/number | `true` / `175` / `1` |
| `bounce` / `return_duration` | number | `0.5` / `1.4` |
| `click_ripple` / `intro` / `fade` / `light_mode` | bool/number | `true` / `true` / `0` / `0` |

## Usage

```cpp
#include <bamboo/components/waves/WavesApi.hpp>
auto w = waves::build_with_state({.width = 360, .height = 168,
                                  .line_color = "#ffffff", .accent_color = "#8b7cff"});
Element el = w.element; // hover/click conectados a set_pointer/click
```

## AA rasterization

Base ribbons (polygons with >8 points) use the existing triangulation with AA edge mask; energy segments and dashed lines are emitted as AA capsules per segment in the instanced batch (`InstancedShapes`). See [Instancing with analytic AA](../guides/instanced-aa.md).

## Source and license

Port of **React Bits Waves** — https://reactbits.dev/backgrounds/waves · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. The original draws instanced ribbons with AA coverage and per-vertex alpha; BamboUI draws Canvas2D polygon ribbons with the same path and overlays hot segments with the accent color (`dashed` style is approximated by segments and edge `fade` is not applied; see [Porting React Bits](../guides/porting-reactbits.md)).
