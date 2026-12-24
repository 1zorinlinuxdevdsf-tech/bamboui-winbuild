---
title: "Select (select)"
group: components
order: 180
summary: "Button that opens a context menu under itself; options come from the same menu component, so rows keep their icons, outline and radii."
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

> 🌐 [Read in English](../../en/components/select.md)

# Select — `select`

Button that opens a context menu under itself; options come from the same menu component, so rows keep their icons, outline and radii.

- Manifiesto: `components/select/data/component.json` (id `select`, version `0.1.0`)
- API tipada: `bamboo::select::build(ui, props)`
- Cabecera: `include/bamboo/components/select/SelectApi.hpp`

## Cómo se crea

Necesita Ui: guarda la bandera de apertura en el host. Por registro abre panel vacío porque las opciones son datos tipados.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("select", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/select/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `name` | string | `"select"` |
| `value` | string | `""` |
| `placeholder` | string | `"Seleccionar"` |
| `width` | number | `200` |
| `height` | number | `40` |
| `radius` | number | `-1` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `placeholder_color` | string | `""` |
| `text_size` | number | `14` |
| `weight` | string | `"regular"` |
| `padding_x` | number | `12` |
| `chevron` | string | `""` |
| `chevron_size` | number | `14` |
| `chevron_color` | string | `""` |
| `chevron_padding` | number | `10` |
| `menu_offset` | number | `6` |
| `selected_background` | string | `"surface_alt"` |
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

- Rol `menu_drop` → clip `select/enter/menu_drop` (consumido por el componente/host con `ui.components().animation()`).
- Rol `hover` → clip `select/feedback/hover_lift` (cableado automático por el registro).
- Rol `press` → clip `select/feedback/press_sink` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
