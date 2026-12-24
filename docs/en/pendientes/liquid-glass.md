---
title: "Liquid glass (effect)"
group: pendientes
order: 10
summary: "Glass effect with real refraction (liquid glass) as one more EffectKind: reference kit technique, fit into backdrop barriers, implemented API, and remaining phases."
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

> 🌐 [Leer en español](../../es/pendientes/liquid-glass.md)

# Liquid glass

> **Status:** implemented in `master`. `EffectKind::LiquidGlass`, `LiquidGlass`
> in `style.hpp`, `Element::liquid_glass`, and `effects::liquid_glass`; the shader is
> the line-by-line port of the reference single-lens path, with real mips
> (backdrop service), exact paint surface, environment mirror, cursor
> light, shadow, and hover transition. Verified against the kit's light-button
> demo rendered in headless Chromium at the same scale (see the card in
> `bamboo_text_example`). Pending: cohesion between lenses, droplets/blobs, `radial`/`bezel`
> bends, press light, and glow; SDF for non-rectangular shapes;
> frost pre-pass for very large glasses.

Glass effect with **real refraction** (not just blur): the background deforms,
magnifies in the center, bends at the edge, separates colors, and is tinted, keeping
the node's shape (radii, clip, shapes). The visual reference is
<https://liquidglass.onemorethink.dev/>; its implementation is open source (MIT):
<https://github.com/bilalgursen/liquid-glass>.

## How the reference kit does it

It is React + WebGL2, not a CSS filter. A single canvas draws all the page's glass
"hosts":

