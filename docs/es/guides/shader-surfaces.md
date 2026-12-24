---
title: "Shader Surfaces (presets WGSL data-driven)"
group: guides
order: 171
summary: "Componente shader_surface y formato shaders/surfaces/<id>.json + .wgsl: uniforms estándar de 112 floats (params[16], pointer_smooth, pointer_vel, event/event_state, drag, timing), alpha_mode, estado multipase ping-pong (texturas RGBA8/RGBA16F, pases declarativos y render final), eventos de puntero/click/drag, muelles declarativos, control de tiempo/intro por manifiesto y API, y placeholders de error. Presets 1:1 de React Bits."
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

> 🌐 [Read in English](../../en/guides/shader-surfaces.md)

# Shader Surfaces

`shader_surface` pinta un quad en el rect del nodo con un shader WGSL que vive como dato en `shaders/surfaces/<id>.json` + `<id>.wgsl` (o el `.wgsl` indicado en `"shader"`). CMake (`cmake/BambooShaders.cmake`) valida y embebe ambos; el runtime (`ShaderSurfaceLibrary`, `src/render/shader_surface_library.cpp`) los carga y puede recargarlos desde disco al cambiar su contenido (`poll_assets()`).

Los presets incluidos son **réplicas 1:1 de fondos reales de React Bits** (MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz): `aurora`, `plasma`, `orb`, `galaxy` y `ripple_grid`. Los fondos `dot_grid`, `particles` y `waves` se implementan como componentes Canvas2D con la misma matemática de estado; ver [Portar React Bits](porting-reactbits.md).

## Formato del preset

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

Validación (CMake y parser runtime, con ruta y motivo claros):

- `id` = nombre del fichero y patrón `[a-z][a-z0-9_]*`; `schema` debe ser `1`.
- `name`, `description`, `attribution` y `license` son obligatorios (atribución no vacía). `shader` opcional apunta a un `.wgsl` hermano (default `<id>.wgsl`).
- `entry.vertex`/`entry.fragment` deben existir como `fn <entry>(` en el WGSL. Cada pase de `passes[].entry` se valida igual (el vértice es opcional y cae a `vs_main`; `fragment` es obligatorio).
- `resolution_scale` en `[0.125, 4]`; `paint_hz >= 0`.
- `alpha_mode` opcional: `straight` (default) o `premultiplied` (React Bits emite RGB premultiplicado; el compositor no lo multiplica dos veces).
- `pointer` opcional: `{ "interactive": bool, "mode": "ease"|"spring", "ease": s, "enter_ease": s, "leave_ease": s }`. `ease`/`enter_ease`/`leave_ease` son constantes de tiempo en segundos (0 = snap) y gobiernan el suavizado de posición (en modo ease) y de presencia. En modo `spring` son obligatorios `stiffness > 0` y `damping >= 0`, y `substeps` opcional es un entero 1..16 (default 4). El runtime integra un muelle semi-implícito con `dt` acotado a 0.05 s hacia el puntero normalizado (o hacia `(0.5, 0.5)` cuando el puntero sale) y expone posición/velocidad.
- `time` opcional: `{ "speed": [0, 16], "offset": s, "intro_ms": [0, 600000] }`. El reloj local empieza en 0 al crear la superficie; `u.time = clock_local * time.speed * time_speed * speed + offset + time_offset`.
- `state` opcional: `{ "textures": [ … ] }` con 1..4 texturas. Cada una: `name` patrón `[a-z][a-z0-9_]*` único; `format` `rgba16float` (default) o `rgba8`; `filter` `nearest` (default) o `linear`; `wrap` `clamp` (default), `repeat` o `mirror`; tamaño fijo `width`/`height` enteros 1..2048 **o** `width_scale`/`height_scale` en `(0, 4]` relativos al target final (no se mezclan en la misma textura); `init` `zero` (default) o `one`.
- `passes` opcional (exige `state`; máximo 8): cada pase `{ id único, target (textura de estado declarada), blend: none|alpha|premultiplied|additive, clear: bool, entry: {vertex, fragment} }`. Se ejecutan en orden antes del pase final (`entry` raíz), que escribe el target RGBA8 del nodo.
- `uniforms`: cada entrada `type` (`number` o `color`), `default`, `slot` 0..15, `component` 0..3; sin solapes; colores hex con component 0; `min`/`max` validan rangos.

### Uniforms estándar (bloque de 448 bytes / 112 floats)

Todos los WGSL (pase final y pase de estado) reciben el mismo bloque en `@group(0) @binding(0)`. El prefijo de 368 bytes (92 floats) es retrocompatible con presets antiguos que declaren solo esos campos:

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

Los pases de estado y el pase final comparten el layout/bind group: el pase de estado lee las texturas de estado **del frame anterior** (o las ya actualizadas por pases previos del mismo frame) y escribe en la textura gemela del ping-pong; las texturas se limpian a `init` al crearse, al cambiar de tamaño (se destruyen y recrean) o tras `reset_state()`. Los bind groups se cachean por combinación de paridad de estado, pase y vista de entrada: en régimen no se crean objetos GPU nuevos por frame.

