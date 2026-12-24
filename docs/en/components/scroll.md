---
title: "Scroll (scroll)"
group: components
order: 170
summary: "Vertical, horizontal or two-axis scrolling viewport with thin capsule scrollbars."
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

> 🌐 [Leer en español](../../es/components/scroll.md)

# Scroll — `scroll`

Vertical, horizontal or two-axis scrolling viewport with thin capsule scrollbars.

- Manifest: `components/scroll/data/component.json` (id `scroll`, version `0.1.0`)
- Typed API: `bamboo::scroll::build / apply`
- Header: `include/bamboo/components/scroll/ScrollApi.hpp`

## How it is created

apply(el, props) puts the behavior on any layout; build creates a fixed viewport. Same props parser as base and containers.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("scroll", ui, Props{});
```

## Manifest props

Table generated from `components/scroll/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `width` | number | `0` |
| `height` | number | `0` |
| `padding` | number | `0` |
| `gap` | number | `0` |
| `scroll` | boolean | `true` |
| `scrollbar` | string | `"auto"` |
| `scrollbar_side` | string | `"right"` |
| `scroll_axis` | string | `"vertical"` |
| `scroll_horizontal` | boolean | `false` |
| `scrollbar_width` | number | `4` |
| `scrollbar_hover_width` | number | `8` |
| `scrollbar_inset` | number | `2` |
| `scrollbar_radius` | number | `-1` |
| `scrollbar_min_thumb` | number | `20` |
| `scrollbar_reserve` | boolean | `true` |
| `scrollbar_color` | string | `""` |
| `scrollbar_track_color` | string | `""` |
| `scroll_key` | string | `""` |

## Bound animations

- Role `enter` → clip `scroll/enter/viewport_reveal` (automatic wiring by the registry).
- Role `hover` → clip `scroll/feedback/hover_lift` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
