---
title: "Containers (containers)"
group: components
order: 60
summary: "Layout and paint shell with per-corner radii; hosts any other component."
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

> 🌐 [Leer en español](../../es/components/containers.md)

# Containers — `containers`

Layout and paint shell with per-corner radii; hosts any other component.

- Manifest: `components/containers/data/component.json` (id `containers`, version `0.1.0`)
- Typed API: `bamboo::containers::build(props)`
- Header: `include/bamboo/components/containers/ContainersApi.hpp`

## How it is created

Returns a normal Element: chain child() onto it. Per-corner radii with sentinel -1 equal radius.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("containers", ui, Props{});
```

## Manifest props

Table generated from `components/containers/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `width` | number | `0` |
| `height` | number | `0` |
| `padding` | number | `0` |
| `gap` | number | `0` |
| `direction` | string | `"column"` |
| `align` | string | `"stretch"` |
| `background` | string | `""` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `radius` | number | `0` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `radius_bl` | number | `-1` |
| `scroll` | boolean | `true` |
| `scrollbar` | string | `"auto"` |
| `scrollbar_side` | string | `"right"` |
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

- Role `enter` → clip `containers/enter/panel_reveal` (automatic wiring by the registry).
- Role `hover` → clip `containers/feedback/hover_lift` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