El vertex shader estándar `vs_main(@builtin(vertex_index))` dibuja un triángulo fullscreen; `fs_main` devuelve el color RGBA según `alpha_mode`. `params[slot][component]` se llena con los defaults del manifiesto y los overrides validados (números clampeados a `[min,max]`, colores hex o tokens de tema `bg/surface/surface_alt/fg/fg_muted/border/primary/primary_fg/danger/success`).

## Eventos, muelles y tiempo (API pública)

`ShaderSurfaceState` (`include/bamboo/components/shader_surface/ShaderSurfaceApi.hpp`) es un `CustomPaintSource` con estado mutable thread-safe para interacción/tiempo:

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

- Los eventos encolados se consumen una sola vez en el siguiente frame renderizado de la superficie. `event.z` lleva la fuerza del click de ese frame; `event_state` conserva posición/edad/contador; `drag` mantiene posición, flag activo y distancia acumulada. Varios clicks en frames distintos incrementan el contador; varios en el mismo frame suman fuerza.
- El componente `shader_surface` conecta sus callbacks de hover y click (`on_hover_enter/move/leave`, `on_click`) a `set_pointer_hint`/`click`. Un host puede encadenar `on_pointer_down/move/up` sobre el `Element` para inyectar drag real con la misma API.
- El reloj local arranca en 0 al crear el estado (no depende del uptime del host): los `intro` de React Bits se reproducen al montar la superficie. `set_time_override` sustituye el reloj local de forma absoluta; `set_time_offset`/`set_time_speed` y el bloque `time` del manifiesto se combinan en `u.time` y `timing.w`.
- Props del manifiesto añadidas: `time_override` (default -1 = reloj host), `time_offset` (0), `time_speed` (1). `paused` congela además la física de los pases de estado (`dt = 0`).

Ejemplo de pase de estado (contrato WGSL):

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

## Presets incluidos (1:1 React Bits)

| Id | Origen React Bits | Técnica WGSL / estado | Defaults clave |
| --- | --- | --- | --- |
| `aurora` | Backgrounds/Aurora | `snoise2` exacto, paradas OKLCH (hasta 5), 3 capas, blend/glow/brightness, puntero; `timing.z` para intro de 2.4 s | `colorStops=['#5227FF','#7cff67','#5227FF']`, `amplitude=1`, `blend=.5`, `height=.45`, `speed=1`, `glow=.6`, `layers=1` |
| `plasma` | Backgrounds/Plasma | volumen raymarch 60 pasos + composite fusionados; muelle de puntero declarativo 40/11; heat/presencia con `enter_ease=.25`/`leave_ease=.5` | `color='#a6a3b8'`, `scale=1`, `twist=1`, `wave=1`, `softness=.5`, `shine=1`, `grain=.04` |
| `orb` | Backgrounds/Orb | `snoise3`, `light1/light2`, `draw()`, `toPlane()` tilt 3D; muelle de puntero 70/7; **pase sim 2×1** con pulse/pulseSpeed/echo/kick + swirl/orbit/rotation/hover: click `pulseSpeed += 0.9`, `kick=2.2`, `echo=0`; `click_pulse` param | `colors=['#9c43fe','#4cc2e9','#101499']`, `size=1`, `glow=1`, `bleed=1`, `wobble=1`, `highlight=1`, `trail=1`, `click_pulse=1` |
| `galaxy` | Backgrounds/Galaxy | `Hash21`, `Star`/`StarLayer` 2..8 capas, repulsión del puntero, paleta opcional, twinkle; **pase sim 1×1** con depth y boost: click `clickWarp` suma +1 (cap 1.6) y decae `exp(-1.3 dt)`; intro boost 2.2 s | `focal=[.5,.5]`, `rotation=[1,0]`, `starSpeed=.5`, `density=1`, `hueShift=140`, `glowIntensity=.3`, `layers=4`, `click_warp=1` |
| `ripple_grid` | Backgrounds/RippleGrid | rejilla SDF lines/dots/cross, tilt en perspectiva; **pase sim 13×1** (12 ripples `x,y,age,strength` + control de puntero/travel/auto): clicks y arrastre persistentes con lifetime `9/ripple_speed`, auto-ripples programados, intro; `click_ripple` param | `color='#ffffff'`, `cellSize=48`, `lineWidth=1`, `glow=.6`, `rippleInterval=2.6`, `fade=.5`, `click_ripple=1` |

Cada manifiesto incluye `attribution`/`license` con el archivo fuente exacto de React Bits y su URL. Los shaders llevan la misma cabecera de atribución y comentarios de traducción.

## Componente `shader_surface`

Props del manifiesto: `preset` (default `aurora`), `texture` (ruta de imagen opcional, se bindea a `surface_tex`), `width`, `height`, `radius`, `opacity`, `resolution_scale` (`<0` usa el manifiesto), `paint_hz` (`<0` usa el manifiesto), `paused`, `pointer_follow`, `time_override` (-1 = reloj host), `time_offset`, `time_speed`, `params` (string JSON con overrides, p. ej. `{"speed":1.2,"color_stop_1":"primary"}`).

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

