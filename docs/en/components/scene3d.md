---
title: "Scene3D (`scene3d`)"
group: components
order: 302
summary: "Offscreen 3D scene on `bamboo::gpu` with camera, lights, depth buffer, unlit/lit/custom WGSL materials, instancing, and JSON presets from `scenes/`."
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

> 🌐 [Leer en español](../../es/components/scene3d.md)

# Scene3D (`scene3d`)

Offscreen 3D scene on `bamboo::gpu` with camera, lights, depth buffer, unlit/lit/custom WGSL materials, instancing, and JSON presets from `scenes/`.

- Manifest: `components/scene3d/data/component.json`
- Public header: `include/bamboo/components/scene3d/`

## Manifest props

| Prop | Type | Default |
| --- | --- | --- |
| `preset` | string | `"demo_cube"` |
| `width` | number | `360` |
| `height` | number | `220` |
| `radius` | number | `0` |
| `opacity` | number | `1` |
| `resolution_scale` | number | `-1` |
| `paint_hz` | number | `-1` |
| `paused` | boolean | `false` |
| `time_offset` | number | `0` |


## Scenes and API

Presets: `scenes/demo_cube.json` and `scenes/demo_custom.json` (see [Scene 3D](../guides/scene-3d.md)). Manifest fields: camera, ambient, lights, objects with `mesh` (`quad|cube|plane|sphere|grid`), transform/`spin`, `params[4]`, material (`unlit|lit|custom` with `fragment_wgsl`), and `instances`.

```cpp
#include <bamboo/components/scene3d/Scene3DApi.hpp>
scene3d::Scene3DProps sp;
sp.preset = "demo_cube"; sp.width = 360; sp.height = 200;
Element el = scene3d::build(sp);
// escena propia:
scene3d::Scene3D mine; // …mallas/luces/cámara
scene3d::attach(el, std::make_shared<scene3d::Scene3D>(mine));
```
Rendering uses `SceneRenderer` on `bamboo::gpu` with an RGBA8 + Depth32Float offscreen target, `PipelineCache` per material, optional instancing, and SDF compositing like any custom surface. Limits: at most 8 lights, one pass, no shadows/IBL/maps.
