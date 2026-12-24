---
title: "Scroll (scroll)"
group: components
order: 170
summary: "Vertical, horizontal or two-axis scrolling viewport with thin capsule scrollbars."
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

> 🌐 [Read in English](../../en/components/scroll.md)

# Scroll — `scroll`

Vertical, horizontal or two-axis scrolling viewport with thin capsule scrollbars.

- Manifiesto: `components/scroll/data/component.json` (id `scroll`, version `0.1.0`)
- API tipada: `bamboo::scroll::build / apply`
- Cabecera: `include/bamboo/components/scroll/ScrollApi.hpp`

## Cómo se crea

apply(el, props) pone el comportamiento sobre cualquier layout; build crea un viewport fijo. Mismo parser de props que base y containers.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("scroll", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/scroll/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `width` | number | `0` |
| `height` | number | `0` |
| `padding` | number | `0` |
| `gap` | number | `0` |
| `scroll` | boolean | `true` |
| `scrollbar` | string | `"auto"` |
| `scrollbar_side` | string | `"right"` |
| `scroll_axis` | string | `"vertical"` |
| `scroll_horizontal` | boolean | `false` |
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

- Rol `enter` → clip `scroll/enter/viewport_reveal` (cableado automático por el registro).
- Rol `hover` → clip `scroll/feedback/hover_lift` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
