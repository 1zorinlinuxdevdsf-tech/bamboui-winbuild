---
title: "Renderer"
group: architecture
order: 20
summary: "Dawn/WebGPU with WGSL shaders (Tint at startup) or baked SPIR-V, one instanced pass per family, pre-baked glyph atlas, effect barriers, backdrop service with mipmaps, and paint order with images."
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

> 🌐 [Leer en español](../../es/architecture/renderer.md)

# Renderer

The renderer is 100% GPU on **WebGPU via Dawn**: the same pair of WGSL shaders
works on every platform Dawn covers (Vulkan on Linux here; the
README points to D3D12, Metal, and browser). This page describes the real pieces
in `src/render/` and `shaders/`.

## Instances, not per-node geometry

Each family draws with one instanced draw over a storage buffer:

| Family | Shader | Instance | What it covers |
| --- | --- | --- | --- |
| Rect | `shaders/rect.wgsl` | `RectInstance` | Fill, per-corner radius, border, analytic shadow, gradient, and per-rect clip — all in one SDF. The instance kind field selects another SDF: the same instance describes a line at any angle, a regular polygon, or an ellipse at the same cost. |
| Text | `shaders/text.wgsl` | `GlyphInstance` | Glyph quads sampling the RGBA8 atlas (per-channel coverage for LCD subpixel and premultiplied color glyphs, e.g., emoji). |
| Image | `shaders/image.wgsl` | `ImageInstance` | Raster photos, rasterized SVG icons, and GIF frames, with per-instance tint and radius. |
| Triangles | `shaders/tri.wgsl` | loose vertices | Tessellated polygons (selection blobs, rounded polygons) with edge-only AA so seams do not show. |
| Instanced AA shapes | `shaders/instanced_shapes.wgsl` | `AaGpuInstance` (240 bytes) | Circles/ellipses, capsules/lines, arcs/rings, rounded rects, and polygons ≤8 for Canvas2D (and public `bamboo::gpu::InstancedShapes` API): analytic SDF + `fwidth(d)` coverage, `aa_width`/`softness`, 2-stop gradient, and per-instance rect clip. |

Anti-aliasing is analytic in the SDF (pixel width derived from
distance), not multisampling: there is no MSAA in the tree. The instanced shape batch
(`m_aa_instances`/`m_aa_buffer`) is uploaded with the rest of the instances and
drawn after triangles and before glyphs within each group; polygons with >8
points, gradients with 3+ stops, and 3D transforms still use the existing
SDF/triangulated batches.

## WGSL by default, baked SPIR-V optional

At configure time, CMake compiles each shader to SPIR-V with Dawn's bundled
Tint (one module per stage and entry) and embeds it as a generated header.
At runtime there are two paths:

- **WGSL (default)**: the renderer compiles WGSL in-process with Tint at
  startup. It is the winning path in the archived run on this machine
  in [Benchmarks](../guides/benchmarks.md).
- **SPIR-V**: with `BAMBOO_SPIRV` set, modules come from the baked
  blobs and nothing is compiled at startup.

Switching paths is an environment variable, not a rebuild.

## The glyph atlas is baked

The first frame never rasterizes hundreds of glyphs with FreeType: a build
step (`tools/bake_glyph_atlas.cpp`) rasterizes embedded Inter into an atlas
binary plus generated metadata, and CMake embeds it into the library
as a .rodata symbol next to the font itself. In steady state, a new glyph missing
from the baked atlas is rasterized once and uploaded; the benchmark snapshot counts
baked hits (baked_glyph_hits). The rest of the glyphs are rasterized on
demand at device resolution (quantized subpixel variants, GPUI style: 4 in X)
into an RGBA8 atlas with a shelf packer; the baked atlas only covers integer-pixel
variants of the embedded face, and the shader combines coverage, contrast on dark,
and, for color glyphs, the premultiplied color itself. The icon atlas, by contrast, is
created lazily on the first icon: an app with no icons does not pay for it.

## Paint layers and effect barriers

