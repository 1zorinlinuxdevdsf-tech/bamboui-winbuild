---
title: "ContextMenu (contextmenu)"
group: components
order: 70
summary: "Menu panel with a configurable outline, per-corner radius and rows drawn by the button component (so every row takes an SVG at any position)."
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

> 🌐 [Leer en español](../../es/components/contextmenu.md)

# ContextMenu — `contextmenu`

Menu panel with a configurable outline, per-corner radius and rows drawn by the button component (so every row takes an SVG at any position).

- Manifest: `components/contextmenu/data/component.json` (id `contextmenu`, version `0.1.0`)
- Typed API: `bamboo::menu::build(ContextMenuProps)`
- Header: `include/bamboo/components/contextmenu/ContextMenuApi.hpp`

## How it is created

Careful: the C++ namespace is menu, not contextmenu. Each row is a real button: it accepts an SVG at any position, separators, and disableable danger rows.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("contextmenu", ui, Props{});
```

## Manifest props

Table generated from `components/contextmenu/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `width` | number | `0` |
| `min_width` | number | `180` |
| `padding` | number | `4` |
| `gap` | number | `2` |
| `background` | string | `""` |
| `border` | boolean | `true` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `radius` | number | `-1` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `radius_bl` | number | `-1` |
| `item_height` | number | `32` |
| `item_padding` | number | `10` |
| `item_radius` | number | `6` |
| `item_border` | boolean | `false` |
| `item_border_width` | number | `1` |
| `item_border_color` | string | `""` |
| `item_background` | string | `""` |
| `item_hover_background` | string | `""` |
| `item_text_color` | string | `""` |
| `item_text_size` | number | `14` |
| `item_weight` | string | `"regular"` |
| `item_icon_size` | number | `14` |
| `item_icon_gap` | number | `8` |
| `item_icon_color` | string | `""` |
| `item_shortcut_size` | number | `11` |
| `item_shortcut_color` | string | `""` |
| `separator_height` | number | `9` |
| `separator_color` | string | `""` |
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

- Role `enter` → clip `contextmenu/enter/panel_pop` (automatic wiring by the registry).
- Role `hover` → clip `contextmenu/feedback/hover_lift` (automatic wiring by the registry).
- Role `press` → clip `contextmenu/feedback/press_soft` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
