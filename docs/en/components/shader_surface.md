---
title: "Shader Surface (`shader_surface`)"
group: components
order: 300
summary: "GPU quad with a data-driven WGSL preset from `shaders/surfaces/<id>.json + .wgsl`: standard 112-float uniforms (16 slots + pointer_smooth/vel + events/drag + timing), premultiplied alpha_mode, ping-pong multipass state (RGBA8/RGBA16F textures and declarative passes), pointer springs/easing, time/intro/pause control, 1:1 React Bits presets, offscreen with Style/transform/clip-path/radius, local damage, paint_hz, and error placeholder."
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

> 🌐 [Leer en español](../../es/components/shader_surface.md)

# Shader Surface (`shader_surface`)

GPU quad with a data-driven WGSL preset from `shaders/surfaces/<id>.json + .wgsl`: standard 112-float uniforms, ping-pong state textures and declarative passes, events/click/drag, pointer springs, time/intro/pause, offscreen at node size, Style/transform/clip-path/radius, local damage, `paint_hz`, and error placeholder.

- Manifest: `components/shader_surface/data/component.json`
- Public header: `include/bamboo/components/shader_surface/`
- Complete contract guide: [Shader Surfaces](../guides/shader-surfaces.md)

## Manifest props

| Prop | Type | Default |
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
| `time_override` | number | `-1` (local clock) |
| `time_offset` | number | `0` |
| `time_speed` | number | `1` |
| `params` | string | `""` |

## Presets and format

Embedded presets (1:1 React Bits replicas): `aurora`, `plasma`, `orb`, `galaxy`, and `ripple_grid` (see [Shader Surfaces](../guides/shader-surfaces.md)). React Bits backgrounds `dot_grid`, `particles`, and `waves` live as Canvas2D components (`components/{dot_grid,particles,waves}`). Each preset declares in `shaders/surfaces/<id>.json` `entry`, `alpha_mode`, `pointer` (ease or spring with `stiffness`/`damping`/`substeps`), `time` (`speed`/`offset`/`intro_ms`), optionally `state.textures` + `passes`, and `uniforms` (slot 0..15/component, min/max/default). The WGSL receives `SurfaceUniforms` at `@group(0) @binding(0)` (backwards-compatible 92-float prefix + 20 events/time), `surface_tex`/`surface_sampler` at bindings 1/2, and state textures at `3..3+N-1`.

```cpp
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
shadersurface::ShaderSurfaceProps p;
p.preset = "plasma"; p.width = 360; p.height = 180; p.radius = 12;
p.numbers["speed"] = 1.4; p.colors["color"] = "primary";
Element el = shadersurface::build(p);
```
Through the registry, uniform props are passed in `params` as JSON: `{"speed":1.4,"color":"#a6a3b8"}`.

```cpp
// Eventos y tiempo deterministas sobre el estado público:
auto st = shadersurface::make_state(p);
st->click(0.5f, 0.5f, 1.0f);
st->pointer_down(0.2f, 0.3f); st->drag(0.4f, 0.3f); st->pointer_up(0.4f, 0.3f);
st->set_time_override(2.0);   // seek determinista
st->set_paused(true);         // congela dt/física, el override sigue
st->reset_state();            // limpia texturas de estado en el próximo frame
```

The component wires `on_hover_enter/move/leave` and `on_click` to the state; for real drag, the host can chain `on_pointer_down/move/up` on the `Element` and call `pointer_down/drag/pointer_up`.

## Integration and limits

Offscreen `RGBA8Unorm` render at size `rect × scale × resolution_scale`, SDF compositing with radii/clip/clip-path/2D-3D transform/opacity, node filters afterward, screen culling, and local damage by signature (includes events/time/state). Preset/params/state/WGSL errors are logged and show a placeholder with error color. Limits: final target without HDR (RGBA16F/RGBA8 state), user text `surface_tex` fixed white or image from `ImageCache`, state limited to 4 textures and 8 passes, events summarized per frame (last event + summed click strength), and `orb`/`plasma` with the minor pointer-trajectory differences documented in [Porting React Bits](../guides/porting-reactbits.md).
