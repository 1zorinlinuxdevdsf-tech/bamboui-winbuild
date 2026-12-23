---
title: "Shader Surfaces (presets WGSL data-driven)"
group: guides
order: 171
summary: "Componente shader_surface y formato shaders/surfaces/<id>.json + .wgsl: uniforms estándar (16 slots + pointer_smooth), alpha_mode straight/premultiplied, pointer easing, render offscreen al tamaño del nodo, composición con Style y daño local, paint_hz, culling, placeholder de error y hot reload. Presets 1:1 de React Bits."
---

# Shader Surfaces

`shader_surface` pinta un quad en el rect del nodo con un shader WGSL que vive como dato en `shaders/surfaces/<id>.json` + `<id>.wgsl` (o el `.wgsl` indicado en `"shader"`). CMake (`cmake/BambooShaders.cmake`) valida y embebe ambos; el runtime (`ShaderSurfaceLibrary`, `src/render/shader_surface_library.cpp`) los carga y puede recargarlos desde disco al cambiar el contenido.

Los presets incluidos son **réplicas 1:1 de fondos reales de React Bits** (MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz): `aurora`, `plasma`, `orb`, `galaxy` y `ripple_grid`. Los fondos `dot_grid`, `particles` y `waves` de React Bits que dependen de simulación por partículas/muelles se implementan como componentes Canvas2D (`components/{dot_grid,particles,waves}`) con la misma matemática de estado; ver [Portar React Bits](porting-reactbits.md).

## Formato del preset

```json
{
  "id": "aurora",
  "schema": 1,
  "name": "Aurora",
  "description": "…",
  "attribution": "React Bits Aurora (src/content/Backgrounds/Aurora/Aurora.jsx) — https://reactbits.dev/backgrounds/aurora",
  "license": "MIT + Commons Clause License Condition v1.0 (Copyright (c) 2026 David Haz)",
  "alpha_mode": "premultiplied",
  "resolution_scale": 0.75,
  "paint_hz": 60,
  "pointer": { "interactive": true, "ease": 0.6, "enter_ease": 0.9, "leave_ease": 1.4 },
  "entry": { "vertex": "vs_main", "fragment": "fs_main" },
  "uniforms": {
    "color_stop_1": { "type": "color", "default": "#5227FF", "slot": 0, "component": 0 },
    "amplitude": { "type": "number", "default": 1.0, "min": 0.0, "max": 4.0, "slot": 5, "component": 0 }
  }
}
```

Validación (CMake y parser runtime, con ruta y motivo claros):

- `id` = nombre del fichero y patrón `[a-z][a-z0-9_]*`; `schema` debe ser `1`.
- `name`, `description`, `attribution` y `license` son obligatorios (atribución no vacía).
- `entry.vertex`/`entry.fragment` deben existir como `fn <entry>(` en el WGSL.
- `resolution_scale` en `[0.125, 4]`; `paint_hz >= 0`.
- `alpha_mode` opcional: `straight` (default, RGBA straight) o `premultiplied` (los shaders de React Bits ya emiten RGB premultiplicado por su alpha; el compositor no lo multiplica dos veces).
- `pointer` opcional: `{ "interactive": bool, "ease": s, "enter_ease": s, "leave_ease": s }`. Si `interactive` es true el renderer marca la superficie como dependiente del puntero y mantiene un estado genérico suavizado por nodo (`pointer_smooth.xy` normalizado 0..1, `pointer_smooth.z` presencia 0..1). `ease`/`enter_ease`/`leave_ease` son constantes de tiempo en segundos (0 = snap); los valores concretos son datos del manifiesto.
- `uniforms`: cada entrada tiene `type` (`number` o `color`), `default` (número o hex para color), `slot` 0..15 y `component` 0..3; no se permiten solapamientos; los colores ocupan un `vec4` (component 0); `min`/`max` validan rangos.

### Uniforms estándar

Todos los WGSL de superficie reciben el mismo bloque en `@group(0) @binding(0)` (368 bytes, 92 floats):

