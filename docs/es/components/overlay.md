---
title: "Overlay (overlay)"
group: components
order: 150
summary: "Layered scrim behind containers: dims the window and centres a modal panel."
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

> 🌐 [Read in English](../../en/components/overlay.md)

# Overlay — `overlay`

Layered scrim behind containers: dims the window and centres a modal panel.

- Manifiesto: `components/overlay/data/component.json` (id `overlay`, version `0.1.0`)
- API tipada: `bamboo::overlay::build(props)`
- Cabecera: `include/bamboo/components/overlay/OverlayApi.hpp`

## Cómo se crea

Construye el scrim; el panel va dentro con child(). Los helpers open/show/hide/toggle guardan una bool en el host bajo state_key.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("overlay", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/overlay/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `index` | number | `1000` |
| `visible` | boolean | `true` |
| `width` | number | `0` |
| `height` | number | `0` |
| `inset` | number | `0` |
| `offset_x` | number | `0` |
| `offset_y` | number | `0` |
| `padding` | number | `24` |
| `gap` | number | `12` |
| `direction` | string | `"column"` |
| `align` | string | `"center"` |
| `justify` | string | `"center"` |
| `background` | string | `"#000000"` |
| `opacity` | number | `0.45` |
| `gradient_to` | string | `""` |
| `gradient_angle` | number | `90` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `radius` | number | `0` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `radius_bl` | number | `-1` |
| `clip` | boolean | `false` |
| `state_key` | string | `""` |
| `shadow` | boolean | `false` |
| `shadow_preset` | string | `"none"` |
| `shadow_dx` | number | `-1` |
| `shadow_dy` | number | `-1` |
| `shadow_blur` | number | `-1` |
| `shadow_spread` | number | `0` |
| `shadow_spread_x` | number | `0` |
| `shadow_spread_y` | number | `0` |
| `shadow_intensity` | number | `1` |
| `shadow_opacity` | number | `1` |
| `shadow_color` | string | `""` |

## Animaciones enlazadas

- Rol `enter` → clip `overlay/enter/scale_fade` (cableado automático por el registro).
- Rol `hover` → clip `overlay/feedback/hover_lift` (cableado automático por el registro).
- Rol `exit` → clip `overlay/exit/dismiss` (consumido por el componente/host con `ui.components().animation()`).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