- **Two textures per host**: `uBack` (the page behind, with mipmaps for blur) and
  `uFront` (the host's own content).
- **One shader per host** with the shape in SDF and the optics. Content is
  drawn separately and the shader composites the glass with the background.
- **Passes**: copy the backdrop to a texture + `generateMipmap`; for large frosts,
  a low-resolution pre-pass (`FROST_PASS`); the main shader draws a quad
  scissored to the host rect. `BACK_SKIP` lowers mip levels for the background.
- **Components** (`GlassButton`, `GlassInput`, `GlassCard`, etc.) only provide
  layout and a `GlassLayer` as first child; the engine reads `data-glass-*` and
  draws. The material is `clear` or `tinted`, with `tint` and `blur` as props.

### Optical core (what matters to copy)

1. **Shape SDF**: `roundRect` with per-corner radius; `melt` (smooth-union)
   to join droplets/blob. From there come `dist`, `edge = 1 - smoothstep(0, bevel, -dist)`,
   and `dir = normalize(grad(dist))`.
2. **Bevel height and normal**: a height field `height(local, bevel)`;
   `normal = normalize(vec3(-grad * 42 * scale, 1))`. Feeds fresnel, rim, and lights.
3. **Refraction**:
   - `magnified = local / (uMag * h + 1.0)` — center zoom.
   - `bend = -dir * refract * pow(edge, bendCurve)` — the edge bends inward.
   - `split = dispersion * 0.35 * (1 - own)` — chromatic separation.
   - `lod = mix(blurCenter, blurEdge, pow(edge, 1.3))` — more blur at the edge.
   - `bent(p, bend, split, lod)` samples the backdrop **three times** (R, G, B with
     different offsets) using `textureLod`.
4. **Frost**: 32 golden-angle spiral taps, with Gaussian weight and mip LOD
   proportional to sigma (`frosted(p, sigma)`).
5. **Bezel** ("Glisse" variant, MIT): `x = clamp(-dist / bevel)`,
   `pull = bevel.y * (1 - sqrt((2 - x) * x))`,
   `base = center + local/zoom - way * pull`, `spread = way * pull * split`.
6. **Finish**: tint, saturation, fresnel, rim/rim shine, caustic, shadow, glow.
7. **Future, outside v1**: cohesion/melting between neighboring lenses, droplets,
   page sweep.

## Our current system (what already exists)

- `Style::Effect` (`include/bamboo/ui/style.hpp`): `EffectKind { None, Blur }`,
  `blur`, `mask_top`, `mask_bottom`. It is a property of **any** `Element`,
  not of a component.
- `BlurOp` (`src/render/renderer.hpp`): the backdrop barrier recorded during
  paint, with `rect` clipped by clip, `node` (logical box), per-corner `radius`,
  `sigma`, mask, and previous instance counts (rects, glyphs,
  images, rasters, tris).
- `execute_effect_op` (`src/render/effects/effect_backend.cpp`) dispatches by
  `EffectKind` to its own folder (`blur/`). The file comment already defines
  the extension rule: **new `EffectKind` + `execute_*_op` in its folder + a
  case**.
- The current blur: copies the region with padding, dual-filter/box pyramid, cache per
  frame + parameters, and composites with `m_composite_layout` (80 B globals +
  texture + sampler) applying mask and radii.
- The barrier splits the draw group: everything painted before is the backdrop; the
  node and its children are painted **after** the effect.

## How liquid glass fits

There is no need to touch the barrier engine. One more effect is added:

1. **`EffectKind::LiquidGlass`** and a `struct LiquidGlass` inside `Effect`
   (parameters below). `enabled()` also checks this kind.
2. **`BlurOp`** is extended (or renamed to `EffectOp`) with the parameters struct.
   `rect`, `node`, `radius`, and the mask already exist; the shader needs `node` for
   the SDF and `radius` for the corners.
3. **`src/render/effects/liquid_glass/`**: `liquid_glass_effect.cpp` +
   `liquid_glass.wgsl`, with `execute_liquid_glass_op`. A case in
   `effect_backend.cpp`. Zero hardcoding in `renderer.cpp`.
4. **Shader**: same pattern as blur: copy the backdrop (with padding) to a
   temporary target, run the glass shader, and composite back to the scene.
   The shader evaluates the rect+radii SDF, computes normal/bevel, samples the
   backdrop with refraction/dispersion, and writes the glass with blend.
5. **Reuse**: `BlurTarget`/pyramid for the background when `blur > 0`;
   `effect_param_slot()` or its own params buffer for uniforms;
   `m_composite_layout` as a base (add a params bind group if 80 B is not enough).
6. **Cache**: the current key (frame + rect + radii + sigma + mask + previous op)
   is extended with all glass parameters. If the backdrop changes (scroll, animation),
   the key already changes per frame.

## Proposed API

```cpp
namespace bamboo::effects {

struct LiquidGlass {
    // Óptica
    float refraction = 1.0f;   // intensidad del bend en el borde
    float magnify = 0.0f;      // zoom del centro (0 = sin zoom)
    float dispersion = 0.12f;  // separación cromática en el borde
    float bend_curve = 1.6f;   // caída del bend hacia dentro
    float bevel = 0.0f;        // 0 = bend de borde; >0 = ancho del bisel (modo bezel)
    // Material
    float blur = 0.0f;         // frost (sigma en px); 0 = cristal nítido
    float tint = 0.6f;         // 0..1 cuánto tapa el tinte
    Color tint_color = colors::white;
    float saturation = 1.0f;
    // Luz y acabado
    float rim = 1.0f;
    float fresnel = 1.0f;
    float light = 1.0f;
    float light_angle = 315.0f; // luz desde arriba-izquierda
    // Máscara (misma semántica que blur)
    float mask_top = 0.0f;
    float mask_bottom = 1.0f;
};

// Adjunta el efecto a cualquier Element; no crea un componente.
Element& liquid_glass(Element& element, const LiquidGlass& params = {});

} // namespace bamboo::effects
```

- `effects` manifest props: `kind = "liquid_glass"`, `refraction`,
  `magnify`, `dispersion`, `bevel`, `blur`, `tint`, `tint_color`, `saturation`,
  `rim`, `fresnel`. Defaults in the manifest, not in code.
- The typed API (`effects::liquid_glass`) is the path for callbacks/animation; the
  registry is the declarative path.

## Compatibility with containers, shapes, buttons, and inputs

- **Containers**: any `Element` can carry the effect; it is a property of
  `Style`, not a component. `panel`, `card`, `resize`, `scroll`, etc. work
  the same.
- **Shapes**: v1 uses rect + per-corner radii (what `BlurOp` already carries). v2
  adds `ShapeKind` (rect/line/polygon/ellipse) to the op and evaluates the same SDF in
  WGSL; until then, the effect is clipped to the box.
- **Buttons and inputs**: the effect is applied to the node; the node's `bg` must be
  translucent (or the glass defines the background) and the content (text/icon) is painted
  on top, as in the current blur. Component integration is a `material`
  (`clear`/`tinted`) + `tint` prop that configures the effect, without hardcoding
  the component in the renderer.
- **Layers/overlays**: the barrier already works at any `index`; the glass
  runs in the corresponding group.
- **Clip and rounded**: clipped `rect` and `radius` already travel in the op; the shader
  must use them for the SDF and the mask.

## Phases

0. **Offline visual prototype**: isolated WGSL shader against a test texture
   (not integrated), calibrate `refraction`, `magnify`, `dispersion`, `bevel`,
   `blur`, and tint.
1. **Infrastructure**: `EffectKind`, struct, op, folder, pipeline, base shader
   (rect+radii SDF, refraction + blur LOD), API, and manifest.
2. **Optics**: normal/bevel, fresnel, rim, dispersion, tint/saturation,
   highlight; side-by-side comparison with the reference.
3. **Shapes**: polygon/ellipse SDF, clip, superellipse, per-side borders.
4. **Components**: `button`, `input`, `card`, `panel` with `material`/`tint`;
   examples in `examples/text`.
5. **Performance**: cache, downscale, frost pass, GPU budget, and benchmarks
   (`frame`, `idle`, startup) on the iGPU.
6. **Docs and tests**: `docs/en/components/effects.md`, headless/PNG tests, and
   visual comparison.

## Risks and decisions

- **Cost on iGPU (HD 2500)**: the shader with 3 samples + blur is expensive. Use
  blur cache/pyramid, LOD, and limit taps; measure before generalizing.
- **Sampling and writing the scene**: cannot be done in the same pass. Copy to a
  temporary target (blur pattern) and composite; padding must cover the maximum
  refraction displacement.
- **`Effect`/`BlurOp` size**: adds ~40 B per node/op; acceptable, but
  measure the impact on the tree and memory.
- **Readability**: dispersion and tint can lower contrast; defaults as bounds and
  a warning in docs.
- **Non-rectangular shapes**: without shared SDF, the effect is clipped to the box;
  document it until phase 3.
- **Outside v1**: cohesion/melting, droplets, sweep, `uFront` (refracting the
  node's own content). They can be added later without changing the base API.

## Acceptance criteria

- A `button`, an `input`, a `card`, and a container with `liquid_glass` look
  refracted and blurred, with no component-specific code in the renderer.
- Works with `rounded`, `clip`, `index`, scroll, and overlays.
- No regressions in `frame` p95 or startup; effect cost is measured.
- Tests and documentation updated.

## References

- Demo: <https://liquidglass.onemorethink.dev/>
- Code (MIT): <https://github.com/bilalgursen/liquid-glass>
- Bezel: Glisse (<https://github.com/0kzh/glisse>, MIT)
- Our system: `docs/en/components/effects.md`, `include/bamboo/ui/style.hpp`,
  `src/render/effects/`, `src/render/renderer.hpp` (`BlurOp`).
