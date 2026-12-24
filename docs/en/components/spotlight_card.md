---
title: "Spotlight Card (`spotlight_card`)"
group: components
order: 307
summary: "1:1 SpotlightCard ported from React Bits: radial falloff, proximity, smoothing, presence/flare, circle/beam shapes, borderGlow and ambient. Source: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Leer en español](../../es/components/spotlight_card.md)

# Spotlight Card (`spotlight_card`)

**1:1** port of [React Bits SpotlightCard](https://reactbits.dev/components/spotlight-card) (`src/content/Components/SpotlightCard/SpotlightCard.jsx`). `spotlightcard::logic::falloff_alpha` implements `core = (1-softness)^1.5 * 0.85` and `smooth + (glow - smooth) * softness` with `g = (t-core)/(1-core)` and `glow = exp(-4.6 g²)(1-g⁶)` (the original curve has 15 stops; the renderer uses 4 stops sampled at `0, core, (core+1)/2, 1`). State reproduces the original constants: follow `1 - exp(-dt/(0.015 + smoothing*0.22))`, presence `tau 0.1 / 0.32`, flare `tau 0.05 / 0.28`, `proximity` outside the card `(1-gap/proximity)²`, `ambient` sinusoidal drift, and `flare` scaling size `size*(1+0.2*flare)` and opacity boost `1+0.7*flare`.

- Manifest: `components/spotlight_card/data/component.json`
- Headers: `include/bamboo/components/spotlight_card/{SpotlightCardTypes,SpotlightCardLogic,SpotlightCardApi}.hpp`

## Props (real React Bits names in snake_case)

| Prop | Type | Default |
| --- | --- | --- |
| `spotlight_color` | string | `""` → `palette.light` (`#ffffff` in dark, `#18181b` in light) |
| `intensity` | number | `0.15` |
| `spotlight_size` | number | `240` |
| `softness` | number | `0.7` |
| `shape` | string | `circle` (`circle` \| `beam`) |
| `border_glow` | number | `0.6` |
| `proximity` | number | `80` (px outside the card; the timer reads `Ui::pointer_position()`) |
| `smoothing` | number | `0.3` |
| `ambient` / `flare` | boolean | `false` / `true` |
| `grain` | number | `0` (accepted; SVG grain not drawn) |
| `theme` | string | `dark` (`dark` \| `light`, original THEMES palettes) |
| `width` / `height` / `radius` / `padding` | number | `280` / `170` / `24` / `32` |
| `title` / `subtitle` / `title_color` / `subtitle_color` / `surface` / `border_color` / `title_size` / `subtitle_size` / `paused` / `paint_hz` | BamboUI extension | `"Spotlight Card"` / `"Hover to move the light"` / `""` / `""` / `""` / `""` / `15` / `11` / `false` / `60` |

## Usage and state

```cpp
auto built = spotlightcard::build_with_state(
    {.width = 360, .height = 160, .title = "SpotlightCard"}, &ui);
// sin ui: built.state->set_target(x, y, w, h, proximity, true);
//         built.state->step(dt, props); built.state->pulse_flare();
```
The light is an absolute child with a radial `Gradient` (4 stops) moved by `Signal` + `bind_style`; the glowing border uses a 1 px overlay with the `spotlight_color` color and opacity `presence * borderGlow * edge * (1+0.7*flare)`. Roles: `enter → global/enter/fade_up`, `click → global/css/ripple_expand`.

## Source and license

1:1 port of **React Bits SpotlightCard** — https://reactbits.dev/components/spotlight-card · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Limits: 4-stop falloff due to the SDF gradient shader (the original uses 15), border without radial mask (uniform color modulated by presence/glow), SVG grain, and keyboard focus (`focus-visible`) not ported. See [Porting React Bits](../guides/porting-reactbits.md).
