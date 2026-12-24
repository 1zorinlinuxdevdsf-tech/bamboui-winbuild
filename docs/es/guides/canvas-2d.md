---
title: "Canvas 2D nativo"
group: guides
order: 172
summary: "Canvas2D imperativo en C++ que registra primitivas y las compila al batch SDF / instancing con AA analítico / triángulos / glifos / imágenes existente; refresco manual, paint_hz con callback y caché estática de la escena retenida; componente canvas y presets JSON."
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

> 🌐 [Read in English](../../en/guides/canvas-2d.md)

# Canvas 2D

`include/bamboo/canvas/Canvas2D.hpp` + `src/canvas/canvas2d.cpp` ofrecen una API imperativa estilo Canvas2D en C++ sin framebuffer CPU ni textura propia: las operaciones registran primitivas (`canvas::Primitive`) ya transformadas/aplanadas que el renderer convierte en instancias del pipeline existente (`RectInstance` SDF, triángulos con AA, `GlyphInstance` y `ImageInstance`).

## API

- **Estado**: `save/restore`, `translate`, `scale`, `rotate(radianes)`, `set_transform/reset_transform`, `set_global_alpha`, `set_clip_rect/reset_clip`, `set_fill/set_stroke` (color o `Paint`), `set_line_width`, `set_fill_linear`, `set_fill_radial`, `set_font`, `set_text_align`.
- **Primitivas inmediatas**: `fill_rect`, `fill_round_rect`, `stroke_rect`, `fill_circle/stroke_circle`, `fill_ellipse/stroke_ellipse`, `draw_line`, `fill_polygon`, `stroke_polygon`.
- **Paths**: `begin_path`, `move_to`, `line_to`, `quadratic_to` (14 segmentos), `cubic_to` (20 segmentos), `arc` (hasta 64 segmentos por vuelta), `close_path`, `rect_path`, `round_rect_path`, `circle_path`, `fill`, `stroke`.
- **Texto**: `fill_text(text, x, y)` con `y` = baseline, `measure_text`; usa la pila de texto existente (`txt::shape`, `txt::layout`, `GlyphAtlas`).
- **Imágenes**: `draw_image(path, x, y, w, h)` y `draw_image_rgba(key, rgba, w, h, generation, ...)`; usan `ImageCache` (archivo/GIF) y la ruta dinámica existente.
- **Gradientes**: `Paint::solid/linear/radial`; `Canvas2D::sample_paint(paint, x, y)` es el evaluador CPU compartido. En rect/round-rect/élipse los gradientes se mapean al shader SDF (hasta 4 paradas remuestreadas) con transformación afín de endpoints/centro; en polígonos se evalúan por vértice e interpolan en los triángulos (lineal exacto, radial aproximado).
- **Refresco**: `request_redraw()` incrementa `revision()` (firma estática); `set_paint_hz(hz)` + `set_animation_callback(fn)` ejecutan el callback una vez por tick (en `prepare(now)`) y la firma incluye el tick; `set_paused(true)` lo detiene. Si no cambia `revision` ni el tick, la escena retenida conserva los píxeles del nodo (caché estática en la textura retenida del renderer) y no recompila nada.

## Compilación al batch existente

`Renderer::paint_canvas_batches()` (`src/render/canvas_batches.cpp`) traduce cada primitiva:

| Primitiva | Batch |
| --- | --- |
| `Rect`, `RoundRect` | `RectInstance` con SDF, radio por esquina, borde y gradiente (AA analítico ya existente) |
| `Ellipse` (círculo/elipse, fill y/o stroke sólido o gradiente de 2 paradas) | **`AaGpuInstance` elipse** en el batch de instancing con AA analítico (`shaders/instanced_shapes.wgsl`), borde interior por instancia y gradiente lineal/radial de 2 paradas; fallback al `RectInstance`/triángulos si el gradiente tiene 3+ paradas o hay transform 3D proyectado |
| `Line` / `Polyline` / `stroke_polygon` sólidos | **cápsulas `AaGpuInstance`** por segmento (AA analítico, tapas redondas); fallback a quads/triángulos para gradientes o transform 3D |
| `Polygon` sólido de 3..8 puntos | **un `AaGpuInstance` de polígono** (SDF exacto, AA analítico, clip por instancia); >8 puntos o relleno con gradiente usan triangulación ear-clipping → `tris` (máscara de borde AA) |
| `Polyline` / `Line` con gradiente / formas rotadas o con transform 3D | quads por segmento → `tris` (clipping Sutherland-Hodgman al clip local) |
| `Text` | `txt::layout` + `GlyphAtlas` → `GlyphInstance` |
| `Image` | `ImageCache` → `ImageInstance` (raster batch) |

El nodo respeta opacidad global y la de su `Style`, escala/offset de layout, `clip()` del ancestro y transform 2D/3D del nodo (para instancias SDF/glifos/imágenes se proyectan las esquinas; los triángulos se proyectan por vértice y se recortan al clip del ancestro). El `clip-path` del nodo se aplica a las instancias SDF.