```wgsl
struct SurfaceUniforms {
    resolution: vec2<f32>,   // tamaño del target offscreen en px
    rect_size: vec2<f32>,    // tamaño lógico del nodo
    time: f32,               // segundos (reloj del host)
    scale: f32,              // escala de dispositivo del frame
    pointer: vec2<f32>,      // puntero local al nodo en px lógicos (-10000 si fuera)
    colors: array<vec4<f32>, 4>,  // theme: bg, surface, fg, primary
    params: array<vec4<f32>, 16>, // parámetros del usuario empaquetados por slot
    pointer_smooth: vec4<f32>, // x,y normalizados (top-left 0..1), z presencia, w inside
};
@group(0) @binding(1) var surface_tex: texture_2d<f32>; // textura blanca 1x1 por defecto
@group(0) @binding(2) var surface_sampler: sampler;
```

El vertex shader `vs_main(@builtin(vertex_index))` dibuja un triángulo fullscreen; el fragment `fs_main` devuelve el color RGBA según `alpha_mode`. `params[slot][component]` se llena con los defaults del manifiesto y los overrides validados (números clampados a `[min,max]`, colores resueltos desde hex o token de tema `bg/surface/surface_alt/fg/fg_muted/border/primary/primary_fg/danger/success`).

## Presets incluidos (1:1 React Bits)

| Id | Origen React Bits | Técnica WGSL | Defaults clave |
| --- | --- | --- | --- |
| `aurora` | Backgrounds/Aurora | `snoise2` exacto, paradas OKLCH (hasta 5), 3 capas, blend/glow/brightness, puntero (reach) | `colorStops=['#5227FF','#7cff67','#5227FF']`, `amplitude=1`, `blend=.5`, `height=.45`, `speed=1`, `glow=.6`, `layers=1` |
| `plasma` | Backgrounds/Plasma | volumen raymarch 60 pasos + composite originales fusionados en un pase; orbit por puntero | `color='#a6a3b8'`, `scale=1`, `twist=1`, `wave=1`, `softness=.5`, `shine=1`, `grain=.04` |
| `orb` | Backgrounds/Orb | `snoise3`, `light1/light2`, `draw()`, `toPlane()` con tilt 3D, reach/eco/glow | `colors=['#9c43fe','#4cc2e9','#101499']`, `size=1`, `glow=1`, `bleed=1`, `wobble=1`, `highlight=1`, `trail=1` |
| `galaxy` | Backgrounds/Galaxy | `Hash21`, `Star`/`StarLayer` 2..8 capas, repulsión del puntero, paleta opcional, twinkle | `focal=[.5,.5]`, `rotation=[1,0]`, `starSpeed=.5`, `density=1`, `hueShift=140`, `glowIntensity=.3`, `layers=4` |
| `ripple_grid` | Backgrounds/RippleGrid | rejilla SDF lines/dots/cross, ondas de centro programadas (auto-ripple), tilt en perspectiva, puntero | `color='#ffffff'`, `cellSize=48`, `lineWidth=1`, `glow=.6`, `rippleInterval=2.6`, `fade=.5` |

Cada manifiesto incluye `attribution`/`license` con el archivo fuente exacto de React Bits y su URL. Los shaders llevan la misma cabecera de atribución y comentarios de traducción.

## Componente `shader_surface`

Props del manifiesto: `preset` (default `aurora`), `texture` (ruta de imagen opcional, se bindea a `surface_tex` como `texture_2d<f32>`), `width`, `height`, `radius`, `opacity`, `resolution_scale` (`<0` usa el manifiesto), `paint_hz` (`<0` usa el manifiesto), `paused`, `pointer_follow`, `params` (string JSON con overrides, p. ej. `{"speed":1.2,"color_stop_1":"primary"}`).

```cpp
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
using namespace bamboo;

shadersurface::ShaderSurfaceProps p;
p.preset = "aurora";
p.width = 360; p.height = 180; p.radius = 12;
p.numbers["speed"] = 1.0;
p.colors["color_stop_1"] = "#5227FF";
Element el = shadersurface::build(p);
// o por registro:
Element reg = ui.components().create("shader_surface", ui,
    Props{}.set("preset", "aurora").set("params", "{\"speed\":1.0}"));
```

API pública (`include/bamboo/components/shader_surface/`): `ShaderSurfaceTypes.hpp` (manifiesto/parseo), `ShaderSurfaceLibrary.hpp` (`library()`, `presets()`, `find()`, `reload_if_changed()`, `poll_assets()`), `ShaderSurfaceApi.hpp` (`ShaderSurfaceProps`, `ShaderSurfaceState`, `make_state()`, `build()`, `attach()`, `parse_params_json()`).

## Integración real con el renderer

