---
title: "App effects: what to add to BamboUI"
group: pendientes
order: 30
summary: "Research on the most-used visual effects in apps (materials/vibrancy, grain, shimmer, inner shadows, glow, animated borders, meshes, tilt, confetti) and a prioritized plan for BamboUI: what fits the renderer, what is a component, and in what order."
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

> 🌐 [Leer en español](../../es/pendientes/effects-roadmap.md)

# App effects: what to add to BamboUI

> **Status:** research plan. **Vibrancy, grain/dithering, and border beam
> are already implemented** (`EffectKind::Vibrancy`, `Grain`, `BorderBeam`, their
> elements, and the `effects` component); the rest is still pending.

## What BamboUI already has

| Piece | Where | What it covers |
| --- | --- | --- |
| **Background blur** | `EffectKind::Blur` + `src/render/effects/blur` | Gaussian backdrop with mip chain, vertical mask, `surface` (host color) |
| **Liquid glass** | `EffectKind::LiquidGlass` | Full lens: refraction, dispersion, fresnel, rim, caustic, shadow, cursor light |
| **Shadows** | `ShadowStack` (up to 4 layers) | Direction, blur, per-axis spread, intensity, opacity; **outer** only |
| **Gradient** | `Style::gradient` | Linear with angle and two stops; **no radial or conic** |
| **Shapes** | `ShapePaint` | Rect, circle, line, polygon, and freeform with SDF |
| **Animation** | `anim_offset`, `anim_scale`, hover, timers, springs in components | Paint movement, not layout |

That leaves three clear gaps: **materials** (color over the backdrop), **texture/noise**, and **light effects** (glow, sheen, borders).

## What apps use (2025–2026)

- **Apple (iOS 26 / visionOS)**: *Liquid Glass* with refraction, dispersion, and **specular highlights**; materials with **vibrancy** (blur + saturation + tint), and *scroll edge effect* (progressive blur at the edge).
- **Windows 11**: **Mica** and **Acrylic**: blur + tint + **noise**; Mica takes the color from the desktop background.
- **Arc / Linear / Raycast**: subtle **grain**, mesh/aurora gradients, **shimmer** on the logo/buttons, glow.
- **Vercel / Linear / Resend**: **spotlight card** (radial glow that follows the cursor) and lit borders.
- **AI apps (ChatGPT, Claude, Copilot)**: **border beam** (conic light traveling along the border while generating), shimmer, and streaming caret.
- **Instagram / YouTube / LinkedIn / Netflix**: **skeleton + shimmer**; **BlurHash** for image placeholders.
- **Material 3 Expressive**: **ripple**, springs, shape and color changes.
- **Duolingo / Notion**: **confetti** and reward micro-interactions.
- **Spotify**: **duotone/halftone** in brand imagery and Wrapped.
- **Landing pages**: **3D tilt/parallax** and **magnetic buttons**.

## Candidates and fit

Scale: **S** < 1 day, **M** 2–4 days, **L** more. Priority: **P0** next, **P1** after, **P2** niche.

| # | Effect | Seen in | What it adds | Fit in BamboUI | Effort | Priority |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | **Vibrancy / materials** | Apple, Windows | Blur + saturation/brightness/contrast + tint; ready-made "material" | **Done:** `EffectKind::Vibrancy` reuses the blur and composites with `fs_vibrancy`; API and registry | S | **Done** |
| 2 | **Grain / noise + dithering** | Arc, Linear, Windows | Fine texture and removes gradient banding | **Done:** post-content `EffectKind::Grain` + `grain.wgsl` + API and registry | S | **Done** |
| 3 | **Shimmer / skeleton** | Instagram, YouTube, AI | Light sweep over placeholders and "generating" buttons | Animated gradient (angle/offset) over the node; host timer | S–M | **P0** |
| 4 | **Gradient border / border beam** | AI apps, Linear | Animated conic border + glow; the "AI 2025" look | **Done:** `EffectKind::BorderBeam` + ring/glow shader, no capture; API and registry | M | **Done** |
| 5 | **Inner shadow / inset** | Neumorphism, clay, inputs | Depth inward, sunken fields, pressed buttons | Extend the rect SDF shader (inner shadow with offset/blur) | M | **P1** |
| 6 | **Glow / bloom** | Gaming, focus rings, AI | Emissive halo around a node or text | Blur of the silhouette/alpha + additive composition; mips already exist | M | **P1** |
| 7 | **Edge fade / progressive blur** | iOS 26, lists, headers | Content fades or blurs toward the edge | Generalize the blur mask to a multi-stop gradient (linear/radial) | S | **P1** |
| 8 | **Spotlight / sheen** | Vercel, Linear, Resend | Radial light that follows the cursor over a card | `Frame::pointer` and liquid glass light already exist; extract a generic "sheen" | S–M | **P1** |
| 9 | **Mesh / aurora gradients** | Stripe, Linear, Arc | Backgrounds with several drifting color foci | Multipoint gradient shader + grain; animate the offset | M | **P1** |
| 10 | **Ripple / press** | Material 3 | Wave on touch; tactile feedback | Component/animation on the node; SDF circle scaling | S | **P1** |
| 11 | **3D tilt / parallax** | Cards, landings | Slight rotation following the pointer + glare | Needs **rotation in paint** (today only offset/scale) | M–L | **P2** |
| 12 | **Gooey / metaballs** | Mobile menus, blobs | Droplets that merge; the liquid glass reference has it | Separate effect over SDFs; the kit's blobs were not ported | M | **P2** |
| 13 | **Confetti / particles** | Duolingo, Notion | Reward and celebration | Component/animation, not a renderer effect | S | **P2** |
| 14 | **Duotone / halftone** | Spotify | Two-ink image filter / dithering | Image shader (tint + luminance threshold) | M | **P2** |
| 15 | **BlurHash / placeholder** | Instagram, Wolt | Blurry image while loading | Decode hash to a small texture + blur | M | **P2** |
| 16 | **Vignette / color grading** | Cinema, photos | Darken edges, color LUT | Optional fullscreen post-process | M | **P2** |
| 17 | **Chromatic aberration** | Glass, glitch | RGB fringes at the edges | Glass dispersion already exists; missing as a generic post | S–M | **P2** |
| 18 | **Motion blur / DOF / bokeh** | Transitions, photos | Motion blur or depth of field | Requires temporal history or a depth map | L | **P2** |
| 19 | **CRT / scanlines / glitch** | Retro aesthetics | Lines, displacement, noise | Post shader; niche | S | **P2** |
| 20 | **Neumorphism / clay** | 2019–2025 | Combination of inner + outer shadow | Not a new effect: presets over #5 and current shadows | S | **P2** |

