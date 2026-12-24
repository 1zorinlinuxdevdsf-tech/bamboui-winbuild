---
title: "Shader Surfaces (data-driven WGSL presets)"
group: guides
order: 171
summary: "shader_surface component and shaders/surfaces/<id>.json + .wgsl format: standard 112-float uniforms (params[16], pointer_smooth, pointer_vel, event/event_state, drag, timing), alpha_mode, ping-pong multipass state (RGBA8/RGBA16F textures, declarative passes, and final render), pointer/click/drag events, declarative springs, time/intro control by manifest and API, and error placeholders. 1:1 React Bits presets."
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

> 🌐 [Leer en español](../../es/guides/shader-surfaces.md)

# Shader Surfaces

`shader_surface` paints a quad in the node's rect with a WGSL shader that lives as data in `shaders/surfaces/<id>.json` + `<id>.wgsl` (or the `.wgsl` named in `"shader"`). CMake (`cmake/BambooShaders.cmake`) validates and embeds both; the runtime (`ShaderSurfaceLibrary`, `src/render/shader_surface_library.cpp`) loads them and can reload them from disk when their content changes (`poll_assets()`).

Included presets are **1:1 replicas of real React Bits backgrounds** (MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz): `aurora`, `plasma`, `orb`, `galaxy`, and `ripple_grid`. `dot_grid`, `particles`, and `waves` backgrounds are implemented as Canvas2D components with the same state math; see [Porting React Bits](porting-reactbits.md).

## Preset format

```json
{
  "id": "probe",
  "schema": 1,
  "name": "Probe",
  "description": "…",
  "attribution": "React Bits … — https://reactbits.dev/...",
  "license": "MIT + Commons Clause License Condition v1.0 (Copyright (c) 2026 David Haz)",
  "alpha_mode": "premultiplied",
  "resolution_scale": 0.75,
  "paint_hz": 60,
  "pointer": {
    "interactive": true,
    "mode": "spring",
    "stiffness": 40.0,
    "damping": 11.0,
    "substeps": 4,
    "ease": 0.25,
    "enter_ease": 0.25,
    "leave_ease": 0.5
  },
  "time": { "speed": 1.0, "offset": 0.0, "intro_ms": 1600 },
  "state": {
    "textures": [
      { "name": "sim", "format": "rgba16float", "filter": "nearest",
        "wrap": "clamp", "width": 4, "height": 1, "init": "zero" }
    ]
  },
  "passes": [
    { "id": "sim", "target": "sim", "blend": "none", "clear": false,
      "entry": { "vertex": "vs_sim", "fragment": "fs_sim" } }
  ],
  "entry": { "vertex": "vs_main", "fragment": "fs_main" },
  "uniforms": {
    "speed": { "type": "number", "default": 1.0, "min": 0.0, "max": 6.0, "slot": 7, "component": 0 },
    "color": { "type": "color", "default": "#a6a3b8", "slot": 0, "component": 0 }
  }
}
```

Validation (CMake and runtime parser, with clear path and reason):

- `id` = file name and `[a-z][a-z0-9_]*` pattern; `schema` must be `1`.
- `name`, `description`, `attribution`, and `license` are mandatory (attribution non-empty). Optional `shader` points to a sibling `.wgsl` (default `<id>.wgsl`).
- `entry.vertex`/`entry.fragment` must exist as `fn <entry>(` in the WGSL. Each `passes[].entry` is validated the same (vertex is optional and falls back to `vs_main`; `fragment` is mandatory).
- `resolution_scale` in `[0.125, 4]`; `paint_hz >= 0`.
- Optional `alpha_mode`: `straight` (default) or `premultiplied` (React Bits emits premultiplied RGB; the compositor does not multiply it twice).
- Optional `pointer`: `{ "interactive": bool, "mode": "ease"|"spring", "ease": s, "enter_ease": s, "leave_ease": s }`. `ease`/`enter_ease`/`leave_ease` are time constants in seconds (0 = snap) and govern position smoothing (in ease mode) and presence. In `spring` mode `stiffness > 0` and `damping >= 0` are mandatory, and optional `substeps` is an integer 1..16 (default 4). The runtime integrates a semi-implicit spring with `dt` clamped to 0.05 s toward the normalized pointer (or toward `(0.5, 0.5)` when the pointer leaves) and exposes position/velocity.
- Optional `time`: `{ "speed": [0, 16], "offset": s, "intro_ms": [0, 600000] }`. The local clock starts at 0 when the surface is created; `u.time = clock_local * time.speed * time_speed * speed + offset + time_offset`.
- Optional `state`: `{ "textures": [ … ] }` with 1..4 textures. Each: unique `name` matching `[a-z][a-z0-9_]*`; `format` `rgba16float` (default) or `rgba8`; `filter` `nearest` (default) or `linear`; `wrap` `clamp` (default), `repeat`, or `mirror`; fixed `width`/`height` integers 1..2048 **or** `width_scale`/`height_scale` in `(0, 4]` relative to the final target (not mixed in the same texture); `init` `zero` (default) or `one`.
- Optional `passes` (requires `state`; maximum 8): each pass `{ unique id, target (declared state texture), blend: none|alpha|premultiplied|additive, clear: bool, entry: {vertex, fragment} }`. They run in order before the final pass (root `entry`), which writes the node's RGBA8 target.
- `uniforms`: each entry `type` (`number` or `color`), `default`, `slot` 0..15, `component` 0..3; no overlaps; hex colors with component 0; `min`/`max` validate ranges.

