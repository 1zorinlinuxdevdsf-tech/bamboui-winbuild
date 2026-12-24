---
title: "Instancing con anti-aliasing analítico (InstancedShapes)"
group: guides
order: 174
summary: "API pública include/bamboo/gpu/InstancedShapes.hpp + shaders/instanced_shapes.wgsl: batch de instancias por forma (rect redondeado, elipse/círculo, cápsula/línea, arco/anillo, polígono/triángulo) con cobertura analítica SDF + fwidth, color/gradiente/opacidad/espesor/radio, blending premultiplicado, pipeline/bind groups cacheados sin allocs por frame, validación de límites y uso desde Canvas2D."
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

> 🌐 [Read in English](../../en/guides/instanced-aa.md)

# Instancing con AA analítico (`bamboo::gpu::InstancedShapes`)

`include/bamboo/gpu/InstancedShapes.hpp` + `shaders/instanced_shapes.wgsl` (embebido en `libbamboo.so` vía `cmake/BambooShaders.cmake`) añaden un batch instanciado con **anti-aliasing analítico real**: un quad de 6 vértices por instancia y un fragment shader que evalúa una función de distancia con signo (SDF) y deriva la cobertura de `fwidth(d)` (huella de píxel físico). No hay MSAA ni supersampling: la cobertura es fraccional en el borde y el pipeline mezcla en premultiplicado (`One / OneMinusSrcAlpha`).

## Contrato de cobertura

```
d = distancia con signo a la forma (negativa dentro, mismas unidades que la geometría)
fw = max(fwidth(d), 1e-5)                 // unidades de geometría por píxel físico
ramp = max(fw * aa_width, 1e-5) + 2 * softness
coverage = clamp(0.5 - d / ramp, 0, 1)
color_out = premultiplied(mix(color0, color1, t) * coverage)
```

- `aa_width = 1`: rampa de ~1 píxel; `> 1` ensancha/suaviza el borde; `< 1` lo endurece (mínimo `0.05`).
- `softness`: píxeles/unidades de caída extra a ambos lados del borde (0 = borde nítido analítico).
- Como `fwidth` se mide por píxel físico, si dibujas en coordenadas lógicas con un viewport escalado por DPR (como hace el renderer de BamboUI) el borde tiene siempre ~1 píxel físico sin multiplicar constantes a mano. En uso público directo sobre un target de `W×H` píxeles, llama a `set_resolution(W, H)`.
- Colores de entrada son RGBA **straight** (`AaColor`); el batch multiplica por `opacity` y el shader emite premultiplicado. Los gradientes son de 2 paradas (`color0` → `color1`) lineales o radiales por instancia.

## Formas y API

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

- `AaInstanceList` es el batch CPU puro (sin `Device`) que codifica `AaGpuInstance` (240 bytes, 15 `vec4`, layout idéntico al struct WGSL). El renderer interno lo usa para Canvas2D y apps/herramientas pueden previsualizar o alimentar su propio renderer con el mismo contrato.
- `InstancedShapes` añade el camino GPU: compila `shaders/instanced_shapes.wgsl`, cachea layout/pipeline/bind group, crece el storage buffer solo cuando hace falta (`stats().buffer_grows`) y reutiliza todo en régimen (`clear()` conserva capacidad; `upload()` sin crecimiento no asigna objetos GPU; `draw()` no asigna).
- Opciones por instancia en `AaShapeOptions`: `aa_width`, `softness`, `opacity`, `border_width` + `stroke_only` (borde interior en rect redondeado/elipse), `rotation` (radianes en rect/elipse/arco), `gradient` (`None|Linear|Radial`) con `grad_x0/grad_y0/grad_x1/grad_y1` y `color_to`.
- Validación: dimensiones no finitas/negativas, espesor <= 0, polígonos <3 o >8 puntos se rechazan (`kAaInvalidIndex`, contador `rejected()`), y `upload()` falla con error claro si el batch supera `kAaMaxInstances` o `GpuLimits::max_storage_buffer_binding_size`.

## Integración en Canvas2D

`src/render/canvas_batches.cpp` emite al batch AA del renderer (`m_aa_instances`, `shaders/instanced_shapes.wgsl` con el mismo layout) las primitivas que se beneficiaban de aproximaciones por triángulos/gradientes:

| Primitiva Canvas2D | Batch antes | Batch ahora |
| --- | --- | --- |
| `fill_circle` / `fill_ellipse` / `stroke_circle` / `stroke_ellipse` (color sólido o gradiente de 2 paradas) | `RectInstance` SDF elipse (AA analítico pero sin espesor/gradiente por instancia propio) | `AaInstance` elipse (relleno/borde analítico, gradiente 2 paradas) | 
| `draw_line` / `stroke_polygon` / polilíneas y paths con trazo sólido | quads de triángulos por segmento (sin AA en uniones) | cápsulas AA por segmento | 
| `fill_polygon` sólido de 3..8 puntos | triangulación ear-clipping con máscara de borde | un único polígono SDF AA | 
| `stroke_circle`/arcos de path (`arc`) | polilínea de segmentos | cápsulas AA alrededor del arco | 
| `fill_rect` / `fill_round_rect` / `stroke_rect` | `RectInstance` SDF (AA analítico existente) | se mantiene (ya era analítico y más rápido) | 
| texto, imágenes, gradientes de 3+ paradas, polígonos >8 puntos, primitivas con transform 3D proyectado | pipelines existentes | se mantienen como fallback | 

Las instancias AA se suben a un storage buffer propio del renderer (`ensure_buffers(..., aa_instance_count)`), se cachean bind group/pipeline y se dibujan en el mismo render pass del grupo (`draw_segment` tras triángulos y antes de glifos). El `clip` del nodo/ancestro se respeta por instancia (`clip` rect en el struct). Límite honesto: el orden de pintado dentro de un mismo grupo dibuja rects → triángulos → AA → glifos → imágenes (igual que antes con rects/triángulos/glifos/imágenes), y los polígonos >8 puntos o con transform 3D siguen usando el fallback triangulado.

## Pruebas y límites

- `tests/instanced_aa_test.cpp` (`ctest -R instanced_aa`): validación CPU, cobertura fraccional en bordes (valores intermedios 0/255 y comparación `aa_width` fina/media/softness), todas las formas, borde `stroke_only`, gradiente lineal, clip, límites de storage buffer, régimen sin crecimiento de buffer/vector y render real de `Canvas2D` a través del renderer con readback verificando cobertura fraccional.
- `tests/shader_surface_test.cpp` y `tests/shader_surface_state_test.cpp` verifican los presets WGSL/estado; `tests/gpu_layer_test.cpp` cubre la capa GPU base.
- Límites: cobertura analítica aproximada para elipse (distancia escalada por el radio menor) y para la parte angular de arcos elípticos (anillo circular exacto; elipse no uniforme usa la misma aproximación radial); polígonos hasta 8 vértices; sin joins miter (cápsulas con tapas redondas); sin blend modes arbitrarios (solo premultiplicado encima); sin MSAA/HDR; colores straight con gradiente de 2 paradas. El pipeline público usa el `TextureFormat` indicado al construirlo (debe coincidir con el target).
