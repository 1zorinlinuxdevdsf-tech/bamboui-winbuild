---
title: "Select (select)"
group: components
order: 180
summary: "Button that opens a context menu under itself; options come from the same menu component, so rows keep their icons, outline and radii."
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

> 🌐 [Leer en español](../../es/components/select.md)

# Select — `select`

Button that opens a context menu under itself; options come from the same menu component, so rows keep their icons, outline and radii.

- Manifest: `components/select/data/component.json` (id `select`, version `0.1.0`)
- Typed API: `bamboo::select::build(ui, props)`
- Header: `include/bamboo/components/select/SelectApi.hpp`

## How it is created

It needs Ui: it stores the open flag in the host. Through the registry it opens an empty panel because options are typed data.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("select", ui, Props{});
```

## Manifest props

Table generated from `components/select/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `name` | string | `"select"` |
| `value` | string | `""` |
| `placeholder` | string | `"Seleccionar"` |
| `width` | number | `200` |
| `height` | number | `40` |
| `radius` | number | `-1` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `placeholder_color` | string | `""` |
| `text_size` | number | `14` |
| `weight` | string | `"regular"` |
| `padding_x` | number | `12` |
| `chevron` | string | `""` |
| `chevron_size` | number | `14` |
| `chevron_color` | string | `""` |
| `chevron_padding` | number | `10` |
| `menu_offset` | number | `6` |
| `selected_background` | string | `"surface_alt"` |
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

- Role `menu_drop` → clip `select/enter/menu_drop` (consumed by the component/host with `ui.components().animation()`).
- Role `hover` → clip `select/feedback/hover_lift` (automatic wiring by the registry).
- Role `press` → clip `select/feedback/press_sink` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
