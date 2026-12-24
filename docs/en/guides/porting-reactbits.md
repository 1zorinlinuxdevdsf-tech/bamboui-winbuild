---
title: "Porting React Bits to BamboUI (1:1 replicas)"
group: guides
order: 175
summary: "1:1 React Bits ports (David Haz): 8 backgrounds (Aurora, Plasma, Orb, Galaxy, RippleGrid in WGSL with state/events/springs/time; DotGrid, Particles, Waves in Canvas2D with analytic AA batch) and 4+1 components (Aurora, TiltedCard, ShinyText, CountUp, SpotlightCard), with exact sources, real defaults, MIT + Commons Clause v1.0 license, mappings, and honest limits."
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

> 🌐 [Leer en español](../../es/guides/porting-reactbits.md)

# Porting React Bits to BamboUI

This branch replaces earlier approximations with **1:1 replicas of real [React Bits](https://reactbits.dev) components** (repo [DavidHDev/react-bits](https://github.com/DavidHDev/react-bits), author **David Haz**). The `main` source code (JSX/CSS/GLSL) and the real `LICENSE.md` were consulted:

> **MIT + Commons Clause License Condition v1.0 — Copyright (c) 2026 David Haz**
> Broad permission as part of an application/product; the Commons Clause prohibits selling, sublicensing, or redistributing the components themselves (standalone, packaged, or as a port). In BamboUI each JSON manifest (`components/<id>/data/component.json`, `shaders/surfaces/<id>.json`), each WGSL header, and each page cites component, source file, URL, license, and authorship.

## 1:1 mapping table

### Backgrounds (showcase section 1)

| React Bits (exact source in `src/content/…`) | Our module | Implementation | Real defaults/params | Differences/limitations |
| --- | --- | --- | --- | --- |
| **Aurora** — `Backgrounds/Aurora/Aurora.jsx` | `shaders/surfaces/aurora.{json,wgsl}` + `components/aurora` | WGSL: `snoise2`, permute/mod289, sRGB→OKLab→OKLCH + `unwrapHues`, 3 layers, smootherstep, dither; `alpha_mode: premultiplied`; smoothed pointer reach (ease .6/.9/1.4); **intro via `timing.z` (2.4 s) from mount**; `time` override/offset/speed via API | `colorStops ['#5227FF','#7cff67','#5227FF']` (up to 5), `amplitude 1`, `blend .5`, `height .45`, `scale 1`, `glow .6`, `brightness 1`, `layers 1`, `speed 1`, `direction top`, `lightMode false` | React Bits `time` prop is modeled as surface-global `time_override`/`time_offset` (not the original `*speed*0.1` factor); the rest is the same math |
| **Plasma** — `Backgrounds/Plasma/Plasma.jsx` | `shaders/surfaces/plasma.{json,wgsl}` | WGSL fuses the 2 passes (volume 60 steps + composite) inline in float; **declarative pointer spring 40/11** (substeps 4) for yaw/pitch with centered target on leave (`u.pointer_smooth`), presence with `enter_ease .25`/`leave_ease .5`; 1.6 s intro via `timing.z` | `color '#a6a3b8'`, `speed 1`, `scale 1`, `twist 1`, `wave 1`, `softness .5`, `shine 1`, `brightness 1`, `grain .04`, `quality .75` (→ `resolution_scale .5` for cost) | `heatX/heatY` uses the spring-smoothed pointer instead of the original exponential 8 follow; yaw/pitch integrate the same 40/11 spring; 8-bit volume dither omitted (inline float) |
| **Orb** — `Backgrounds/Orb/Orb.jsx` | `shaders/surfaces/orb.{json,wgsl}` | WGSL: `hash33`, `snoise3`, `light1/light2`, `draw()`, `toPlane()` 3D tilt; **pointer spring 70/7**; **2×1 RGBA16F sim pass**: pulse/pulseSpeed/echo/kick + swirl/orbit/rotation/hover; click adds `pulseSpeed += 0.9*strength`, `kick=2.2`, `echo=0`; echo fills in 1.2 s; 1.1 s reveal via `timing.z`; `click_pulse` param | `colors ['#9c43fe','#4cc2e9','#101499']`, `backgroundColor '#000000'`, `size 1`, `glow 1`, `bleed 1`, `wobble 1`, `highlight 1`, `trail 1`, `tiltX/Y 0`, `speed 1`, `hoverIntensity 1`, `rotateOnHover true`, `followCursor true`, `clickPulse true`, `intro true` | Hover/reach range uses the 70/7 smoothed pointer and `reach` is derived from it (not an independent spring over the `reach` vector): same constant and same zone, minor trajectory difference; `toOrb`/tilt/rotate is ported in simulation and render |
| **Galaxy** — `Backgrounds/Galaxy/Galaxy.jsx` | `shaders/surfaces/galaxy.{json,wgsl}` | WGSL: `Hash21`, `tri/tris/trisn`, `hsv2rgb`, `Star` with warp, `StarLayer` 2..8 layers, pointer REPEL, optional palette, twinkle; **1×1 RGBA16F sim pass** with accumulated depth and boost: **clickWarp** adds +1 (cap 1.6), decays `exp(-1.3 dt)`; 2.2 s intro with initial boost; `click_warp` param | `focal [.5,.5]`, `rotation [1,0]`, `starSpeed .5`, `density 1`, `hueShift 140`, `speed 1`, `glowIntensity .3`, `saturation 0`, `mouseRepulsion true`, `repulsionStrength 2`, `twinkleIntensity .3`, `rotationSpeed .1`, `transparent true`, `starSize 1`, `flareIntensity 1`, `layers 4`, `clickWarp true` | `depth` is integrated in the state pass with `dt` and `boost`; repulsion uses the smoothed pointer (`ease 0.325` same as original follow); `variation` does not exist in the original |
| **RippleGrid** — `Backgrounds/RippleGrid/RippleGrid.jsx` | `shaders/surfaces/ripple_grid.{json,wgsl}` | WGSL: grid SDF lines/dots/cross, shockwaves, perspective tilt, glow/far/fade; **13×1 RGBA16F sim pass**: 12 persistent ripples `(x,y,age,strength)` + control texel `(prev pointer, travel, next auto)`; clicks (strength 1.2), drag with threshold `cellSize*1.6` (strength 0.32), auto-ripples every `rippleInterval` (0.4 s + k·interval), intro (1.6 s) with initial ripple; `click_ripple` param | `color '#ffffff'`, `variant lines`, `cellSize 48`, `lineWidth 1`, `glow .6`, `rippleStrength 1`, `rippleSpeed 1`, `rippleSize 1`, `autoRipple center`, `rippleInterval 2.6`, `tilt 0`, `rotation 0`, `fade .5`, `clickRipple true` | `autoRipple: random` is treated as center (numeric manifest is 0/1); the pointer feeding drag is smoothed (`ease 0.16`) and glow uses presence with `enter_ease 1/6`/`leave_ease 0.4`; ripples limited to 12 simultaneous (oldest/expired reused) |
| **DotGrid** — `Backgrounds/DotGrid/DotGrid.jsx` | `components/dot_grid` (Canvas2D) | `DotGridState`: exact spring physics (`zeta=1-0.85*bounce`, `omega=4/(zeta*returnDuration)`, coupling `(tension*900)^2/cell²`, viscosity, substep limit 24), drive `6500*tanh(speed/900)*strength`, click shock (`front=age*650`, Gaussian profile), energy, and intro `backOut`; Canvas2D draw with **AA ellipses/circles via analytic instancing** (body) and 3-stop radial halo via existing SDF | `dotSize 5`, `gap 18`, `baseColor '#3a3446'`, `activeColor '#ffffff'`, `proximity 140`, `strength 1`, `bounce .6`, `tension .4`, `returnDuration .8`, `shockRadius 320`, `shockStrength 5`, `swell .8`, `stretch .5`, `glow .5`, `shape circle`, `fade 0`, `intro true`, `mouseInteraction true`, `clickShock true` | Halo uses 3-stop radial gradient in SDF pipeline (not per-fragment exponential); stretch uses spring velocity (not instance `velocity+wv`) and square does not stretch; body stretches via per-instance AA ellipse (not CSS path) |
| **Particles** — `Backgrounds/Particles/Particles.jsx` | `components/particles` (Canvas2D) | `ParticlesState`: mulberry32 PRNG (`variation*7919+1`), cube rejection, `cbrt`, colors + `ink()` in lightMode, rotation/bob matrix, `FOCAL=1/tan(7.5°)`, projection, parallax/repel/attract, bursts (`BURST_SPEED 520`, `BURST_WIDTH 46`), drift, twinkle, connections, and reveal; Canvas2D draw with **AA circles/stars/lines via analytic instancing** (capsules for connections) and radial glow via SDF | `particleCount 200`, `particleSpread 10`, `speed .1`, `particleColors ['#ffffff']`, `moveParticlesOnHover true`, `particleHoverFactor 1`, `alphaParticles false`, `particleBaseSize 100`, `sizeRandomness 1`, `cameraDistance 20`, `disableRotation false`, `shape circle`, `glow .5`, `twinkle .3`, `depthOfField 0`, `connections false`, `connectionDistance 110`, `hoverEffect parallax`, `hoverRadius 140`, `clickBurst true`, `drift none`, `driftSpeed 1`, `intro true` | Shimmer approximated per particle; DOF conceptual via alpha/size (no Gaussian blur); O(n²) connections capped at 9000 lines; 3-stop radial glow via SDF gradient instead of original instanced shader |
| **Waves** — `Backgrounds/Waves/Waves.jsx` | `components/waves` (Canvas2D) | `WavesState`: `perlin` with exact hash gradients, `wave()` (turn 12·twist, amplitude/2 in y), 2D spring field (`CELL=12`, `RIPPLE_SPEED 640`, `RIPPLE_WIDTH 64`, `RIPPLE_IMPULSE`, drive `26000*tanh(speed/1400)*strength`), 4×4 Catmull-Rom sampling with `tanh` limit, intro reveal; Canvas2D polyline draw: filled ribbons as polygons (>8 points, triangulated fallback with edge AA) and charged segments as **AA capsules** | `lineColor '#ffffff'`, `accentColor` empty, `lineStyle solid`, `spacing 10`, `lineWidth 1`, `rotation 0`, `amplitude 32`, `scale 1`, `twist 1`, `speed 1`, `variation 0`, `mouseInteraction true`, `mouseRadius 175`, `mouseStrength 1`, `bounce .5`, `returnDuration 1.4`, `clickRipple true`, `intro true`, `fade 0`, `lightMode false` | Original draws instanced ribbons with AA coverage and per-vertex alpha/color; BamboUI draws the same path as polylines (triangulated ribbons + AA capsules on energy segments) without per-pixel heat interpolation; `dashed` by segments; edge `fade` not applied; `background_color` not painted |

The old `metaballs` and `spotlight` presets (approximations without a React Bits source) were removed and replaced by `galaxy` and `ripple_grid` (plus `orb`), all real React Bits backgrounds.

### Components (showcase section 4)

| React Bits (exact source) | Our module | What is 1:1 | Mapping / limits |
| --- | --- | --- | --- |
| **Aurora** — `Backgrounds/Aurora/Aurora.jsx` | `components/aurora` + `aurora` preset | Exact WGSL preset and real props in snake_case | `colorStops → color_stop_1..5 + stop_count`; `height → wave_height`; `width/height` are the BamboUI box; legacy aliases `color_a/b/c → color_stop_1..3`, `intensity → brightness`; `density/background` removed (documented) |
| **TiltedCard** — `Components/TiltedCard/TiltedCard.jsx` + `.css` | `components/tilted_card` | 240 Hz springs with exact omega/zeta, `axis`/`reverse`/`floating`, multi-stop glare, projected shadow, tracking caption and tip, intro (rx=16°, ty=22, opacity 0 during delay and 0.45 s fade) | `containerWidth/Height`, `imageWidth/Height` go from CSS (`300px/100%`) to px; no `imageSrc`, `backContent`/flip, gyroscope, `overlayContent`, `trackWindow`; glare 8→4 stops; border radial edge not ported; `parallax` without internal depth layers |
| **ShinyText** — `TextAnimations/ShinyText/ShinyText.jsx` + `.css` | `components/shiny_text` (+ multistop `shaders/text.wgsl`) | Sweep, entry/exit positions, `ease` linear/smooth/snappy, 6-step falloff, bands≤3, linear 2.2 blend, 14-stop gradient by default, delay/yoyo/direction/trigger, `followPointer` with spring + return, `pauseOnHover`, `disabled` | Previous CSS clip removed; `glow` accepted but no extra blur layer painted; bands>1 clipped to 16 stops; `trigger: view` starts on mount |
| **CountUp** — `TextAnimations/CountUp/CountUp.jsx` | `components/count_up` | `from/to/direction/delay/duration/startWhen/separator/prefix/suffix/decimals/format/mode/easing/trigger/replayOnHover`; exact easeOut/expo/spring curves; `unitFor/scaleFor` with 0.9995 and automatic decimals; decimal padding; `onStart/onEnd` | `compact:true → format:"compact"`; `decimals` default `-1` (auto); `mode:"roll"` falls back to `count` (blurred columns not implemented); `trigger:"view"` = mount; `replayOnHover` restarts counting; `onStart/onEnd` typed API only (not JSON) |
| **SpotlightCard** — `Components/SpotlightCard/SpotlightCard.jsx` + `.css` | `components/spotlight_card` | `falloff()` core/smooth/glow, follow/presence/flare constants, proximity outside the card, `shape circle/beam`, `borderGlow`, `ambient` drift, dark/light palettes, intensity and size | Falloff 15→4 stops (SDF shader); border with modulated color (no radial mask); SVG `grain` and `focus-visible` not ported; CSS padding/radius 2rem/1.5rem → 32/24 px; 60 Hz timer reads `Ui::pointer_position()` |

## Data-driven engine changes

- `ShaderSurfaceTypes.hpp` / `ShaderSurfaceLibrary` / `cmake/BambooShaders.cmake`: backwards-compatible extended schema with `state.textures` (up to 4, RGBA8/RGBA16F, fixed size or scale, init), `passes` (up to 8, target/blend/clear/entry), `pointer.mode` ease/spring (`stiffness`, `damping`, `substeps`), `time` (`speed`, `offset`, `intro_ms`), and validation with clear errors at configure and runtime. 112-float (448-byte) uniform block keeping the 92/368-byte prefix.
- `src/render/shader_surface_runtime.*`: local clock since mount, override/offset/speed, intro, pause with continuity, event queue (click/down/up/move/drag/cancel), click age/counter, drag with travel, pointer springs/easings with velocity.
- `src/render/shader_surface_gpu.*` + `gpu_surfaces.cpp`: GPU plan with RGBA16F/RGBA8 ping-pong state textures, deterministic clear, chained state passes and final pass, pipelines cached with `PipelineCache`, bind groups cached by parity (no steady-state allocs), and reset on demand; state texture is recreated on size change.
- `ShaderSurfaceApi.hpp` / `components/shader_surface`: public events/time/state API, `time_override/time_offset/time_speed` props, and hover/click callbacks wired to state.
- `include/bamboo/gpu/InstancedShapes.hpp`, `src/gpu/instanced_shapes.cpp`, `shaders/instanced_shapes.wgsl`, `cmake/BambooShaders.cmake`: instanced batch with analytic SDF + `fwidth` coverage, rounded rect/ellipse/capsule/arc/polygon(≤8)/triangle shapes, 2-stop gradients, per-instance clip, and public API.
- `src/render/canvas_batches.cpp` + `renderer.cpp`: Canvas2D emits ellipses/circles, lines/polylines (capsules), arcs, and solid polygons (≤8) to the renderer's AA batch; rects/round-rects, text, images, 3+ stop gradients, and large polygons keep their paths.
- `components/{dot_grid,particles,waves}`: Canvas2D backgrounds now with analytic AA bodies/lines via the instanced batch.

## Tests

- `tests/shader_surface_test.cpp`: 5 valid presets, metadata/license, real defaults, validation of `alpha_mode`/`pointer`/slots, param clamping, WGSL compilation, and headless offscreen render + readback of each preset via the pass plan.
- `tests/shader_surface_state_test.cpp`: parsing/validation of new fields (controlled errors), 40/11 and 70/7 springs, events/click/drag/age, time/intro/reset controls, and deterministic GPU render with readback comparing click vs baseline in Orb (`click_pulse`), Galaxy (`click_warp`), and RippleGrid (ripple persistence and expiration), plus bind group cache/clearing.
- `tests/instanced_aa_test.cpp`: public AA batch, fractional coverage comparing `aa_width`/softness, all shapes/border/gradient/clip/limits, no-growth steady state, and Canvas2D render through the renderer with readback.
- `tests/ported_components_test.cpp`: manifests/license of 8 components, real defaults, logic/state (Aurora, ShinyText, TiltedCard, SpotlightCard, CountUp, DotGrid, Particles, Waves), and Canvas2D nodes.
- Captures in `examples/gpu_showcase/screenshots/`: `showcase-01-surfaces.png` and `showcase-02-canvas-scene3d.png` regenerated with stateful WGSL backgrounds and analytic-AA Canvas2D; `showcase-06-state-ripple-click.png` proves persistent click ripple in RippleGrid. Captures 03–05 of unchanged components are kept.

## Honest limits

- Shaders are faithful translations of the math, not literal WebGL2 copies: state passes use RGBA16F textures (Orb/Galaxy/RippleGrid) with medium precision, no output HDR (final RGBA8 target).
- Orb/Plasma differ in minor details noted above (Orb reach trajectory derived from pointer with 70/7 spring; Plasma heatX/Y on smoothed pointer; exact intro timings from the manifest).
- Canvas2D backgrounds (`dot_grid`, `particles`, `waves`) keep their simulation differences documented in the table; rasterization now uses analytic AA via instancing for circles/ellipses/lines/capsules and polygons ≤8, while multi-stop radial halos and ribbons >8 points use the SDF/triangulated pipelines with their existing edge AA.
- Paint order inside a Canvas2D node groups by pipeline (rects → triangles → AA shapes → glyphs → images); there is no per-pixel arbitrary blend composition (normal premultiplied only).
- The SDF gradient renderer supports 4 stops (TiltedCard glare, spotlight, and border); the text pipeline supports 16 (ShinyText uses 14). The public AA batch supports 2-stop gradients per instance.
- `examples/gpu_showcase` demonstrates all 8 backgrounds and 5 components; captures were taken with its own instance and visually reviewed.
