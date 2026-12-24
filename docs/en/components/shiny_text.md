---
title: "Shiny Text (`shiny_text`)"
group: components
order: 305
summary: "Shiny text ported 1:1 from React Bits ShinyText: JS sweep with 14-stop gradient, linear 2.2 blend, and multistop glyph fill. Source: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Leer en español](../../es/components/shiny_text.md)

# Shiny Text (`shiny_text`)

**1:1** port of [React Bits ShinyText](https://reactbits.dev/text-animations/shiny-text) (`src/content/TextAnimations/ShinyText/ShinyText.jsx`). `shinytext::logic` reproduces `extent = shineWidth/2 + (bands-1)*shineWidth*1.3 + 2`, `entry`/`exit` positions by `direction`, `ease` (`linear`, `smooth`, `snappy`), the gradient from `FALLOFF = [0,.2,.4,.6,.8,1]` with `core = half*(1-softness)`, `strength = 1 - band*0.28`, and `blend()` in linear gamma 2.2 space. The resulting gradient (14 stops by default) is passed to the text pipeline through `TextGradientStops` (up to 16 stops in `shaders/text.wgsl`, binding 5), and the binding engine updates the gradient at 60 Hz without rebuild.

- Manifest: `components/shiny_text/data/component.json`
- Headers: `include/bamboo/components/shiny_text/{ShinyTextTypes,ShinyTextLogic,ShinyTextApi}.hpp`

## Props (real React Bits names in snake_case)

| Prop | Type | Default |
| --- | --- | --- |
| `text` | string | `"Shiny Text"` |
| `color` / `shine_color` | string | `#b5b5b5` / `#ffffff` |
| `speed` | number | `2` (seconds per full sweep) |
| `delay` | number | `0` |
| `angle` | number | `120` (CSS degrees; converted to BamboUI axis `angle - 90`) |
| `shine_width` | number | `40` |
| `softness` | number | `0.8` |
| `bands` | number | `1` (1..3; above 1 they are reduced to 16 stops) |
| `glow` | number | `0` (accepted; no separate glow layer in BamboUI) |
| `direction` | string | `left` (`left` \| `right`) |
| `easing` | string | `smooth` (`linear` \| `smooth` \| `snappy`) |
| `trigger` | string | `loop` (`loop` \| `hover` \| `view`) |
| `yoyo` / `follow_pointer` / `pause_on_hover` / `disabled` | boolean | `false` |
| `size` / `bold` / `paint_hz` | BamboUI extension | `22` / `true` / `60` |

> The CSS clip `shiny_text/loop/shine` was removed: the original component animates the gradient in JS with parameters (softness, bands, yoyo, followPointer…) that a 4-stop keyframe cannot represent.

## Usage

```cpp
#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
shinytext::ShinyTextProps p;
p.text = "SHINY TEXT"; p.shine_width = 40; p.softness = 0.8f;
Element el = shinytext::build(p, &ui); // ui live: timer 60 Hz
// helpers puros testables:
auto stops = shinytext::logic::build_text_gradient(rgb(0xb5b5b5), rgb(0xffffff), 50.0f, p);
```

## Source and license

1:1 port of **React Bits ShinyText** — https://reactbits.dev/text-animations/shiny-text · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. `glow` is not drawn as a separate blur layer and `bands > 1` is reduced to 16 stops; `follow_pointer` implements the spring and return to the nearest edge with the original formula. See [Porting React Bits](../guides/porting-reactbits.md).
