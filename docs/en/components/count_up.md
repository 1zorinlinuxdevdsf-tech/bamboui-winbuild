---
title: "Count Up (`count_up`)"
group: components
order: 306
summary: "Counter ported 1:1 from React Bits CountUp: from/to/direction, easeOut/expo/spring, compact format with 0.9995 threshold, and Signal+bind_text. Source: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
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

> 🌐 [Leer en español](../../es/components/count_up.md)

# Count Up (`count_up`)

**1:1** port of [React Bits CountUp](https://reactbits.dev/text-animations/count-up) (`src/content/TextAnimations/CountUp/CountUp.jsx`). `countup` reproduces `decimal_places`, `unitFor`/`scaleFor` (threshold `size * 0.9995`; automatic compact with 1 decimal when `|value|/size < 100`), `splitNumber` (decimal padding), `group` (separator every 3 digits), and the curves `linear`, `easeOut` (`cubic-bezier(0.33,1,0.68,1)`), `expo` (`(1-2^-10t)/(1-2^-10)`), and `spring` (`makeSpring(0.06)`: `zeta`, `damped = pi/0.52`, `natural = damped/sqrt(1-zeta²)`, residual `1-raw(1)` and `+ residual*t³`). The value updates with `Signal<double>` + `bind_text` and a 60 Hz timer (`Ui::schedule_after`).

- Manifest: `components/count_up/data/component.json`
- Headers: `include/bamboo/components/count_up/{CountUpTypes,CountUpApi}.hpp`

## Props (real React Bits names in snake_case)

| Prop | Type | Default |
| --- | --- | --- |
| `from` / `to` | number | `0` / `1000` |
| `direction` | string | `up` (`up` \| `down`) |
| `delay` / `duration` | number | `0` / `2` |
| `start_when` | boolean | `true` |
| `separator` / `prefix` / `suffix` | string | `""` |
| `mode` | string | `count` (`roll` is accepted but uses count mode) |
| `easing` | string | `easeOut` (`linear` \| `easeOut` \| `expo` \| `spring`, aliases `out_cubic/out_expo` and CSS) |
| `decimals` | number | `-1` (automatic) |
| `format` | string | `standard` (`standard` \| `compact`) |
| `trigger` | string | `view` (`view`/`load` start on mount) |
| `replay_on_hover` | boolean | `false` |
| `name` / `value` / `size` / `bold` / `color` / `auto_play` | BamboUI extension | `"count_up"` / `-1` / `28` / `true` / `""` / `true` |
| `on_start` / `on_end` | C++ callbacks (typed API) | `nullptr` |

## Usage

```cpp
using namespace bamboo::countup;
Element live = build({.name = "kpi", .from = 0, .to = 12345, .duration = 2.0,
                      .easing = "easeOut"}, ui); // (sin compound)
std::string s = format_count(1234567.8, {.separator = ",", .decimals = 1}); // 1,234,567.8
double v = sample_count({.from = 0, .to = 100, .easing = "linear"}, 0.5f); // 50
```
`mode: "roll"` (columns with blur) is not implemented: it behaves like `count`. On hosts without `Ui::anim().live()` the component shows the initial value (or fixed `value`) and state can be advanced with `CountUpState::advance_seconds()`. `trigger: "view"` has no IntersectionObserver in BamboUI: mounting the component is equivalent to being in the viewport.

## Source and license

1:1 port of **React Bits CountUp** — https://reactbits.dev/text-animations/count-up · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. See [Porting React Bits](../guides/porting-reactbits.md).
