---
title: "Analytic anti-aliasing instancing (InstancedShapes)"
group: guides
order: 174
summary: "Public API include/bamboo/gpu/InstancedShapes.hpp + shaders/instanced_shapes.wgsl: per-shape instance batch (rounded rect, ellipse/circle, capsule/line, arc/ring, polygon/triangle) with analytic SDF + fwidth coverage, color/gradient/opacity/thickness/radius, premultiplied blending, cached pipeline/bind groups with no per-frame allocs, limit validation, and Canvas2D use."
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

> 🌐 [Leer en español](../../es/guides/instanced-aa.md)

# Analytic AA instancing (`bamboo::gpu::InstancedShapes`)

`include/bamboo/gpu/InstancedShapes.hpp` + `shaders/instanced_shapes.wgsl` (embedded in `libbamboo.so` via `cmake/BambooShaders.cmake`) add an instanced batch with **real analytic anti-aliasing**: one 6-vertex quad per instance and a fragment shader evaluating a signed distance function (SDF) and deriving coverage from `fwidth(d)` (physical pixel footprint). There is no MSAA or supersampling: coverage is fractional at the edge and the pipeline blends premultiplied (`One / OneMinusSrcAlpha`).

## Coverage contract

```
d = distancia con signo a la forma (negativa dentro, mismas unidades que la geometría)
fw = max(fwidth(d), 1e-5)                 // unidades de geometría por píxel físico
ramp = max(fw * aa_width, 1e-5) + 2 * softness
coverage = clamp(0.5 - d / ramp, 0, 1)
color_out = premultiplied(mix(color0, color1, t) * coverage)
```

