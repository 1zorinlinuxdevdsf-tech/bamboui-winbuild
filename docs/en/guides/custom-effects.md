---
title: "Data-driven WGSL post-process effects"
group: guides
order: 174
summary: "Format shaders/effects/<id>/effect.json + WGSL ping-pong passes, uniforms/scale, PostEffectChain, Element::effect/post_process integration, and CRT, dither, and bloom effects."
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

> 🌐 [Leer en español](../../es/guides/custom-effects.md)

# Data-driven post-process effects

User post-process effects live as data in `shaders/effects/<id>/effect.json` and their sibling `.wgsl` files. `cmake/BambooShaders.cmake` validates and embeds them; `PostEffectLibrary` (`src/effects/post_effect_library.cpp`) loads and reloads them from disk (`poll_assets()`).

## Format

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

Validation: `id` = folder; `schema=1`; `name/description/attribution/license` mandatory; `passes` non-empty and at most 12 passes per barrier; each `shader` must exist and define its `fn <vertex>(`/`fn <fragment>(`; `uniforms` with the same rules as shader surfaces (slots 0..7, components 0..3, no overlaps, `number`/`color`, mandatory defaults, `min<=max`); `resolution_scale` in `[0.125, 4]`.

### Pass uniforms and bindings

Each pass receives `EffectUniforms` (160 bytes) at `@group(0) @binding(0)`:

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

The vertex shader `vs_main(@builtin(vertex_index))` draws a fullscreen triangle. The fragment returns straight RGBA; the last pass is composited back to the node with corner-radius mask and the renderer's premultiplied blend.

## Execution: capture + ping-pong

`Renderer::execute_custom_post_op()` (`src/render/effects/custom_effect.cpp`) is triggered by an `EffectKind::CustomPost` barrier emitted **after the node's content** (like grain): it captures the node's visible region to a source texture `m_format`, runs the manifest passes alternating two scratch targets (ping-pong) at resolution `region * resolution_scale`, each pass reads `src_tex` (previous) and `input_tex` (original), and the final result is composited with `m_composite_pipeline` respecting `rect`, `radius`, `node`, and clip. Pipelines are created with `bamboo::gpu::PipelineCache` by `id:hash`; invalid shaders are logged and original content stays untouched (does not break the frame). A frame with a post-process effect enters through the effect path (full/safe damage).

## Included effects

| Id | Passes | What it does |
| --- | --- | --- |
| `crt` | 1 | screen curvature, per-channel chromatic aberration, scanlines, flicker, saturation, and vignette |
| `dither` | 1 | posterize + ordered 4×4 Bayer dithering, optional pixelation, contrast, and duotone tint |
| `bloom` | 3 | `bright` (extracts luminance above threshold) → `blur` (5×5 Gaussian scaled by `radius`) → `composite` (bloom + original + exposure + vignette) |

## Public API and Element integration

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

`effects::make_post_effect(id, numbers, colors, &error)` packages the manifest and overrides (validated/clamped) into an `Effect` with `kind == EffectKind::CustomPost`, `post_effect_id`, and `post_params[32]`. It is applied with the existing `Element` API or the effects component helper:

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

Through the generic registry, the `effects` component accepts `kind: "custom"`/`"post_process"` with `custom_effect` (id) and `custom_params` (JSON string of overrides) props, e.g., `Props{}.set("kind","custom").set("custom_effect","dither").set("custom_params","{\"levels\":4}")`. `Effect::mix` interpolates `post_params` between hover styles; `Effect::enabled()` is true when the id is non-empty.

## Tests and example

`tests/gpu_effects_test.cpp` (`ctest -R gpu_effects`) validates manifests, schema errors, packaging/clamping, chain/ping-pong plan, `Element` integration, and GPU compilation of all passes. `examples/gpu_showcase` shows CRT, dither, and bloom applied to real panels with capture.

## Honest limits

- At most 12 passes per effect/barrier (renderer uniform slot budget) and 8 parameter slots of 4 components per effect.
- No temporal feedback between frames (no persistent buffers/trails) and no reading scene textures beyond the original input and previous output.
- The effect applies to the node's own content (post-content), not the backdrop; for a fullscreen effect, apply it to the root/panel node covering that region.
- Each pass creates its bind group per frame (pipelines and targets are cached); cost is acceptable for 1–3 effects, not optimized for dozens of barriers.
- With effects present in the tree, the renderer disables the scroll-translation fast path on partial frames: if an effected node intersects an exposed band, the effect must be recomputed on raw content and not on already processed pixels; cost is a normal damage frame during scroll. Partial frames of effected nodes use the safe damage path (the effect recomputes fully when its node is damaged).
