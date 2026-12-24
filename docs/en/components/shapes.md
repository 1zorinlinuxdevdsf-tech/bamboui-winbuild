---
title: "Shapes (shapes)"
group: components
order: 190
summary: "Squares, rects, lines at any angle, triangles and regular polygons with a custom thickness."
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

> 🌐 [Leer en español](../../es/components/shapes.md)

# Shapes — `shapes`

Squares, rects, lines at any angle, triangles and regular polygons with a custom thickness.

- Manifest: `components/shapes/data/component.json` (id `shapes`, version `0.1.0`)
- Typed API: `bamboo::shapes::build(ShapesProps)`
- Header: `include/bamboo/components/shapes/ShapesApi.hpp`

## How it is created

Analytic geometry of one SDF instance: square, line at any angle, triangle, regular polygon, and circle, with its own thickness.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("shapes", ui, Props{});
```

## Manifest props

Table generated from `components/shapes/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `shape` | string | `"square"` |
| `width` | number | `96` |
| `height` | number | `96` |
| `angle` | number | `0` |
| `thickness` | number | `0` |
| `sides` | number | `5` |
| `radius` | number | `0` |
| `fill` | string | `""` |
| `stroke` | string | `""` |

## Bound animations

- Role `enter` → clip `shapes/enter/grow_in` (automatic wiring by the registry).
- Role `hover` → clip `shapes/feedback/hover_pop` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