### Standard uniforms (448-byte / 112-float block)

All WGSL (final pass and state pass) receive the same block at `@group(0) @binding(0)`. The 368-byte (92-float) prefix is backwards-compatible with old presets declaring only those fields:

```wgsl
struct SurfaceUniforms {
    resolution: vec2<f32>,          // tamaño del target offscreen final en px
    rect_size: vec2<f32>,           // tamaño lógico del nodo
    time: f32,                      // segundos efectivos (clock local * time.speed * time_speed + offsets)
    scale: f32,                     // escala de dispositivo del frame
    pointer: vec2<f32>,             // puntero crudo local en px lógicos (-10000 si fuera)
    colors: array<vec4<f32>, 4>,    // theme: bg, surface, fg, primary
    params: array<vec4<f32>, 16>,   // parámetros del usuario empaquetados por slot
    pointer_smooth: vec4<f32>,      // x,y normalizados (0..1), z presencia 0..1, w inside 0/1
    pointer_vel: vec4<f32>,         // xy velocidad normalizada/s, z rapidez, w 0
    event: vec4<f32>,               // xy posición normalizada del evento del frame, z fuerza del click (0 si no hay), w tipo (0 none,1 click,2 down,3 up,4 move,5 drag,6 cancel)
    event_state: vec4<f32>,         // xy último click normalizado, z edad del click (s, -1 si nunca), w contador de clicks
    drag: vec4<f32>,                // xy posición del arrastre normalizada, z activo 0/1, w distancia acumulada
    timing: vec4<f32>,              // x edad de intro (s), y dt del frame (s), z progreso intro 0..1, w velocidad de tiempo efectiva
};
@group(0) @binding(1) var surface_tex: texture_2d<f32>; // textura blanca 1x1 por defecto
@group(0) @binding(2) var surface_sampler: sampler;
// Bindings 3..3+N-1 (en orden de state.textures) = texturas de estado:
@group(0) @binding(3) var state0_tex: texture_2d<f32>;
```

State passes and the final pass share layout/bind group: the state pass reads state textures **from the previous frame** (or already updated by earlier passes in the same frame) and writes to the ping-pong twin texture; textures are cleared to `init` when created, when resized (destroyed and recreated), or after `reset_state()`. Bind groups are cached by state parity, pass, and input view combination: in steady state no new GPU objects are created per frame.

The standard vertex shader `vs_main(@builtin(vertex_index))` draws a fullscreen triangle; `fs_main` returns RGBA color according to `alpha_mode`. `params[slot][component]` is filled from manifest defaults and validated overrides (numbers clamped to `[min,max]`, hex colors or theme tokens `bg/surface/surface_alt/fg/fg_muted/border/primary/primary_fg/danger/success`).

## Events, springs, and time (public API)

`ShaderSurfaceState` (`include/bamboo/components/shader_surface/ShaderSurfaceApi.hpp`) is a `CustomPaintSource` with thread-safe mutable state for interaction/time:

```cpp
auto state = shadersurface::make_state(props);   // props.preset = "orb", etc.
state->click(0.5f, 0.5f, 1.0f);                  // evento click (coords normalizadas 0..1)
state->pointer_move(0.2f, 0.3f);
state->pointer_down(0.2f, 0.3f);
state->drag(0.4f, 0.3f);                         // arrastre continuo + travel acumulado
state->pointer_up(0.4f, 0.3f);
state->push_event(SurfaceEvent{SurfaceEventKind::Click, 0.5f, 0.5f, 1.0f, /*time*/ -1.0});
state->set_time_override(2.5);                   // reloj local determinista (seek)
state->set_time_offset(0.2); state->set_time_speed(0.5f);
state->set_paused(true);                         // congela dt/física; el override sigue haciendo seek
state->restart_intro();                          // reintroduce el intro desde el reloj actual
state->reset_state();                            // limpia las texturas de estado en el próximo frame
```

