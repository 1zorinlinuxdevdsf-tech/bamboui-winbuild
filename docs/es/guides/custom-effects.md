---
title: "Efectos post-proceso WGSL data-driven"
group: guides
order: 174
summary: "Formato shaders/effects/<id>/effect.json + pases WGSL con ping-pong, uniforms/escala, PostEffectChain, integración con Element::effect/post_process y efectos CRT, dither y bloom."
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

> 🌐 [Read in English](../../en/guides/custom-effects.md)

# Efectos post-proceso data-driven

Los efectos post-proceso del usuario viven como datos en `shaders/effects/<id>/effect.json` y sus `.wgsl` hermanos. `cmake/BambooShaders.cmake` los valida y embebe; `PostEffectLibrary` (`src/effects/post_effect_library.cpp`) los carga y recarga desde disco (`poll_assets()`).

## Formato

```json
{
  "id": "bloom",
  "schema": 1,
  "name": "Bloom + Vignette",
  "description": "…",
  "attribution": "…",
  "license": "MIT",
  "resolution_scale": 1.0,
  "passes": [
    { "shader": "bright.wgsl", "vertex": "vs_main", "fragment": "fs_main" },
    { "shader": "blur.wgsl",   "vertex": "vs_main", "fragment": "fs_main" },
    { "shader": "composite.wgsl", "vertex": "vs_main", "fragment": "fs_main" }
  ],
  "uniforms": {
    "threshold": { "type": "number", "default": 0.62, "min": 0, "max": 1, "slot": 0, "component": 0 },
    "tint": { "type": "color", "default": "#ffffff", "slot": 1, "component": 0 }
  }
}
```

Validación: `id` = carpeta; `schema=1`; `name/description/attribution/license` obligatorios; `passes` no vacío y máximo 12 pases por barrera; cada `shader` debe existir y definir sus `fn <vertex>(`/`fn <fragment>(`; `uniforms` con las mismas reglas que shader surfaces (slots 0..7, componentes 0..3, sin solapes, `number`/`color`, defaults obligatorios, `min<=max`); `resolution_scale` en `[0.125, 4]`.

### Uniforms y bindings de pase

Cada pase recibe `EffectUniforms` (160 bytes) en `@group(0) @binding(0)`:

```wgsl
struct EffectUniforms {
    resolution: vec2<f32>, // tamaño del target del pase (px)
    texel_size: vec2<f32>, // 1/resolution
    time: f32,
    scale: f32,            // resolution_scale
    _pad0: f32,
    _pad1: f32,
    params: array<vec4<f32>, 8>, // parámetros empaquetados por slot
};
@group(0) @binding(1) var src_tex: texture_2d<f32>;    // salida del pase anterior (o entrada original)
@group(0) @binding(2) var src_sampler: sampler;
@group(0) @binding(3) var input_tex: texture_2d<f32>; // contenido original capturado
```

El vertex shader `vs_main(@builtin(vertex_index))` dibuja un triángulo fullscreen. El fragmento devuelve straight RGBA; el último pase se compone de vuelta al nodo con máscara de radio de esquina y el blend premultiplied del renderer.

## Ejecución: captura + ping-pong

`Renderer::execute_custom_post_op()` (`src/render/effects/custom_effect.cpp`) se dispara desde una barrera `EffectKind::CustomPost` emitida **después del contenido del nodo** (como grain): captura la región visible del nodo a una textura fuente `m_format`, ejecuta los pases del manifiesto alternando dos targets scratch (ping-pong) a resolución `region * resolution_scale`, cada pase lee `src_tex` (anterior) y `input_tex` (original), y el resultado final se compone con `m_composite_pipeline` respetando `rect`, `radius`, `node` y el clip. Los pipelines se crean con `bamboo::gpu::PipelineCache` por `id:hash`; shaders inválidos se registran y el contenido original queda intacto (no rompe el frame). Un frame con efecto post-proceso entra por el camino de efectos (full/daño seguro).

