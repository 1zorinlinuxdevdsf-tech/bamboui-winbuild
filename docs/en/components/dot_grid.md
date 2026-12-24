---
title: "Dot Grid (`dot_grid`)"
group: components
order: 308
summary: "1:1 DotGrid background from React Bits: dot spring mesh with pointer and click waves, implemented with native Canvas2D. Source: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Leer en español](../../es/components/dot_grid.md)

# Dot Grid (`dot_grid`)

DotGrid background ported 1:1 from [React Bits DotGrid](https://reactbits.dev/backgrounds/dotgrid) (`src/content/Backgrounds/DotGrid/DotGrid.jsx`). The spring simulation, neighbor coupling, pointer velocity, click waves, energy, `backOut` intro, and radius/glow calculation are translated from JS to C++ (`DotGridState`) and drawn with native `Canvas2D` (circle/square, velocity stretch, radial halo).

- Manifest: `components/dot_grid/data/component.json`
- Headers: `include/bamboo/components/dot_grid/{DotGridTypes,DotGridLogic,DotGridApi}.hpp`
- Testable pure logic: `components/dot_grid/logic/logic.cpp`

## Props (real React Bits names and defaults, in snake_case)

| Prop | Type | Default | Note |
| --- | --- | --- | --- |
| `width` / `height` / `radius` / `opacity` | number | `360` / `168` / `0` / `1` | BamboUI extension for the layout box |
| `paint_hz` / `paused` | number / boolean | `60` / `false` | BamboUI cadence extension |
| `dot_size` | number | `5` | React Bits `dotSize` |
| `gap` | number | `18` | React Bits `gap` |
| `base_color` / `active_color` | string | `#3a3446` / `#ffffff` | React Bits `baseColor` / `activeColor` |
| `proximity` | number | `140` | Pointer drag radius |
| `strength` | number | `1` | Velocity drive strength |
| `bounce` / `tension` / `return_duration` | number | `0.6` / `0.4` / `0.8` | Spring and coupling physics |
| `shock_radius` / `shock_strength` | number | `320` / `5` | Click shockwave |
| `swell` / `stretch` / `glow` | number | `0.8` / `0.5` / `0.5` | Energy scale, stretch, and halo |
| `shape` | string | `circle` | `circle` \| `square` |
| `fade` | number | `0` | Soft edge mask |
| `intro` / `mouse_interaction` / `click_shock` | boolean | `true` | `backOut` intro, pointer interaction, and click |

## Usage

```cpp
#include <bamboo/components/dot_grid/DotGridApi.hpp>
auto built = dotgrid::build_with_state({.width = 360, .height = 168});
// built.state->set_pointer(x, y, true); built.state->click(x, y);
// built.state->set_now(t); built.state->step(dt);
Element el = built.element;
```

The element registers hover/click callbacks to feed `set_pointer`/`click`; the animated `Canvas2D` callback advances the simulation and redraws each tick.

## Source and license

Port of **React Bits DotGrid** — https://reactbits.dev/backgrounds/dotgrid · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. The original render uses an instanced shader with rounded-rect SDF and exponential halo; here bodies (circles/ellipses) are rasterized with the **instanced analytic AA batch** (`bamboo::gpu::InstancedShapes`, SDF + `fwidth` coverage), squares use the rounded-rect SDF, and halos use a 3-stop radial gradient per SDF (see [Instancing with analytic AA](../guides/instanced-aa.md) and [Porting React Bits](../guides/porting-reactbits.md)).
