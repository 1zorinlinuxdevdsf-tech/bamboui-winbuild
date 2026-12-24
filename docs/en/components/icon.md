---
title: "Icon (icon)"
group: components
order: 110
summary: "Monochrome SVG icons loaded from node_modules icon packages or a directory."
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

> 🌐 [Leer en español](../../es/components/icon.md)

# Icon — `icon`

Monochrome SVG icons loaded from node_modules icon packages or a directory.

- Manifest: `components/icon/data/component.json` (id `icon`, version `0.1.0`)
- Typed API: `bamboo::icon::set(...).size().color()`
- Header: `include/bamboo/components/icon/IconApi.hpp`

## How it is created

The chainable builder converts to Element. Names resolve in the icon pack; inline SVG also works as a name.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("icon", ui, Props{});
```

## Manifest props

Table generated from `components/icon/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `name` | string | `"home"` |
| `size` | number | `20` |
| `color` | string | `""` |

## Bound animations

- Role `hover` → clip `icon/feedback/hover_pop` (automatic wiring by the registry).
- Role `press` → clip `icon/feedback/press_tap` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