- `aa_width = 1`: ~1-pixel ramp; `> 1` widens/softens the edge; `< 1` hardens it (minimum `0.05`).
- `softness`: extra falloff pixels/units on both sides of the edge (0 = crisp analytic edge).
- Since `fwidth` is measured per physical pixel, if you draw in logical coordinates with a DPR-scaled viewport (as BamboUI's renderer does), the edge is always ~1 physical pixel without manually multiplying constants. In direct public use over a `W×H` pixel target, call `set_resolution(W, H)`.
- Input colors are **straight** RGBA (`AaColor`); the batch multiplies by `opacity` and the shader outputs premultiplied. Gradients are 2-stop (`color0` → `color1`) linear or radial per instance.

## Shapes and API

`AaShapeKind`: `RoundedRect`, `Ellipse`, `Capsule`, `Arc`, `Polygon`, `Triangle`.

```cpp
#include <bamboo/gpu/InstancedShapes.hpp>
using namespace bamboo::gpu;

auto device = Device::create_headless();
InstancedShapes batch(*device, /*initial_capacity=*/256, TextureFormat::RGBA8Unorm);
batch.set_resolution(320.0f, 180.0f);

AaShapeOptions o;
o.aa_width = 1.0f;
o.softness = 0.0f;
o.opacity = 1.0f;
AaColor white = AaColor::rgba(1, 1, 1, 1);

batch.add_round_rect(16, 16, 120, 60, 12, white, o);   // relleno (border_width + stroke_only para borde interior)
batch.add_ellipse(200, 48, 28, 28, white, o);           // círculo/elipse (xform.rotation opcional)
batch.add_capsule(20, 110, 180, 150, 6, white, o);      // línea con extremos redondos
batch.add_arc(240, 120, 32, 32, 8, 0.0f, 4.2f, white, o); // anillo/arco con tapas redondas (sweep 2π = anillo)
AaPoint tri[3] = {{250, 20}, {300, 90}, {200, 90}};
batch.add_triangle(tri[0], tri[1], tri[2], white, o);   // polígono de 3 puntos
batch.add_polygon(pts, white, o);                       // 3..8 puntos; SDF exacto de polígono simple
batch.set_last_clip(0, 0, 160, 180);                    // clip rect por instancia (ocho últimos floats)

std::string error;
batch.upload(&error);                                   // escribe storage buffer + uniform de resolución
auto enc = device->create_command_encoder();
RenderPass pass = enc->begin_render_pass(target, RenderPassDesc{});
batch.draw(pass);                                       // dibuja todas las instancias subidas
pass.end();
device->submit(*enc);
```

- `AaInstanceList` is the pure CPU batch (no `Device`) encoding `AaGpuInstance` (240 bytes, 15 `vec4`, layout identical to the WGSL struct). The internal renderer uses it for Canvas2D, and apps/tools can preview or feed their own renderer with the same contract.
- `InstancedShapes` adds the GPU path: compiles `shaders/instanced_shapes.wgsl`, caches layout/pipeline/bind group, grows the storage buffer only when needed (`stats().buffer_grows`), and reuses everything in steady state (`clear()` keeps capacity; `upload()` without growth allocates no GPU objects; `draw()` allocates nothing).
- Per-instance options in `AaShapeOptions`: `aa_width`, `softness`, `opacity`, `border_width` + `stroke_only` (inner border on rounded rect/ellipse), `rotation` (radians on rect/ellipse/arc), `gradient` (`None|Linear|Radial`) with `grad_x0/grad_y0/grad_x1/grad_y1` and `color_to`.
- Validation: non-finite/negative dimensions, thickness <= 0, polygons with <3 or >8 points are rejected (`kAaInvalidIndex`, `rejected()` counter), and `upload()` fails with a clear error if the batch exceeds `kAaMaxInstances` or `GpuLimits::max_storage_buffer_binding_size`.

## Canvas2D integration

`src/render/canvas_batches.cpp` emits to the renderer's AA batch (`m_aa_instances`, `shaders/instanced_shapes.wgsl` with the same layout) the primitives that benefited from triangle/gradient approximations:

| Canvas2D primitive | Batch before | Batch now |
| --- | --- | --- |
| `fill_circle` / `fill_ellipse` / `stroke_circle` / `stroke_ellipse` (solid color or 2-stop gradient) | `RectInstance` SDF ellipse (analytic AA but without per-instance own thickness/gradient) | `AaInstance` ellipse (analytic fill/border, 2-stop gradient) | 
| `draw_line` / `stroke_polygon` / polylines and solid-stroked paths | per-segment triangle quads (no AA at joins) | AA capsules per segment | 
| Solid 3..8-point `fill_polygon` | ear-clipping triangulation with edge mask | one AA SDF polygon | 
| `stroke_circle`/path arcs (`arc`) | segment polyline | AA capsules around the arc | 
| `fill_rect` / `fill_round_rect` / `stroke_rect` | `RectInstance` SDF (existing analytic AA) | kept (already analytic and faster) | 
| text, images, gradients with 3+ stops, polygons >8 points, primitives with projected 3D transform | existing pipelines | kept as fallback | 

AA instances are uploaded to a renderer-owned storage buffer (`ensure_buffers(..., aa_instance_count)`), bind group/pipeline are cached, and they draw in the same render pass of the group (`draw_segment` after triangles and before glyphs). Node/ancestor `clip` is respected per instance (rect `clip` in the struct). Honest limit: paint order within a group draws rects → triangles → AA → glyphs → images (same as before with rects/triangles/glyphs/images), and polygons >8 points or with 3D transform keep using the triangulated fallback.

## Tests and limits

- `tests/instanced_aa_test.cpp` (`ctest -R instanced_aa`): CPU validation, fractional edge coverage (intermediate 0/255 values and comparing thin/medium/softness `aa_width`), all shapes, `stroke_only` border, linear gradient, clip, storage buffer limits, steady state without buffer/vector growth, and real `Canvas2D` render through the renderer with readback verifying fractional coverage.
- `tests/shader_surface_test.cpp` and `tests/shader_surface_state_test.cpp` verify WGSL presets/state; `tests/gpu_layer_test.cpp` covers the base GPU layer.
- Limits: approximate analytic coverage for ellipse (distance scaled by minor radius) and for the angular part of elliptical arcs (exact circular ring; non-uniform ellipse uses the same radial approximation); polygons up to 8 vertices; no miter joins (round-capped capsules); no arbitrary blend modes (premultiplied over only); no MSAA/HDR; straight colors with 2-stop gradient. The public pipeline uses the `TextureFormat` given at construction (must match the target).
