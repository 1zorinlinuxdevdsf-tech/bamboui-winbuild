---
title: "Overlay (overlay)"
group: components
order: 150
summary: "Layered scrim behind containers: dims the window and centres a modal panel."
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

> 🌐 [Leer en español](../../es/components/overlay.md)

# Overlay — `overlay`

Layered scrim behind containers: dims the window and centres a modal panel.

- Manifest: `components/overlay/data/component.json` (id `overlay`, version `0.1.0`)
- Typed API: `bamboo::overlay::build(props)`
- Header: `include/bamboo/components/overlay/OverlayApi.hpp`

## How it is created

Builds the scrim; the panel goes inside with child(). The open/show/hide/toggle helpers store a bool in the host under state_key.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("overlay", ui, Props{});
```

## Manifest props

Table generated from `components/overlay/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `index` | number | `1000` |
| `visible` | boolean | `true` |
| `width` | number | `0` |
| `height` | number | `0` |
| `inset` | number | `0` |
| `offset_x` | number | `0` |
| `offset_y` | number | `0` |
| `padding` | number | `24` |
| `gap` | number | `12` |
| `direction` | string | `"column"` |
| `align` | string | `"center"` |
| `justify` | string | `"center"` |
| `background` | string | `"#000000"` |
| `opacity` | number | `0.45` |
| `gradient_to` | string | `""` |
| `gradient_angle` | number | `90` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `radius` | number | `0` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `radius_bl` | number | `-1` |
| `clip` | boolean | `false` |
| `state_key` | string | `""` |
| `shadow` | boolean | `false` |
| `shadow_preset` | string | `"none"` |
| `shadow_dx` | number | `-1` |
| `shadow_dy` | number | `-1` |
| `shadow_blur` | number | `-1` |
| `shadow_spread` | number | `0` |
| `shadow_spread_x` | number | `0` |
| `shadow_spread_y` | number | `0` |
| `shadow_intensity` | number | `1` |
| `shadow_opacity` | number | `1` |
| `shadow_color` | string | `""` |

## Bound animations

- Role `enter` → clip `overlay/enter/scale_fade` (automatic wiring by the registry).
- Role `hover` → clip `overlay/feedback/hover_lift` (automatic wiring by the registry).
- Role `exit` → clip `overlay/exit/dismiss` (consumed by the component/host with `ui.components().animation()`).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
