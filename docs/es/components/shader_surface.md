---
title: "Shader Surface (`shader_surface`)"
group: components
order: 300
summary: "Quad GPU con un preset WGSL data-driven de `shaders/surfaces/<id>.json + .wgsl`: uniforms estándar de 112 floats (16 slots + pointer_smooth/vel + eventos/drag + timing), alpha_mode premultiplied, estado multipase ping-pong (texturas RGBA8/RGBA16F y pases declarativos), muelles/easing de puntero, control de tiempo/intro/pausa, presets 1:1 de React Bits, offscreen con Style/transform/clip-path/radius, daño local, paint_hz y placeholder de error."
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

> 🌐 [Read in English](../../en/components/shader_surface.md)

# Shader Surface (`shader_surface`)

Quad GPU con un preset WGSL data-driven de `shaders/surfaces/<id>.json + .wgsl`: uniforms estándar de 112 floats, texturas de estado ping-pong y pases declarativos, eventos/click/drag, muelles de puntero, tiempo/intro/pausa, offscreen al tamaño del nodo, Style/transform/clip-path/radius, daño local, `paint_hz` y placeholder de error.

- Manifiesto: `components/shader_surface/data/component.json`
- Cabecera pública: `include/bamboo/components/shader_surface/`
- Guía completa del contrato: [Shader Surfaces](../guides/shader-surfaces.md)

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `preset` | string | `"aurora"` |
| `texture` | string | `""` |
| `width` | number | `320` |
| `height` | number | `180` |
| `radius` | number | `0` |
| `opacity` | number | `1` |
| `resolution_scale` | number | `-1` |
| `paint_hz` | number | `-1` |
| `paused` | boolean | `false` |
| `pointer_follow` | boolean | `false` |
| `time_override` | number | `-1` (reloj local) |
| `time_offset` | number | `0` |
| `time_speed` | number | `1` |
| `params` | string | `""` |

## Presets y formato

Presets embebidos (réplicas 1:1 de React Bits): `aurora`, `plasma`, `orb`, `galaxy` y `ripple_grid` (ver [Shader Surfaces](../guides/shader-surfaces.md)). Los fondos `dot_grid`, `particles` y `waves` de React Bits viven como componentes Canvas2D (`components/{dot_grid,particles,waves}`). Cada preset declara en `shaders/surfaces/<id>.json` `entry`, `alpha_mode`, `pointer` (ease o spring con `stiffness`/`damping`/`substeps`), `time` (`speed`/`offset`/`intro_ms`), opcionalmente `state.textures` + `passes`, y `uniforms` (slot 0..15/component, min/max/default). El WGSL recibe `SurfaceUniforms` en `@group(0) @binding(0)` (prefijo retrocompatible de 92 floats + 20 de eventos/tiempo), `surface_tex`/`surface_sampler` en bindings 1/2 y las texturas de estado en `3..3+N-1`.

```cpp
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
shadersurface::ShaderSurfaceProps p;
p.preset = "plasma"; p.width = 360; p.height = 180; p.radius = 12;
p.numbers["speed"] = 1.4; p.colors["color"] = "primary";
Element el = shadersurface::build(p);
```
En el registro las props uniformes se pasan en `params` como JSON: `{"speed":1.4,"color":"#a6a3b8"}`.

```cpp
// Eventos y tiempo deterministas sobre el estado público:
auto st = shadersurface::make_state(p);
st->click(0.5f, 0.5f, 1.0f);
st->pointer_down(0.2f, 0.3f); st->drag(0.4f, 0.3f); st->pointer_up(0.4f, 0.3f);
st->set_time_override(2.0);   // seek determinista
st->set_paused(true);         // congela dt/física, el override sigue
st->reset_state();            // limpia texturas de estado en el próximo frame
```

El componente conecta `on_hover_enter/move/leave` y `on_click` al estado; para drag real el host puede encadenar `on_pointer_down/move/up` sobre el `Element` y llamar a `pointer_down/drag/pointer_up`.

## Integración y límites

Render offscreen `RGBA8Unorm` del tamaño `rect × scale × resolution_scale`, composición por SDF con radios/clip/clip-path/transform 2D-3D/opacidad, filtros del nodo después, culling por pantalla y daño local por firma (incluye eventos/tiempo/estado). Errores de preset/params/estado/WGSL se registran y muestran placeholder con color de error. Límites: target final sin HDR (estado RGBA16F/RGBA8), texto de usuario `surface_tex` fija blanca o imagen de `ImageCache`, estado limitado a 4 texturas y 8 pases, eventos resumidos por frame (último evento + fuerza de click sumada), y `orb`/`plasma` con las diferencias menores de trayectoria del puntero documentadas en [Portar React Bits](../guides/porting-reactbits.md).