The tree is painted in ascending index layers (0 = base tree). Within
each layer, paint accumulates the four families and records **barriers** in
paint order (`BlurOp` in `src/render/renderer.hpp`). A barrier splits the
batch: everything before it is the backdrop the effect reads, and the node with its
content is painted after. `execute_effect_op`
(`src/render/effects/effect_backend.cpp`) dispatches by `EffectKind`; a new
effect is an `EffectKind`, an `execute_*_op` in its folder under
`src/render/effects/`, and a `case`, without touching the barrier engine.

Each barrier carries what an effect needs from the tree, already resolved at
paint time:

| Field | What it is |
| --- | --- |
| `rect` / `node` | Visible (clipped) rect and the node's logical box. |
| `radius` | Per-corner radii, for the shape SDF. |
| `clip` | Ancestor clip: whatever an effect paints outside the box (the glass shadow) stays inside. |
| `surface` | Color of the nearest painted ancestor: the surface the node sits on (backgrounds and gradients accumulate during traversal). |
| `mask_top` / `mask_bottom` | Vertical mask. |
| `glass` | Glass parameters (`LiquidGlass`). |

While the scene has a background effect, frames are full: partial
rendering only repaints damage and the effect would read the retained texture
instead of the real backdrop.

### Grain: post-content barrier

`EffectKind::Grain` is the exception to "backdrop before node" order: its
barrier is recorded at the end of the node's `paint`, after its
background, text, and children have been painted. The backend captures that region with
`capture_backdrop` and writes it back with noise and Bayer dithering from
`grain.wgsl`; the barrier stays before scrollbars and later siblings, which
therefore are not textured. The shader shares the `vs_main` vertex
and composite bind groups; only the fragment changes.

### Vibrancy: blur + material composite

`EffectKind::Vibrancy` reuses `execute_blur_op`: after the blur
pyramid/cache, the composite picks `m_vibrancy_pipeline` (`vs_main` + `fs_vibrancy`) and
an extra 32-byte uniform binding with saturation, brightness, contrast, and tint.
The shared composite layout, blit, and glass do not change. The blurred
texture is cached the same way: if only the grade or tint changes, the
blur is reused and only the material composite runs.

### Border beam: overlay without capture

`EffectKind::BorderBeam` also uses the post-content barrier, but does not
capture the scene: the backend draws a quad expanded by the glow with its
own shader (`vs_beam`/`fs_beam`, 112-byte uniform with rect, node,
radii, parameters, and two colors) and the same premultiplied blend. The ring
and glow falloff are computed with the rounded-rect SDF. No texture,
no copy, and no mips: it is the cheapest of the three surface effects.

## Backdrop service (mipmaps)

`src/render/effects/backdrop/` is infrastructure shared by effects:
`capture_backdrop(encoder, x, y, w, h, max_lod, out)` copies a region of the
scene (device px) into a reusable slot (1024²/2048²) with a full mip chain
and builds **only the levels the effect will read**, each
with a 2× downsample pass (`mip_down.wgsl`) scissored to the
region. The sampler is trilinear, so an effect reads the backdrop at
any blur level with `textureSampleLevel`, just like WebGL's `textureLod`.
The pipeline and texture are created lazily on the first
capture: an app with no effects that use it pays nothing.

Blur keeps its own path (dual-filter pyramid, compute box, and
per-barrier cache) because it is optimized for large blurs with a single
level; liquid glass uses the service because it reads many different levels
in the same pixel (edge, center, mirror, frost).

## Effect budget and resource reuse

Effect optimization keeps **the same quality and the same
equations** as the original kernels; what is trimmed is plumbing work
and redundant state:

- **Blur:** the default blur is still the dual-filter pyramid from
  `master` (13 taps down, 9 up, `effects.wgsl`) with its per-barrier
  cache. It is not replaced by an approximation nor downscaled.
- **Liquid glass:** the exact math of 32 golden-angle taps with Gaussian weights
  and the 3-ring × 3-sample mirror (18 `around`) is preserved;
  only constants are precomputed, loops unrolled, and LOD and clamps
  hoisted out of pixels.
