---
title: "Particles (`particles`)"
group: components
order: 309
summary: "Fondo Particles 1:1 de React Bits: nube 3D determinista con proyección focal, parallax/repel/attract, click burst, drift, conexiones y glow, renderizada con Canvas2D nativo. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Read in English](../../en/components/particles.md)

# Particles (`particles`)

Fondo Particles portado 1:1 de [React Bits Particles](https://reactbits.dev/backgrounds/particles) (`src/content/Backgrounds/Particles/Particles.jsx`). `ParticlesState` reproduce el generador determinista `mulberry32` (rechazo en cubo, radios cbrt, colores), la matriz de rotación/bob, `FOCAL = 1/tan(7.5°)`, proyección, hover (parallax/repel/attract), click burst, drift/wrap, twinkle, conexiones y reveal; la UI dibuja cada partícula y conexión con `Canvas2D` (glow radial, círculo/cuadrado/anillo/estrella, shimmer aproximado por partícula).

- Manifiesto: `components/particles/data/component.json`
- Cabeceras: `include/bamboo/components/particles/{ParticlesTypes,ParticlesLogic,ParticlesApi}.hpp`

## Props (nombres y defaults reales de React Bits, en snake_case)

| Prop | Tipo | Default | Nota |
| --- | --- | --- | --- |
| `width` / `height` / `radius` / `opacity` / `paint_hz` / `paused` | número/booleano | `360` / `168` / `0` / `1` / `30` / `false` | Extensión BamboUI |
| `particle_count` | number | `200` | `particleCount` (1..20000) |
| `particle_spread` | number | `10` | `particleSpread` |
| `speed` | number | `0.1` | Velocidad del reloj de animación |
| `particle_colors` | string | `#ffffff` | `particleColors`: lista separada por comas |
| `move_particles_on_hover` / `particle_hover_factor` | boolean/number | `true` / `1` | Interacción con puntero |
| `alpha_particles` | boolean | `false` | Suaviza el borde de partículas |
| `particle_base_size` / `size_randomness` / `camera_distance` | number | `100` / `1` / `20` | Tamaño y cámara |
| `disable_rotation` | boolean | `false` | Desactiva rotación/bob de la nube |
| `shape` | string | `circle` | `circle` \| `square` \| `ring` \| `sparkle` |
| `glow` / `twinkle` / `depth_of_field` | number | `0.5` / `0.3` / `0` | Halo, parpadeo y desenfoque |
| `connections` / `connection_distance` | boolean/number | `false` / `110` | Líneas entre partículas cercanas |
| `hover_effect` / `hover_radius` | string/number | `parallax` / `140` | `parallax` \| `repel` \| `attract` |
| `click_burst` | boolean | `true` | Onda expansiva al click |
| `drift` / `drift_speed` / `variation` | string/number | `none` / `1` / `0` | `none` \| `up` \| `down` \| `forward` y semilla |
| `intro` / `light_mode` | boolean/number | `true` / `0` | Revelado y modo claro (`ink()`) |

## Uso

```cpp
#include <bamboo/components/particles/ParticlesApi.hpp>
auto p = particles::build_with_state({.width = 360, .height = 168,
                                      .particle_colors = "#ffffff,#8b7cff"});
Element el = p.element;
// p.state->set_pointer(x, y, true); p.state->click(x, y);
// p.state->set_now(t); p.state->step(dt); p.state->project();
```

## Rasterizado AA

Las partículas (círculos/elipses/estrellas) y las conexiones (líneas) se emiten al batch instanciado con AA analítico (`InstancedShapes`) mediante cápsulas y elipses SDF; los halos de `glow` usan el gradiente radial de 3 paradas por SDF existente. Ver [Instancing con AA analítico](../guides/instanced-aa.md).

## Fuente y licencia

Port de **React Bits Particles** — https://reactbits.dev/backgrounds/particles · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. El original usa instancing WebGL2 con sprites SDF y un shader de líneas; aquí se conserva la simulación y se rasteriza con primitivas Canvas2D (el shimmer tiene variación temporal por partícula en vez de espacial por píxel y el blur de profundidad se aproxima por tamaño/alpha). Ver [Portar React Bits](../guides/porting-reactbits.md).
