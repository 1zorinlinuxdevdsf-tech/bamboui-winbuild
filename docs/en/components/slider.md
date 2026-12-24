---
title: "Slider (slider)"
group: components
order: 200
summary: "Draggable horizontal or vertical range control with oval or cube shapes."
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

> 🌐 [Leer en español](../../es/components/slider.md)

# Slider — `slider`

Draggable horizontal or vertical range control with oval or cube shapes.

- Manifest: `components/slider/data/component.json` (id `slider`, version `0.1.0`)
- Typed API: `bamboo::slider::build(SliderProps)`
- Header: `include/bamboo/components/slider/SliderApi.hpp`

## How it is created

Controlled: on_change(float) reports the next value. Horizontal or vertical, oval or cube.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("slider", ui, Props{});
```

## Manifest props

Table generated from `components/slider/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `value` | number | `0` |
| `min` | number | `0` |
| `max` | number | `100` |
| `step` | number | `1` |
| `width` | number | `240` |
| `height` | number | `28` |
| `track_height` | number | `4` |
| `thumb_size` | number | `16` |
| `shape` | string | `"oval"` |
| `orientation` | string | `"horizontal"` |
| `radius` | number | `-1` |
| `disabled` | boolean | `false` |

## Bound animations

- Role `state` → clip `slider/state/thumb_glide` (consumed by the component with `ui.anim().step()`).
- Role `hover_thumb` → clip `slider/feedback/thumb_hover` (consumed by the component/host with `ui.components().animation()`).
- Role `press_thumb` → clip `slider/feedback/thumb_press` (consumed by the component/host with `ui.components().animation()`).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
