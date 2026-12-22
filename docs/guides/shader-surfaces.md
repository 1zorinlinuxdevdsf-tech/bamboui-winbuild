---
title: "Shader Surfaces (presets WGSL data-driven)"
group: guides
order: 171
summary: "Componente shader_surface y formato shaders/surfaces/<id>.json + .wgsl: uniforms estándar, params del usuario, render offscreen al tamaño del nodo, composición con Style y daño local, paint_hz, culling, placeholder de error y hot reload."
---

# Shader Surfaces

`shader_surface` pinta un quad en el rect del nodo con un shader WGSL que vive como dato en `shaders/surfaces/<id>.json` + `<id>.wgsl` (o el `.wgsl` indicado en `"shader"`). CMake (`cmake/BambooShaders.cmake`) valida y embebe ambos; el runtime (`ShaderSurfaceLibrary`, `src/render/shader_surface_library.cpp`) los carga y puede recargarlos desde disco al cambiar el contenido.

## Formato del preset

```json
{
  "id": "aurora",
  "schema": 1,
  "name": "Aurora",
  "description": "…",
  "attribution": "Inspired by React Bits Aurora (https://reactbits.dev/backgrounds/aurora) …",
  "license": "MIT + Commons Clause License Condition v1.0 (Copyright (c) 2026 David Haz)",
  "resolution_scale": 0.5,
  "paint_hz": 30,
  "entry": { "vertex": "vs_main", "fragment": "fs_main" },
  "uniforms": {
    "speed": { "type": "number", "default": 0.45, "min": 0.0, "max": 4.0, "slot": 0, "component": 0 },
    "color_a": { "type": "color", "default": "#7c5cff", "slot": 1, "component": 0 }
  }
}
```

Validación (CMake y parser runtime, con ruta y motivo claros):

- `id` = nombre del fichero y patrón `[a-z][a-z0-9_]*`; `schema` debe ser `1`.
- `name`, `description`, `attribution` y `license` son obligatorios (atribución no vacía).
- `entry.vertex`/`entry.fragment` deben existir como `fn <entry>(` en el WGSL.
- `resolution_scale` en `[0.125, 4]`; `paint_hz >= 0`.
- `uniforms`: cada entrada tiene `type` (`number` o `color`), `default` (número o hex para color), `slot` 0..7 y `component` 0..3; no se permiten solapamientos; los colores ocupan un `vec4` (component 0); `min`/`max` validan rangos.

### Uniforms estándar

Todos los WGSL de superficie reciben el mismo bloque en `@group(0) @binding(0)`:

```wgsl
struct SurfaceUniforms {
    resolution: vec2<f32>,   // tamaño del target offscreen en px
    rect_size: vec2<f32>,    // tamaño lógico del nodo
    time: f32,               // segundos (reloj del host)
    scale: f32,              // escala de dispositivo del frame
    pointer: vec2<f32>,      // puntero local al nodo en px lógicos (-10000 si fuera)
    colors: array<vec4<f32>, 4>, // theme: bg, surface, fg, primary
    params: array<vec4<f32>, 8>, // parámetros del usuario empaquetados por slot
};
@group(0) @binding(1) var surface_tex: texture_2d<f32>; // textura blanca 1x1 por defecto
@group(0) @binding(2) var surface_sampler: sampler;
```

El vertex shader `vs_main(@builtin(vertex_index))` dibuja un triángulo fullscreen; el fragment `fs_main` devuelve RGBA straight alpha. `params[slot][component]` se llena con los defaults del manifiesto y los overrides validados (números clampados a `[min,max]`, colores resueltos desde hex o token de tema `bg/surface/surface_alt/fg/fg_muted/border/primary/primary_fg/danger/success`).

## Presets incluidos

| Id | Efecto | Técnica |
| --- | --- | --- |
| `aurora` | cortinas de aurora con 3 colores y ruido | fbm/value noise + capas con remapeo de color y viñeta |
| `plasma` | plasma clásico | senos cruzados, warp y contraste |
| `waves` | ondas sinusoidales apiladas | crestas gaussianas y relleno |
| `dot_grid` | rejilla de puntos con pulso y glow de puntero | hash de celda + caída radial |
| `particles` | partículas procedimentales con parpadeo | celdas 3×3 hash, deriva y twinkle |
| `metaballs` | blobs de ruido fbm | umbral + contorno luminoso |
| `spotlight` | haz giratorio que sigue el puntero | cono angular + caída radial |

Cada manifiesto incluye `attribution`/`license` con la inspiración real (React Bits/ShaderToy/Shadertoy-style educational shaders).

## Componente `shader_surface`