- Queued events are consumed once on the surface's next rendered frame. `event.z` carries that frame's click strength; `event_state` keeps position/age/counter; `drag` keeps position, active flag, and accumulated distance. Multiple clicks on different frames increment the counter; multiple in the same frame sum strength.
- The `shader_surface` component wires its hover and click callbacks (`on_hover_enter/move/leave`, `on_click`) to `set_pointer_hint`/`click`. A host can chain `on_pointer_down/move/up` on the `Element` to inject real drag with the same API.
- The local clock starts at 0 when state is created (does not depend on host uptime): React Bits `intro`s play when the surface mounts. `set_time_override` replaces the local clock absolutely; `set_time_offset`/`set_time_speed` and the manifest `time` block combine into `u.time` and `timing.w`.
- Added manifest props: `time_override` (default -1 = host clock), `time_offset` (0), `time_speed` (1). `paused` also freezes state pass physics (`dt = 0`).

State pass example (WGSL contract):

```wgsl
@group(0) @binding(3) var sim_tex: texture_2d<f32>;
struct SimOut { @builtin(position) pos: vec4<f32> };
@vertex fn vs_sim(@builtin(vertex_index) vid: u32) -> SimOut {
    var p = array<vec2<f32>, 3>(vec2<f32>(-1.0, -1.0), vec2<f32>(3.0, -1.0), vec2<f32>(-1.0, 3.0));
    var out: SimOut;
    out.pos = vec4<f32>(p[vid], 0.0, 1.0);
    return out;
}
@fragment fn fs_sim(in: SimOut) -> @location(0) vec4<f32> {
    let prev = textureLoad(sim_tex, vec2<i32>(0, 0), 0);
    let dt = u.timing.y;
    let clicked = select(0.0, u.event.z, u.event.w > 0.5 && u.event.w < 1.5);
    return vec4<f32>(prev.x * exp(-dt * 4.0) + clicked, 0.0, 0.0, 0.0);
}
```

## Included presets (1:1 React Bits)

| Id | React Bits source | WGSL / state technique | Key defaults |
| --- | --- | --- | --- |
| `aurora` | Backgrounds/Aurora | Exact `snoise2`, OKLCH stops (up to 5), 3 layers, blend/glow/brightness, pointer; `timing.z` for 2.4 s intro | `colorStops=['#5227FF','#7cff67','#5227FF']`, `amplitude=1`, `blend=.5`, `height=.45`, `speed=1`, `glow=.6`, `layers=1` |
| `plasma` | Backgrounds/Plasma | 60-step raymarch volume + composite fused; declarative pointer spring 40/11; heat/presence with `enter_ease=.25`/`leave_ease=.5` | `color='#a6a3b8'`, `scale=1`, `twist=1`, `wave=1`, `softness=.5`, `shine=1`, `grain=.04` |
| `orb` | Backgrounds/Orb | `snoise3`, `light1/light2`, `draw()`, `toPlane()` 3D tilt; pointer spring 70/7; **2×1 sim pass** with pulse/pulseSpeed/echo/kick + swirl/orbit/rotation/hover: click `pulseSpeed += 0.9`, `kick=2.2`, `echo=0`; `click_pulse` param | `colors=['#9c43fe','#4cc2e9','#101499']`, `size=1`, `glow=1`, `bleed=1`, `wobble=1`, `highlight=1`, `trail=1`, `click_pulse=1` |
| `galaxy` | Backgrounds/Galaxy | `Hash21`, `Star`/`StarLayer` 2..8 layers, pointer repulsion, optional palette, twinkle; **1×1 sim pass** with depth and boost: click `clickWarp` adds +1 (cap 1.6) and decays `exp(-1.3 dt)`; 2.2 s intro boost | `focal=[.5,.5]`, `rotation=[1,0]`, `starSpeed=.5`, `density=1`, `hueShift=140`, `glowIntensity=.3`, `layers=4`, `click_warp=1` |
| `ripple_grid` | Backgrounds/RippleGrid | SDF grid lines/dots/cross, perspective tilt; **13×1 sim pass** (12 ripples `x,y,age,strength` + pointer/travel/auto control): persistent clicks and drag with lifetime `9/ripple_speed`, scheduled auto-ripples, intro; `click_ripple` param | `color='#ffffff'`, `cellSize=48`, `lineWidth=1`, `glow=.6`, `rippleInterval=2.6`, `fade=.5`, `click_ripple=1` |

Each manifest includes `attribution`/`license` with the exact React Bits source file and URL. Shaders carry the same attribution header and translation comments.

## `shader_surface` component

Manifest props: `preset` (default `aurora`), `texture` (optional image path, bound to `surface_tex`), `width`, `height`, `radius`, `opacity`, `resolution_scale` (`<0` uses the manifest), `paint_hz` (`<0` uses the manifest), `paused`, `pointer_follow`, `time_override` (-1 = host clock), `time_offset`, `time_speed`, `params` (JSON string with overrides, e.g., `{"speed":1.2,"color_stop_1":"primary"}`).

