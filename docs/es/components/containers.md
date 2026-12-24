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

> 🌐 [Read in English](../../en/components/containers.md)

# Containers — `containers`

Layout and paint shell with per-corner radii; hosts any other component.

- Manifiesto: `components/containers/data/component.json` (id `containers`, version `0.1.0`)
- API tipada: `bamboo::containers::build(props)`
- Cabecera: `include/bamboo/components/containers/ContainersApi.hpp`

## Cómo se crea

Devuelve un Element normal: encadena child() encima. Radios por esquina con centinela -1 igual a radius.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("containers", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/containers/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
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

## Animaciones enlazadas

- Rol `enter` → clip `containers/enter/panel_reveal` (cableado automático por el registro).
- Rol `hover` → clip `containers/feedback/hover_lift` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
