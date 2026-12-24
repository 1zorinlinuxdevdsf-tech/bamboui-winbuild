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

> 🌐 [Read in English](../../en/components/imagecontainer.md)

# ImageContainer — `imagecontainer`

Raster image viewer with configurable size, aspect fit, rounded corners, border and background.

- Manifiesto: `components/imagecontainer/data/component.json` (id `imagecontainer`, version `0.1.0`)
- API tipada: `bamboo::imagecontainer::build(props)`
- Cabecera: `include/bamboo/components/imagecontainer/ImageContainerApi.hpp`

## Cómo se crea

Una textura por fuente a cualquier tamaño. fit cover/contain/stretch y radios por esquina como en gifviewer.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("imagecontainer", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/imagecontainer/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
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

## Animaciones enlazadas

- Rol `hover` → clip `imagecontainer/feedback/hover_zoom` (cableado automático por el registro).
- Rol `loop` → clip `imagecontainer/loop/ken_burns` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
