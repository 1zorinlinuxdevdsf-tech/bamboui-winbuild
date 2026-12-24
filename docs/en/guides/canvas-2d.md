---
title: "Native Canvas 2D"
group: guides
order: 172
summary: "Imperative Canvas2D in C++ that records primitives and compiles them into the existing SDF / analytic-AA instancing / triangles / glyphs / images batch; manual refresh, paint_hz with callback, and retained-scene static cache; canvas component and JSON presets."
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

> 🌐 [Leer en español](../../es/guides/canvas-2d.md)

# Canvas 2D

`include/bamboo/canvas/Canvas2D.hpp` + `src/canvas/canvas2d.cpp` provide an imperative Canvas2D-style API in C++ with no CPU framebuffer or private texture: operations record primitives (`canvas::Primitive`) already transformed/flattened that the renderer turns into instances of the existing pipeline (`RectInstance` SDF, AA triangles, `GlyphInstance`, and `ImageInstance`).

## API

- **State**: `save/restore`, `translate`, `scale`, `rotate(radians)`, `set_transform/reset_transform`, `set_global_alpha`, `set_clip_rect/reset_clip`, `set_fill/set_stroke` (color or `Paint`), `set_line_width`, `set_fill_linear`, `set_fill_radial`, `set_font`, `set_text_align`.
- **Immediate primitives**: `fill_rect`, `fill_round_rect`, `stroke_rect`, `fill_circle/stroke_circle`, `fill_ellipse/stroke_ellipse`, `draw_line`, `fill_polygon`, `stroke_polygon`.
- **Paths**: `begin_path`, `move_to`, `line_to`, `quadratic_to` (14 segments), `cubic_to` (20 segments), `arc` (up to 64 segments per turn), `close_path`, `rect_path`, `round_rect_path`, `circle_path`, `fill`, `stroke`.
- **Text**: `fill_text(text, x, y)` with `y` = baseline, `measure_text`; uses the existing text stack (`txt::shape`, `txt::layout`, `GlyphAtlas`).
- **Images**: `draw_image(path, x, y, w, h)` and `draw_image_rgba(key, rgba, w, h, generation, ...)`; use `ImageCache` (file/GIF) and the existing dynamic path.
- **Gradients**: `Paint::solid/linear/radial`; `Canvas2D::sample_paint(paint, x, y)` is the shared CPU evaluator. On rect/round-rect/ellipse, gradients map to the SDF shader (up to 4 resampled stops) with affine endpoint/center transform; on polygons they are evaluated per vertex and interpolated in triangles (exact linear, approximated radial).
- **Refresh**: `request_redraw()` increments `revision()` (static signature); `set_paint_hz(hz)` + `set_animation_callback(fn)` run the callback once per tick (in `prepare(now)`) and the signature includes the tick; `set_paused(true)` stops it. If neither `revision` nor tick changes, the retained scene keeps the node's pixels (static cache in the renderer's retained texture) and recompiles nothing.

## Compilation into the existing batch

`Renderer::paint_canvas_batches()` (`src/render/canvas_batches.cpp`) translates each primitive:

| Primitive | Batch |
| --- | --- |
| `Rect`, `RoundRect` | `RectInstance` with SDF, per-corner radius, border, and gradient (existing analytic AA) |
| `Ellipse` (circle/ellipse, fill and/or solid or 2-stop gradient stroke) | **`AaGpuInstance` ellipse** in the analytic-AA instancing batch (`shaders/instanced_shapes.wgsl`), per-instance inner border and 2-stop linear/radial gradient; fallback to `RectInstance`/triangles if gradient has 3+ stops or there is a projected 3D transform |
| Solid `Line` / `Polyline` / `stroke_polygon` | **`AaGpuInstance` capsules** per segment (analytic AA, round caps); fallback to quads/triangles for gradients or 3D transform |
| Solid `Polygon` of 3..8 points | **one polygon `AaGpuInstance`** (exact SDF, analytic AA, per-instance clip); >8 points or gradient fill use ear-clipping triangulation → `tris` (AA edge mask) |
| `Polyline` / `Line` with gradient / rotated or 3D-transformed shapes | per-segment quads → `tris` (Sutherland-Hodgman clipping to local clip) |
| `Text` | `txt::layout` + `GlyphAtlas` → `GlyphInstance` |
| `Image` | `ImageCache` → `ImageInstance` (raster batch) |

The node respects global opacity and its `Style` opacity, layout scale/offset, ancestor `clip()`, and the node's 2D/3D transform (for SDF/glyph/image instances corners are projected; triangles are projected per vertex and clipped to the ancestor clip). The node's `clip-path` applies to SDF instances.

## `canvas` component and JSON presets

`components/canvas/data/component.json` exposes `preset`, `width`, `height`, `radius`, `opacity`, `paint_hz`, `paused`. The default preset is `rings` (`canvas/rings.json`), run with `apply_preset()`.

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

Declarative preset (`canvas/<id>.json`, validated and embedded by `cmake/BambooShaders.cmake`):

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

Supported operations: `fill_rect`, `round_rect`, `stroke_rect`, `fill_circle`, `circle`, `fill_ellipse`, `ellipse`, `line`, `polygon`, `polyline`, `text`; optional fields `clip` `[x,y,w,h]`, `alpha`, `fill`/`stroke` (color string or gradient `{kind, from/to or cx/cy/radius, stops}`), `line_width`, `radius`, `closed`, `size`, `bold`, `align`. Any unknown `op` fails with an error naming the operation. `CanvasPresetLibrary` reloads disk changes with `poll_assets()`.

## React Bits backgrounds with Canvas2D

React Bits `dot_grid`, `particles`, and `waves` backgrounds are implemented as components (`components/<id>/`) using `Canvas2D` with hover/click callbacks: they simulate in pure C++ the DotGrid spring network, the deterministic 3D Particles cloud, and the Waves wave + Perlin field, and record primitives each tick (configurable `paint_hz`). See [Porting React Bits](porting-reactbits.md) and the [Dot Grid](../components/dot_grid.md), [Particles](../components/particles.md), and [Waves](../components/waves.md) pages.

## Tests and example

- `tests/canvas_test.cpp` (`ctest -R canvas`) covers primitives, transforms, save/restore, clip, paths/curves/arcs, gradients, text, image, paint_hz callback, signature, and presets.
- `examples/gpu_showcase` paints an animated Canvas2D at 30 Hz (gradients, rings, arc, path star, chip, and text) with captures in `examples/gpu_showcase/screenshots/`.

## Honest limits

- Composition in **normal premultiplied alpha** mode only (no blend modes like multiply/screen/add).
- `clip` is rectangular (path `clip` is intersected by its AABB when calling `set_clip_rect`; no arbitrary path clip).
- Paths with even-odd rule/holes are not supported: each subpath is an independent filled polygon (simple ear-clipping).
- Text and images apply translation/scale; text/image rotation/skew are approximated by AABB (vectors do rotate/fold into polygons). Gradient text fill resolves to the color sampled at the anchor.
- Polygons with >8 points, gradients with 3+ stops, and primitives with 3D transform still use CPU triangulated meshes and existing pipelines; in steady state the retained snapshot avoids recompiling if the canvas does not change.
- Paint order inside a canvas groups by pipeline (rects → triangles → AA shapes → glyphs → images), same as previous grouping by families; there is no per-pixel composition with arbitrary blend modes.
- AA integration is documented in [Instancing with analytic AA](instanced-aa.md): analytic SDF + `fwidth` coverage, per-instance `aa_width`/`softness` (not yet configurable from `Canvas2D` primitives, which use `aa_width = 1`, `softness = 0`).
