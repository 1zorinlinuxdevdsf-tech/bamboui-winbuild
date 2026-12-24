---
title: "Tooltip (tooltip)"
group: components
order: 240
summary: "Floating label with configurable size, border, radius and per-corner radii."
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

> 🌐 [Leer en español](../../es/components/tooltip.md)

# Tooltip — `tooltip`

Floating label with configurable size, border, radius and per-corner radii.

- Manifest: `components/tooltip/data/component.json` (id `tooltip`, version `0.1.0`)
- Typed API: `bamboo::tooltip::attach / show / build`
- Header: `include/bamboo/components/tooltip/TooltipApi.hpp`

## How it is created

attach shows on hover after delay and hides on leave, using the host's window overlay.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("tooltip", ui, Props{});
```

## Manifest props

Table generated from `components/tooltip/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `value` | string | `"Tooltip"` |
| `size` | number | `13` |
| `weight` | string | `"regular"` |
| `compact` | boolean | `false` |
| `delay` | number | `0.4` |
| `width` | number | `0` |
| `height` | number | `0` |
| `padding_x` | number | `10` |
| `padding_y` | number | `6` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `border` | boolean | `true` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `radius` | number | `8` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `radius_bl` | number | `-1` |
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

- Role `enter` → clip `tooltip/enter/rise_fade` (automatic wiring by the registry).
- Role `exit` → clip `tooltip/exit/fade_down` (consumed by the component/host with `ui.components().animation()`).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