API pública (`include/bamboo/components/shader_surface/`): `ShaderSurfaceTypes.hpp` (manifiesto/parseo, `SurfaceEvent`, `PointerConfig`, `TimeConfig`, `ShaderSurfaceControls`), `ShaderSurfaceLibrary.hpp` (`library()`, `presets()`, `find()`, `reload_if_changed()`, `poll_assets()`), `ShaderSurfaceApi.hpp` (`ShaderSurfaceProps`, `ShaderSurfaceState`, `make_state()`, `build()`, `attach()`, `parse_params_json()`, API de eventos/tiempo/estado).

## Integración real con el renderer

- El estado es un `CustomPaintSource` (`kind == ShaderSurface`) colgado de `Node::custom_paint`. En `Renderer::paint()` se emite una barrera `EffectKind::CustomSurface` antes de los hijos, con geometría, opacidad, transform, `clip_path`, radios y clip capturados en el `BlurOp`.
- `Renderer::execute_custom_surface_op()` usa un plan GPU cacheado por nodo/estado (`src/render/shader_surface_gpu.*`): compila el WGSL una vez, crea las texturas de estado ping-pong y pipelines por pase con `PipelineCache`, ejecuta los pases de estado y el pase final en el mismo encoder y compone el target RGBA8 con `shaders/surface.wgsl` (SDF de radio, clip-path, transform proyectado 2D/3D y opacidad). `alpha_mode: premultiplied` activa la bandera de composición premultiplicada.
- `src/render/shader_surface_runtime.*` (sin GPU) consume eventos/muelles/tiempo y empaqueta el bloque de 112 floats de forma determinista (reloj host o override, `dt` acotado, substeps del muelle).
- **Culling / daño local**: nodos fuera de pantalla/clip no emiten barrera; el snapshot incluye `content_signature(now)` (manifest hash, params, `resolution_scale`, controles de tiempo/eventos y tick cuantizado a `paint_hz`). Cambios de eventos/tiempo invalidan el daño del rect del nodo.
- **paint_hz / pausa**: `animated()` es `paint_hz > 0 && !paused`; el renderer programa `m_next_animation_time = now + 1/hz`. `pointer.interactive`/`uses_pointer()` reprograman repintado al mover el puntero.
- **Errores**: preset desconocido o parámetro inválido falla en `make_state()`; estado/pases/WGSL inválidos fallan en `ShaderSurfaceGpuPlan::init()` y se pinta un placeholder coloreado (`theme.danger`), registrando `diagnostics()` una sola vez.
- **Cero coste sin superficies**: sin nodos con `custom_paint` no se crean pipelines ni buffers de superficie.

## Añadir un preset

1. Crea `shaders/surfaces/<id>.json` y `<id>.wgsl` con `vs_main`/`fs_main` y el bloque `SurfaceUniforms` (112 floats si usas eventos/tiempo; el prefijo de 92 es suficiente para presets sin estado).
2. Declara `uniforms` (slots/componentes únicos 0..15), `attribution`/`license`, `alpha_mode`, `pointer` (ease o spring) y `time`. Si el efecto necesita memoria, añade `state.textures` y `passes` con entries WGSL propios; los bindings de estado son `3..3+N-1` en el orden declarado.
3. Recompila (CMake re-ejecuta el configure al cambiar los ficheros y valida el esquema). Con la ventana abierta, `poll_assets()` recarga cambios de disco si cambia su hash.

## Límites honestos

- El pase final escribe en `RGBA8Unorm`; las texturas de estado pueden ser `RGBA16Float` o `RGBA8Unorm`, pero no hay targets HDR ni MSAA (la cobertura es SDF/píxel).
- La cadena de pases es fullscreen sin feedback intra-pase: un pase que escribe `target` lee la versión anterior (ping-pong); no se puede leer la textura que se está escribiendo en el mismo pase.
- Los eventos se consumen una vez por frame renderizado; si la superficie no se repinta (p. ej. `paint_hz = 0`), los eventos quedan encolados hasta el siguiente paint. Los eventos coincidentes en un mismo frame se resumen en el último evento + fuerza de click sumada.
- Los uniformes no exponen bindings de buffers de usuario ni texturas extra aparte de `surface_tex` y las 4 texturas de estado.
- `pointer` en modo `spring` mueve el puntero normalizado; en `orb` el `reach` se deriva del puntero suavizado en vez del muelle separado sobre el vector `reach` del original (mismos 70/7 y misma zona de hover, pequeña diferencia de trayectoria). En `plasma` el `heatX/heatY` usa el puntero suavizado en vez del seguimiento instantáneo con constante 8 del original; yaw/pitch sí son el muelle 40/11 exacto.
- `ripple_grid` con `autoRipple: random` se trata como centro (el manifiesto numérico `auto_ripple` 0/1); los ripples de click/arrastre son persistentes hasta `9/ripple_speed` s.
