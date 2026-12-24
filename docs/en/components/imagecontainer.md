---
title: "ImageContainer (imagecontainer)"
group: components
order: 120
summary: "Raster image viewer with configurable size, aspect fit, rounded corners, border and background."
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

> 🌐 [Leer en español](../../es/components/imagecontainer.md)

# ImageContainer — `imagecontainer`

Raster image viewer with configurable size, aspect fit, rounded corners, border and background.

- Manifest: `components/imagecontainer/data/component.json` (id `imagecontainer`, version `0.1.0`)
- Typed API: `bamboo::imagecontainer::build(props)`
- Header: `include/bamboo/components/imagecontainer/ImageContainerApi.hpp`

## How it is created

One texture per source at any size. cover/contain/stretch fit and per-corner radii as in gifviewer.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("imagecontainer", ui, Props{});
```

## Manifest props

Table generated from `components/imagecontainer/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `src` | string | `""` |
| `width` | number | `0` |
| `height` | number | `0` |
| `fit` | string | `"cover"` |
| `radius` | number | `0` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `radius_bl` | number | `-1` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `opacity` | number | `1` |

## Bound animations

- Role `hover` → clip `imagecontainer/feedback/hover_zoom` (automatic wiring by the registry).
- Role `loop` → clip `imagecontainer/loop/ken_burns` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
