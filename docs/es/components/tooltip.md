---
title: "Tooltip (tooltip)"
group: components
order: 240
summary: "Floating label with configurable size, border, radius and per-corner radii."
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

> 🌐 [Read in English](../../en/components/tooltip.md)

# Tooltip — `tooltip`

Floating label with configurable size, border, radius and per-corner radii.

- Manifiesto: `components/tooltip/data/component.json` (id `tooltip`, version `0.1.0`)
- API tipada: `bamboo::tooltip::attach / show / build`
- Cabecera: `include/bamboo/components/tooltip/TooltipApi.hpp`

## Cómo se crea

attach muestra al hover tras delay y oculta al salir, usando el overlay de ventana del host.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("tooltip", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/tooltip/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `value` | string | `"Tooltip"` |
| `size` | number | `13` |
| `weight` | string | `"regular"` |
| `compact` | boolean | `false` |
| `delay` | number | `0.4` |
| `width` | number | `0` |
| `height` | number | `0` |
| `padding_x` | number | `10` |
| `padding_y` | number | `6` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `border` | boolean | `true` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `radius` | number | `8` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `radius_bl` | number | `-1` |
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

- Rol `enter` → clip `tooltip/enter/rise_fade` (cableado automático por el registro).
- Rol `exit` → clip `tooltip/exit/fade_down` (consumido por el componente/host con `ui.components().animation()`).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