## Recommended order

**Now (P0):**

1. **Vibrancy/materials** — the biggest visual leap with the least code: blur already has backdrop and mask; saturation, brightness, contrast, and tint are missing.
2. **Grain + dithering** — cheap, fixes gradient banding, and gives the Arc/Linear texture.
3. **Shimmer/skeleton** — used in every app and validates animated gradients.
4. **Border beam** — the most recognizable "AI" effect; forces having conic gradient and border mask, reusable pieces.

**Later (P1):** inner shadow, glow, edge fade, spotlight/sheen, mesh gradients, ripple.

**Niche (P2):** 3D tilt, gooey, confetti, duotone/halftone, BlurHash, vignette, aberration, motion blur, CRT.

## Architecture decisions

- **A single effect per node is not enough.** The modern look combines blur + tint + grain + border + glow. A **`Material`/effect stack** in `Style` (short list of 3–4 layers) is better than one `EffectKind` per new effect. The backdrop pass is already generic; the stack only chains parameters.
- **The color matrix is the shared piece**: vibrancy, duotone, grayscale, and color grading are the same operation (saturation, contrast, tint). Implement it once.
- **Dithering noise** before any quantization; per-node opacity and scale, plus a fullscreen version for backgrounds.
- **Gradient masks** (linear/radial, multi-stop) replace the current vertical blur mask and serve edge fade, shimmer, and spotlight.
- **Conic gradient + border SDF mask** enables border beam, gradient borders, and focus rings.
- **Inner shadow** goes in the rect shader (inset), not as a separate node; that way it respects radii and clip.
- **Glow/bloom** can reuse the backdrop mip chain or its own alpha blur; additive composition.
- **3D tilt** requires a paint transform (rotation) and deciding whether hit-testing follows it; it is the most structural change in the list.
- **Ripple, confetti, content shimmer, and typewriter** are components/animations, not renderer effects: they must not bloat `EffectKind`.

## Sources

- Apple Materials / Vibrancy: <https://developer.apple.com/design/human-interface-guidelines/materials>
- iOS 26 Liquid Glass (specular, dispersion): <https://github.com/aryankholqi/liquid-glass-showcase>
- Windows materials (Mica/Acrylic): <https://learn.microsoft.com/en-us/windows/apps/design/signature-experiences/materials>
- Material 3 Expressive: <https://m3.material.io/blog/building-with-m3-expressive>
- Shimmer/skeleton: <https://medium.com/@ramadan123sayed/building-a-production-ready-shimmer-loading-effect-in-jetpack-compose-skeleton-screens-animated-5bc0d2e3984a>
- Spotlight card (Vercel/Linear/Resend): <https://uitweak.com/gallery/spotlight-card>
- Border beam (AI apps): <https://ai-patterns.app/patterns/effects/border-beam>
- 3D tilt: <https://motion.dev/examples/js-tilt-card>
- Confetti (Duolingo/Notion): <https://dev.to/dangote/making-react-apps-delightful-with-confetti-effects-1ag5>
- BlurHash: <https://blurha.sh/>
- Duotone/halftone (Spotify): <https://befunky.com/learn/halftone-duotone>