```cpp
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
using namespace bamboo;

shadersurface::ShaderSurfaceProps p;
p.preset = "orb";
p.width = 360; p.height = 180; p.radius = 12;
p.numbers["speed"] = 1.0;
p.colors["color_1"] = "#9c43fe";
Element el = shadersurface::build(p);
// o por registro:
Element reg = ui.components().create("shader_surface", ui,
    Props{}.set("preset", "aurora").set("params", "{\"speed\":1.0}"));
```

Public API (`include/bamboo/components/shader_surface/`): `ShaderSurfaceTypes.hpp` (manifest/parsing, `SurfaceEvent`, `PointerConfig`, `TimeConfig`, `ShaderSurfaceControls`), `ShaderSurfaceLibrary.hpp` (`library()`, `presets()`, `find()`, `reload_if_changed()`, `poll_assets()`), `ShaderSurfaceApi.hpp` (`ShaderSurfaceProps`, `ShaderSurfaceState`, `make_state()`, `build()`, `attach()`, `parse_params_json()`, events/time/state API).

## Real integration with the renderer

- State is a `CustomPaintSource` (`kind == ShaderSurface`) attached to `Node::custom_paint`. In `Renderer::paint()` an `EffectKind::CustomSurface` barrier is emitted before children, with geometry, opacity, transform, `clip_path`, radii, and clip captured in the `BlurOp`.
- `Renderer::execute_custom_surface_op()` uses a GPU plan cached per node/state (`src/render/shader_surface_gpu.*`): compiles WGSL once, creates ping-pong state textures and per-pass pipelines with `PipelineCache`, runs state passes and the final pass in the same encoder, and composites the RGBA8 target with `shaders/surface.wgsl` (radius SDF, clip-path, projected 2D/3D transform, and opacity). `alpha_mode: premultiplied` enables the premultiplied composition flag.
- `src/render/shader_surface_runtime.*` (no GPU) consumes events/springs/time and packs the 112-float block deterministically (host clock or override, clamped `dt`, spring substeps).
- **Culling / local damage**: offscreen/clipped nodes emit no barrier; the snapshot includes `content_signature(now)` (manifest hash, params, `resolution_scale`, time controls/events, and tick quantized to `paint_hz`). Event/time changes invalidate damage of the node rect.
- **paint_hz / pause**: `animated()` is `paint_hz > 0 && !paused`; the renderer schedules `m_next_animation_time = now + 1/hz`. `pointer.interactive`/`uses_pointer()` reschedule repaint on pointer movement.
- **Errors**: unknown preset or invalid parameter fails in `make_state()`; invalid state/passes/WGSL fail in `ShaderSurfaceGpuPlan::init()` and paint a colored placeholder (`theme.danger`), logging `diagnostics()` once.
- **Zero cost with no surfaces**: without nodes carrying `custom_paint`, no surface pipelines or buffers are created.

## Adding a preset

1. Create `shaders/surfaces/<id>.json` and `<id>.wgsl` with `vs_main`/`fs_main` and the `SurfaceUniforms` block (112 floats if you use events/time; the 92 prefix is enough for stateless presets).
2. Declare `uniforms` (unique slots/components 0..15), `attribution`/`license`, `alpha_mode`, `pointer` (ease or spring), and `time`. If the effect needs memory, add `state.textures` and `passes` with their own WGSL entries; state bindings are `3..3+N-1` in declared order.
3. Rebuild (CMake reruns configure when files change and validates the schema). With the window open, `poll_assets()` reloads disk changes if their hash changes.

## Honest limits

- The final pass writes to `RGBA8Unorm`; state textures can be `RGBA16Float` or `RGBA8Unorm`, but there are no HDR targets or MSAA (coverage is SDF/pixel).
- The pass chain is fullscreen without intra-pass feedback: a pass writing `target` reads the previous version (ping-pong); you cannot read the texture being written in the same pass.
- Events are consumed once per rendered frame; if the surface does not repaint (e.g., `paint_hz = 0`), events stay queued until the next paint. Coincident events in one frame are summarized as the last event + summed click strength.
- Uniforms do not expose user buffer bindings or extra textures besides `surface_tex` and the 4 state textures.
- `pointer` in `spring` mode moves the normalized pointer; in `orb`, `reach` is derived from the smoothed pointer instead of a separate spring over the original `reach` vector (same 70/7 and same hover zone, minor trajectory difference). In `plasma`, `heatX/heatY` uses the smoothed pointer instead of the original instant follow with constant 8; yaw/pitch are the exact 40/11 spring.
- `ripple_grid` with `autoRipple: random` is treated as center (numeric manifest `auto_ripple` 0/1); click/drag ripples persist until `9/ripple_speed` s.
