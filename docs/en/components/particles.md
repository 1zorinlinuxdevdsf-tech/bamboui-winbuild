---
title: "Particles (`particles`)"
group: components
order: 309
summary: "1:1 Particles background from React Bits: deterministic 3D cloud with focal projection, parallax/repel/attract, click burst, drift, connections and glow, rendered with native Canvas2D. Source: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Leer en español](../../es/components/particles.md)

# Particles (`particles`)

Particles background ported 1:1 from [React Bits Particles](https://reactbits.dev/backgrounds/particles) (`src/content/Backgrounds/Particles/Particles.jsx`). `ParticlesState` reproduces the deterministic `mulberry32` generator (cube rejection, cbrt radii, colors), rotation/bob matrix, `FOCAL = 1/tan(7.5°)`, projection, hover (parallax/repel/attract), click burst, drift/wrap, twinkle, connections, and reveal; the UI draws each particle and connection with `Canvas2D` (radial glow, circle/square/ring/star, per-particle approximate shimmer).

- Manifest: `components/particles/data/component.json`
- Headers: `include/bamboo/components/particles/{ParticlesTypes,ParticlesLogic,ParticlesApi}.hpp`

## Props (real React Bits names and defaults, in snake_case)

| Prop | Type | Default | Note |
| --- | --- | --- | --- |
| `width` / `height` / `radius` / `opacity` / `paint_hz` / `paused` | number/boolean | `360` / `168` / `0` / `1` / `30` / `false` | BamboUI extension |
| `particle_count` | number | `200` | `particleCount` (1..20000) |
| `particle_spread` | number | `10` | `particleSpread` |
| `speed` | number | `0.1` | Animation clock speed |
| `particle_colors` | string | `#ffffff` | `particleColors`: comma-separated list |
| `move_particles_on_hover` / `particle_hover_factor` | boolean/number | `true` / `1` | Pointer interaction |
| `alpha_particles` | boolean | `false` | Softens particle edges |
| `particle_base_size` / `size_randomness` / `camera_distance` | number | `100` / `1` / `20` | Size and camera |
| `disable_rotation` | boolean | `false` | Disables cloud rotation/bob |
| `shape` | string | `circle` | `circle` \| `square` \| `ring` \| `sparkle` |
| `glow` / `twinkle` / `depth_of_field` | number | `0.5` / `0.3` / `0` | Halo, twinkle, and blur |
| `connections` / `connection_distance` | boolean/number | `false` / `110` | Lines between nearby particles |
| `hover_effect` / `hover_radius` | string/number | `parallax` / `140` | `parallax` \| `repel` \| `attract` |
| `click_burst` | boolean | `true` | Click shockwave |
| `drift` / `drift_speed` / `variation` | string/number | `none` / `1` / `0` | `none` \| `up` \| `down` \| `forward` and seed |
| `intro` / `light_mode` | boolean/number | `true` / `0` | Reveal and light mode (`ink()`) |

## Usage

```cpp
#include <bamboo/components/particles/ParticlesApi.hpp>
auto p = particles::build_with_state({.width = 360, .height = 168,
                                      .particle_colors = "#ffffff,#8b7cff"});
Element el = p.element;
// p.state->set_pointer(x, y, true); p.state->click(x, y);
// p.state->set_now(t); p.state->step(dt); p.state->project();
```

## AA rasterization

Particles (circles/ellipses/stars) and connections (lines) are emitted into the instanced analytic AA batch (`InstancedShapes`) via SDF capsules and ellipses; `glow` halos use the existing 3-stop radial gradient per SDF. See [Instancing with analytic AA](../guides/instanced-aa.md).

## Source and license

Port of **React Bits Particles** — https://reactbits.dev/backgrounds/particles · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. The original uses WebGL2 instancing with SDF sprites and a line shader; here the simulation is preserved and rasterized with Canvas2D primitives (shimmer has per-particle temporal variation instead of per-pixel spatial variation, and depth blur is approximated by size/alpha). See [Porting React Bits](../guides/porting-reactbits.md).