Props del manifiesto: `preset` (default `aurora`), `texture` (ruta de imagen opcional, se bindea a `surface_tex` como `texture_2d<f32>`), `width`, `height`, `radius`, `opacity`, `resolution_scale` (`<0` usa el manifiesto), `paint_hz` (`<0` usa el manifiesto), `paused`, `pointer_follow`, `params` (string JSON con overrides, p. ej. `{"speed":1.2,"color_a":"primary"}`).

```cpp
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
using namespace bamboo;

shadersurface::ShaderSurfaceProps p;
p.preset = "plasma";
p.width = 360; p.height = 180; p.radius = 12;
p.numbers["speed"] = 1.4;
p.colors["color_b"] = "primary";
Element el = shadersurface::build(p);
// o por registro:
Element reg = ui.components().create("shader_surface", ui,
    Props{}.set("preset", "plasma").set("params", "{\"speed\":1.4}"));
```

API pública (`include/bamboo/components/shader_surface/`): `ShaderSurfaceTypes.hpp` (manifiesto/parseo), `ShaderSurfaceLibrary.hpp` (`library()`, `presets()`, `find()`, `reload_if_changed()`, `poll_assets()`), `ShaderSurfaceApi.hpp` (`ShaderSurfaceProps`, `ShaderSurfaceState`, `make_state()`, `build()`, `attach()`, `parse_params_json()`).

## Integración real con el renderer

- El estado es un `CustomPaintSource` (`kind == ShaderSurface`) colgado de `Node::custom_paint`. En `Renderer::paint()` se emite una barrera `EffectKind::CustomSurface` justo antes de los hijos, con geometría, opacidad, transform proyectado, `clip_path`, radios y clip del ancestro capturados en el `BlurOp`.
- `Renderer::execute_custom_surface_op()` crea/reutiliza por clave (id+hash+params+tamaño+nodo) un target RGBA8 offscreen del tamaño `box * scale * resolution_scale`, compila el WGSL vía `bamboo::gpu::Device` y crea el pipeline con `PipelineCache`; renderiza el triángulo fullscreen con el uniform de 224 bytes y compone el target con el pipeline `shaders/surface.wgsl` (SDF de radio por esquina, clip-path inset/circle/ellipse/polygon, clip rect, quad proyectado 2D/3D y opacidad). El composite es una barrera más, así que el `filter` del nodo captura el resultado después.
- **Culling**: `paint()` no emite la barrera si el nodo está fuera de pantalla/clip; los nodos estáticos sin cambios quedan cubiertos por el snapshot de daño y no ejecutan el pase.
- **Daño local**: el snapshot incluye `content_signature(now)` (preset, hash de manifiesto, params, `resolution_scale`, follow de puntero y tick cuantizado a `paint_hz`). Cuando cambia, el daño es el rect del nodo; el composite en modo parcial aplica scissor a ese rect. No fuerza frames completos.
- **paint_hz / pausa**: `animated()` es `paint_hz > 0 && !paused`; el renderer programa `m_next_animation_time = now + 1/hz` y el host despierta en esa deadline. `pointer_follow` marca `m_pointer_effects` e incluye el puntero local en la firma para repintar al moverse.
- **Errores**: preset desconocido o parámetro inválido se detecta en `make_state()` y se pinta un placeholder con `theme.danger`; un WGSL inválido se detecta en compilación GPU y se pinta un placeholder coloreado (target limpiado a color de error) registrando `diagnostics()`.
- **Cero coste**: sin nodos con `custom_paint` no se llaman `ensure_custom_surface_pipelines()`, no se asignan slots del buffer de superficies ni se crea el pipeline de composite.

## Añadir un preset

1. Crea `shaders/surfaces/<id>.json` y `<id>.wgsl` con `vs_main`/`fs_main` y el bloque `SurfaceUniforms`.
2. Declara `uniforms` con slots/componentes únicos y defaults.
3. Recompila (CMake re-ejecuta el configure al cambiar los ficheros) y añade la documentación/atribución. Con la ventana abierta y devtools/hot reload activo, `poll_assets()` recarga los ficheros de disco si cambia su hash.

## Límites honestos

- El render offscreen usa `RGBA8Unorm`; no hay HDR/float targets en el componente.
- El puntero local se aproxima sin invertir el transform 3D del nodo (en nodos rotados el `pointer` sigue el origen del box pintado).
- `surface_tex` es blanca 1x1 si no se fija `texture`; con `texture` se usa la imagen de `ImageCache` (GIF animado soportado con su deadline, sin control de filtro/UV independiente).
- El daño local del rect del nodo repinta el rect completo aunque solo cambie un píxel (el shader no expone regiones sucias parciales).