- El estado es un `CustomPaintSource` (`kind == ShaderSurface`) colgado de `Node::custom_paint`. En `Renderer::paint()` se emite una barrera `EffectKind::CustomSurface` justo antes de los hijos, con geometría, opacidad, transform proyectado, `clip_path`, radios y clip del ancestro capturados en el `BlurOp`.
- `Renderer::execute_custom_surface_op()` crea/reutiliza por clave (id+hash+params+tamaño+nodo) un target RGBA8 offscreen del tamaño `box * scale * resolution_scale`, compila el WGSL vía `bamboo::gpu::Device` y crea el pipeline con `PipelineCache`; renderiza el triángulo fullscreen con el uniform de 368 bytes y compone el target con el pipeline `shaders/surface.wgsl` (SDF de radio por esquina, clip-path inset/circle/ellipse/polygon, clip rect, quad proyectado 2D/3D y opacidad). `alpha_mode: "premultiplied"` activa la bandera de composición premultiplicada; el `filter` del nodo captura el resultado después.
- **Puntero suavizado**: los targets de shader surface guardan `pointer_x/y/presence/last_time`; con `pointer.interactive` true el uniform `pointer_smooth` sigue al puntero con las constantes `ease/enter_ease/leave_ease` del manifiesto sin asignaciones por frame. El puntero crudo sigue disponible en `u.pointer`.
- **Culling**: `paint()` no emite la barrera si el nodo está fuera de pantalla/clip; los nodos estáticos sin cambios quedan cubiertos por el snapshot de daño y no ejecutan el pase.
- **Daño local**: el snapshot incluye `content_signature(now)` (preset, hash de manifiesto, params, `resolution_scale`, follow de puntero y tick cuantizado a `paint_hz`). Cuando cambia, el daño es el rect del nodo; el composite en modo parcial aplica scissor a ese rect. No fuerza frames completos.
- **paint_hz / pausa**: `animated()` es `paint_hz > 0 && !paused`; el renderer programa `m_next_animation_time = now + 1/hz` y el host despierta en esa deadline. `pointer_follow` o `pointer.interactive` marcan `m_pointer_effects` y repintan al moverse el puntero.
- **Errores**: preset desconocido o parámetro inválido se detecta en `make_state()` y se pinta un placeholder con `theme.danger`; un WGSL inválido se detecta en compilación GPU y se pinta un placeholder coloreado (target limpiado a color de error) registrando `diagnostics()`.
- **Cero coste**: sin nodos con `custom_paint` no se llaman `ensure_custom_surface_pipelines()`, no se asignan slots del buffer de superficies ni se crea el pipeline de composite.

## Añadir un preset

1. Crea `shaders/surfaces/<id>.json` y `<id>.wgsl` con `vs_main`/`fs_main` y el bloque `SurfaceUniforms` (con `params: array<vec4<f32>, 16>` y `pointer_smooth: vec4<f32>`).
2. Declara `uniforms` con slots/componentes únicos (0..15), defaults, rangos y `attribution`/`license`; elige `alpha_mode` y, si hay interacción, el bloque `pointer`.
3. Recompila (CMake re-ejecuta el configure al cambiar los ficheros). Con la ventana abierta y devtools/hot reload activo, `poll_assets()` recarga los ficheros de disco si cambia su hash.

## Límites honestos

- El render offscreen usa `RGBA8Unorm`; no hay HDR/float targets en el componente (plasma fusiona sus pases en float en un solo shader para evitar la pérdida de precisión).
- El estado de interacción es genérico (posición/presencia suavizadas); no hay integradores de muelles por preset en la superficie (plasma/orb aproximan el muelle del puntero con el easing del manifiesto, y ripple_grid genera las ondas automáticas del centro analíticamente sin almacenar ripples de click/arrastre). Los fondos con simulación completa (dot_grid, particles, waves) viven como componentes Canvas2D.
- `surface_tex` es blanca 1x1 si no se fija `texture`; con `texture` se usa la imagen de `ImageCache` (GIF animado soportado con su deadline, sin control de filtro/UV independiente).
- El daño local del rect del nodo repinta el rect completo aunque solo cambie un píxel (el shader no expone regiones sucias parciales).
- `u.time` es el reloj global del host: las introducciones de los presets (`intro`) se calculan como `clamp(time/segundos, 0, 1)`, por lo que una instancia creada tarde aparece ya revelada.