- **Border beam:** early exit inside the rect (does not compute glow
  where it is not visible) and arithmetic angle wrap instead of branches; same
  rounded-rect SDF.
- **Backdrop:** the service uses two reusable scratch slots (1024² and
  2048²) and avoids recreating textures per barrier; the blur target pool
  resets its `in_use` flag every frame so textures return to the
  pool instead of accumulating (the cause of `VK_ERROR_OUT_OF_DEVICE_MEMORY` in
  scenes with many effects).
- **Swapchain and copies:** when the output target supports `CopyDst`, the
  `retained → swapchain` copy goes direct; if not, it falls back to the
  intermediate copy path. The Dawn context requests `TextureBinding` / `CopyDst`
  only when the effect path needs them.
- **Clear and damage:** `LoadOp::Undefined` is used when Dawn exposes
  `DawnAllowUndefinedLoadStoreOp` (with fallback to `Load` when the feature
  is absent); the partial clear is skipped if the damage is already covered by the
  full frame, and damage is clipped by node/viewport before the pass.
- **Scroll by translation:** a viewport that only changes offset reuses
  the retained region shifted and repaints the exposed borders. Scrollbars
  live in window space (they do not move with content):
  besides damaging their current track, the track shifted by delta is also damaged,
  because the translated copy drags its old pixels along and would leave a trail
  when scrolling on the other axis (the horizontal bar stretched while scrolling
  vertically, or the vertical bar while scrolling horizontally).
- **Rect shader:** circle fast path in `shaders/rect.wgsl` to avoid
  evaluating the generic rounded-rect SDF on circular shapes.
- **Stress scene:** `examples/effects_lab` puts everything together (liquid
  glass, blur, vibrancy, grain, border beam, shadows, paint-only animations,
  and all component families) to measure that these optimizations
  sustain 60 fps without changing visual quality; see
  [Benchmarks](../guides/benchmarks.md) §"Effect stress".

## Explicit damage from retained bindings

`Renderer::render(..., const DamageHint* hint)` accepts damage rects already
computed by the binding engine. With a hint:

- The global per-node snapshot is skipped (the tree is not walked hashing
  paint) and only the indicated rects are drawn with scissor over the retained
  texture.
- If damage covers more than 60% of the viewport, or the hint asks for a full frame, it
  draws directly to the target without copying the entire retained texture.
- If the global context (viewport, font generation, caret, theme) or the
  retained texture size changed, a full frame is forced.
- If there are backdrop effects, or there is no hint (rebuild, hover, caret, scroll,
  effects), the classic structural-path snapshot path and
  scroll translation reuse are used. Frames with any enabled effect
  (`frame_has_any_effect`) ignore the explicit hint and take the classic/full safe
  path.
- `BAMBOO_DAMAGE_DEBUG=1` includes `update=<global|structural|layout-incremental|
paint(bindings)|manual>` in the `[dmg]` line, read from `Frame::update_mode()`;
  the previous format is preserved and the field is additive.

Hint rects are expanded with `style_visual_bounds` (shadows and border
beam), the same rule used by the snapshot. Any texture/paint animation
that does not go through bindings still works through the classic path.
Details in [Retained updates and bindings](../guides/retained-updates.md).

## Effects that read the pointer

`Frame::pointer()` stores the pointer position the host sees. An effect
can use it during paint (the liquid glass rim tilts toward the cursor).
The renderer exposes `has_pointer_effects()` after each frame, and the host
only repaints on every pointer move while that remains true.

## Paint order with images

A segment draws rects, triangles, glyphs, and icons, and then raster
images. So that a node painted after an overlapping image (text
over a photo) stays on top, paint opens a new segment with an effectless
barrier (`EffectKind::None`) right before that node. Images
that are only side by side do not generate barriers, and effectless
barriers do not force the scene target.
## Images and GIF

Raster decodes run in the background per family
(`prefetch_images` is safe before init: only upload needs the
GPU), and the renderer exposes the next animation deadline so the host
wakes only when the next GIF frame is due.

