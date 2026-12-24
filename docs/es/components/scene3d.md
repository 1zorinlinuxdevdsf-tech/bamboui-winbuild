---
title: "Scene3D (`scene3d`)"
group: components
order: 302
summary: "Escena 3D offscreen sobre `bamboo::gpu` con cámara, luces, depth buffer, materiales unlit/lit/custom WGSL, instancing y preset JSON de `scenes/`."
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

> 🌐 [Read in English](../../en/components/scene3d.md)

# Scene3D (`scene3d`)

Escena 3D offscreen sobre `bamboo::gpu` con cámara, luces, depth buffer, materiales unlit/lit/custom WGSL, instancing y preset JSON de `scenes/`.

- Manifiesto: `components/scene3d/data/component.json`
- Cabecera pública: `include/bamboo/components/scene3d/`

## Props del manifiesto

| Prop | Tipo | Default |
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


## Escenas y API

Presets: `scenes/demo_cube.json` y `scenes/demo_custom.json` (ver [Scene 3D](../guides/scene-3d.md)). Campos del manifiesto: cámara, ambiente, luces, objetos con `mesh` (`quad|cube|plane|sphere|grid`), transform/`spin`, `params[4]`, material (`unlit|lit|custom` con `fragment_wgsl`) e `instances`.

```cpp
#include <bamboo/components/scene3d/Scene3DApi.hpp>
scene3d::Scene3DProps sp;
sp.preset = "demo_cube"; sp.width = 360; sp.height = 200;
Element el = scene3d::build(sp);
// escena propia:
scene3d::Scene3D mine; // …mallas/luces/cámara
scene3d::attach(el, std::make_shared<scene3d::Scene3D>(mine));
```
El render usa `SceneRenderer` sobre `bamboo::gpu` con target offscreen RGBA8 + Depth32Float, `PipelineCache` por material, instancing opcional y composición SDF como cualquier superficie custom. Límites: 8 luces máximo, un pase, sin sombras/IBL/mapas.

