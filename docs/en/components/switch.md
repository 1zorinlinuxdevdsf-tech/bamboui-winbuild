---
title: "Switch (switch)"
group: components
order: 210
summary: "Toggle track with a sliding thumb; the thumb corners and its content (any SVG or any element) are configurable."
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

> 🌐 [Leer en español](../../es/components/switch.md)

# Switch — `switch`

Toggle track with a sliding thumb; the thumb corners and its content (any SVG or any element) are configurable.

- Manifest: `components/switch/data/component.json` (id `switch`, version `0.1.0`)
- Typed API: `bamboo::toggle::build(props, ui)`
- Header: `include/bamboo/components/switch/SwitchApi.hpp`

## How it is created

Careful: switch is a C++ keyword, so the namespace is toggle. The form with Ui plays the state clip; without Ui the thumb jumps to the end.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("switch", ui, Props{});
```

## Manifest props

Table generated from `components/switch/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `checked` | boolean | `false` |
| `width` | number | `40` |
| `height` | number | `22` |
| `radius` | number | `-1` |
| `track_color` | string | `""` |
| `track_on_color` | string | `""` |
| `border_width` | number | `0` |
| `border_color` | string | `""` |
| `inset` | number | `2` |
| `thumb_size` | number | `0` |
| `thumb_radius` | number | `-1` |
| `thumb_color` | string | `""` |
| `thumb_on_color` | string | `""` |
| `thumb` | string | `""` |
| `thumb_content_size` | number | `0` |
| `thumb_content_color` | string | `""` |
| `disabled` | boolean | `false` |

## Bound animations

- Role `state` → clip `switch/state/thumb` (consumed by the component with `ui.anim().step()`).
- Role `hover` → clip `switch/feedback/hover_halo` (automatic wiring by the registry).
- Role `press` → clip `switch/feedback/press_squish` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