## Next steps

- [Layout and text](layout-and-text.md) — what arrives already measured at paint.
- [Benchmarks](../guides/benchmarks.md) — device/surface/pipeline phases overlapped with the build.


## Public GPU layer, custom surfaces, and data-driven effects

`include/bamboo/gpu/` (implementation in `src/gpu/`) exposes a modular API
on Dawn: `Device`, `Buffer/Texture/TextureView/Sampler`, `ShaderModule`
with compilation diagnostics, `PipelineCache` keyed by WGSL+state hash,
`BindGroupLayout/BindGroup`, `OffscreenTarget`, `CommandEncoder/RenderPass`, and
`GpuLimits` parseable from JSON. The renderer creates a wrapper around its active device
(`src/gpu/bridge.*`) only for the new modules; the hot rect/glyph/image path
still uses Dawn directly with no added cost when there
are no custom nodes.

In `Renderer::paint()` a node with `Node::custom_paint` adds:
- For `Canvas2D` (`paint_canvas_batches`, `src/render/canvas_batches.cpp`):
  SDF instances (`RectInstance`), **analytic-AA shape instances**
  (`AaInstanceList` → `m_aa_instances`, shader `shaders/instanced_shapes.wgsl`),
  edge-masked triangles, glyphs, and images directly to the
  existing batches, with clip/transform/opacity. The AA batch is uploaded to its
  own cached storage buffer and drawn after triangles and before
  glyphs.
- For shader surfaces: an `EffectKind::CustomSurface` barrier that uses a
  cached GPU plan (`src/render/shader_surface_gpu.*`) with RGBA16F/RGBA8 ping-pong
  state textures and declarative passes (the last one writes the final
  RGBA8 target), composited with `shaders/surface.wgsl` (radii SDF,
  clip-path, projected 2D/3D quad, opacity). Interaction/time state
  is integrated without the GPU in `src/render/shader_surface_runtime.*` and packed
  into the 448-byte uniform; targets, bind groups, and pipelines are cached
  per preset/params/instance/size. `content_signature(now)` includes events
  and time controls in addition to `paint_hz`, so repaint is local
  to the node's rect. Invalid WGSL produces a colored placeholder and a log,
  never a crash. Scene3D reuses the same barrier with an RGBA8 target + Depth32Float.
- For native surfaces (`CustomPaintKind::NativeSurface`, `src/render/gpu_surfaces.cpp`):
  PRIMITIVES are converted to a host `Canvas2D` and routed to `paint_canvas_batches`
  directly in `Renderer::paint()`; PIXELS upload the plugin stride buffer to a
  persistent RGBA8/BGRA8 texture (`native_serial` guards re-upload);
  SHARED_TEXTURE imports/reuses `bamboo::gpu::SharedTexture` and registers it in
  `m_pending_native_shared_textures` so `end_access()` runs only after
  `m_queue.Submit`; GPU_COMMANDS creates/reuses an RGBA8 offscreen target, calls
  `NativeSurface::render_gpu` through the C GPU table with its own command
  encoder, submits it, and composites the target. All modes reuse the
  `SurfaceInstance` compositor for radius/clip/clip-path/transform/opacity and
  call `CustomPaintSource::frame_complete()` after submission to release plugin
  frames safely.
- For post-process effects (`EffectKind::CustomPost`, `src/render/effects/
  custom_effect.cpp`): captures the node's region, runs the manifest passes
  over two scratch ping-pong targets (each pass reads the previous output and the original input),
  and composites with the corner mask.

`shaders/text.wgsl` adds a `text_gradients` storage binding with an
8-`vec4` structure per gradient; when `Style::text_gradient` is active (or a CSS clip
animates `background-image` on a text node) the renderer assigns a gradient id
(`GlyphInstance::params[2]`) and the fragment shader blends the
up to 4 stops in node space before applying coverage/subpixel.
The cost without `text_gradient` is a `params.z > 0.5` branch never taken; the
size of `GlyphInstance` does not grow.