## Efectos incluidos

| Id | Pases | Qué hace |
| --- | --- | --- |
| `crt` | 1 | curvatura de pantalla, aberración cromática por canales, scanlines, flicker, saturación y viñeta |
| `dither` | 1 | posterize + Bayer 4×4 ordenado, pixelado opcional, contraste y duotono con tinte |
| `bloom` | 3 | `bright` (extrae luminancia sobre umbral) → `blur` (gaussiana 5×5 escalada por `radius`) → `composite` (bloom + original + exposición + viñeta) |

## API pública e integración con Element

`include/bamboo/effects/PostEffectLibrary.hpp`: `PostEffectManifest`, `parse_post_effect_manifest()`, `PostEffectLibrary` (`find`, `effects`, `reload_if_changed`), `library()`, `poll_assets()`.

`include/bamboo/effects/PostEffectChain.hpp`:

```cpp
effects::PostEffectChain chain;
chain.add("crt");           // valida contra la librería
chain.add("bloom");
chain.set_number(0, "curvature", 0.2);
chain.set_color(1, "tint", "primary");
auto plan = chain.plan();   // pases concatenados + quién escribe el target final
```

`effects::make_post_effect(id, numbers, colors, &error)` empaqueta el manifiesto y overrides (validados/clampados) en un `Effect` con `kind == EffectKind::CustomPost`, `post_effect_id` y `post_params[32]`. Se aplica con la API existente de `Element` o con el helper del componente effects:

```cpp
#include <bamboo/components/effects/EffectsApi.hpp>
using namespace bamboo;
effects::post_process(panel, "crt", {{"scanline_intensity", 0.4}, {"curvature", 0.12}});
// overrides de color solo para efectos que declaren uniforms de tipo color, p. ej. bloom:
effects::post_process(glow, "bloom", {{"intensity", 1.2}}, {{"tint", "primary"}});
// o con Effect directo:
Effect fx = effects::make_post_effect("bloom", {{"intensity", 1.4}});
panel.effect(fx);
```

Por el registro genérico, el componente `effects` acepta `kind: "custom"`/`"post_process"` con props `custom_effect` (id) y `custom_params` (string JSON de overrides), p. ej. `Props{}.set("kind","custom").set("custom_effect","dither").set("custom_params","{\"levels\":4}")`. `Effect::mix` interpola los `post_params` entre estilos hover; `Effect::enabled()` es true cuando el id no está vacío.

## Pruebas y ejemplo

`tests/gpu_effects_test.cpp` (`ctest -R gpu_effects`) valida manifiestos, errores de esquema, empaquetado/clamping, cadena/ping-pong plan, integración con `Element` y compilación GPU de todos los pases. `examples/gpu_showcase` muestra CRT, dither y bloom aplicados a paneles reales con captura.

## Límites honestos

- Máximo 12 pases por efecto/barrera (presupuesto de slots uniform del renderer) y 8 slots de parámetros de 4 componentes por efecto.
- No hay feedback temporal entre frames (sin buffers persistentes/trails) ni lectura de texturas del escenario aparte de la entrada original y la salida previa.
- El efecto se aplica al contenido propio del nodo (post-content), no al backdrop; para un efecto de pantalla completa, aplícalo al nodo raíz/panel que cubra esa región.
- Cada pase crea su bind group por frame (los pipelines y targets sí se cachean); el coste es aceptable para 1–3 efectos, no está optimizado para decenas de barreras.
- Con efectos presentes en el árbol, el renderer desactiva el fast-path de traslación de scroll en frames parciales: si un nodo con efecto intersecta una banda expuesta, el efecto debe recalcularse sobre contenido crudo y no sobre píxeles ya procesados; el coste es un frame de daño normal durante el scroll. Los frames parciales de nodos con efecto usan el camino de daño seguro (el efecto se recalcula completo cuando su nodo está dañado).