## Componente `canvas` y presets JSON

`components/canvas/data/component.json` expone `preset`, `width`, `height`, `radius`, `opacity`, `paint_hz`, `paused`. El preset por defecto es `rings` (`canvas/rings.json`), que se ejecuta con `apply_preset()`.

```cpp
#include <bamboo/components/canvas/CanvasApi.hpp>
using namespace bamboo;

auto c = std::make_shared<canvas::Canvas2D>();
c->set_paint_hz(30.0f);
c->set_animation_callback([](canvas::Canvas2D& g, double t) {
    g.clear();
    g.set_fill_linear(0, 0, 320, 180, {{0.0f, rgb(0x0b1020)}, {1.0f, rgb(0x1a1040)}});
    g.fill_round_rect(0, 0, 320, 180, 12);
    g.set_stroke(rgb(0x7c5cff)); g.set_line_width(3);
    g.begin_path(); g.arc(160, 90, 40 + 6 * std::sin(float(t) * 2), 0, 6.283f); g.stroke();
});
canvas::CanvasProps cp;
cp.width = 320; cp.height = 180; cp.radius = 12; cp.canvas = c;
Element el = canvas::build(cp);
```

Preset declarativo (`canvas/<id>.json`, validado y embebido por `cmake/BambooShaders.cmake`):

```json
{
  "id": "rings", "schema": 1, "name": "Pulse Rings", "description": "…",
  "width": 320, "height": 180, "radius": 12, "paint_hz": 0,
  "commands": [
    {"op": "fill_rect", "x": 0, "y": 0, "w": 320, "h": 180, "fill": {"kind": "linear", "from": [0,0], "to": [320,180], "stops": [{"offset":0,"color":"#0b1020"},{"offset":1,"color":"#141b33"}]}},
    {"op": "circle", "cx": 160, "cy": 84, "r": 54, "stroke": "#7c5cff", "line_width": 10},
    {"op": "text", "text": "CANVAS 2D", "x": 160, "y": 166, "size": 11, "bold": true, "align": "center", "fill": "#a8a8a8"}
  ]
}
```

Operaciones soportadas: `fill_rect`, `round_rect`, `stroke_rect`, `fill_circle`, `circle`, `fill_ellipse`, `ellipse`, `line`, `polygon`, `polyline`, `text`; campos opcionales `clip` `[x,y,w,h]`, `alpha`, `fill`/`stroke` (color string o gradiente `{kind, from/to o cx/cy/radius, stops}`), `line_width`, `radius`, `closed`, `size`, `bold`, `align`. Cualquier `op` desconocido falla con error que nombra la operación. `CanvasPresetLibrary` recarga los cambios de disco con `poll_assets()`.

## Fondos React Bits con Canvas2D

Los fondos `dot_grid`, `particles` y `waves` de React Bits se implementan como componentes (`components/<id>/`) que usan `Canvas2D` con callbacks de hover/click: simulan en C++ puro la red de muelles de DotGrid, la nube 3D determinista de Particles y el campo de ondas + Perlin de Waves, y registran primitivas cada tick (`paint_hz` configurable). Ver [Portar React Bits](porting-reactbits.md) y las páginas [Dot Grid](../components/dot_grid.md), [Particles](../components/particles.md) y [Waves](../components/waves.md).

## Pruebas y ejemplo

- `tests/canvas_test.cpp` (`ctest -R canvas`) cubre primitivas, transformaciones, save/restore, clip, paths/curvas/arcos, gradientes, texto, imagen, callback paint_hz, firma y presets.
- `examples/gpu_showcase` pinta un Canvas2D animado a 30 Hz (gradientes, anillos, arco, estrella por path, chip y texto) con captura en `examples/gpu_showcase/screenshots/`.

## Límites honestos

- Composición en modo **normal premultiplied alpha** únicamente (no hay modos de blend tipo multiply/screen/add).
- `clip` es rectangular (el `clip` de un path se interseca por su AABB al llamar a `set_clip_rect`; no hay clip por path arbitrario).
- Paths con regla even-odd/huecos no están soportados: cada subpath es un polígono relleno independiente (ear-clipping simple).
- Texto e imágenes aplican traslación/escala; rotación/skew de texto e imagen se aproximan por AABB (los vectores sí se rotan/pliegan a polígonos). El relleno de texto con gradiente resuelve al color muestreado en el ancla.
- Los polígonos >8 puntos, gradientes de 3+ paradas y primitivas con transform 3D siguen usando mallas trianguladas por CPU y los pipelines existentes; en régimen el snapshot retenido evita recompilar si el canvas no cambia.
- El orden de pintado dentro de un canvas agrupa por pipeline (rects → triángulos → formas AA → glifos → imágenes), igual que el agrupado previo por familias; no hay composición por píxel con blend modes arbitrarios.
- La integración AA está documentada en [Instancing con AA analítico](instanced-aa.md): cobertura analítica SDF + `fwidth`, `aa_width`/`softness` por instancia (no configurable aún desde `Canvas2D` primitives, que usa `aa_width = 1`, `softness = 0`).
