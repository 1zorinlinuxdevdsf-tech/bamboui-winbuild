---
title: "Button (button)"
group: components
order: 20
summary: "Clickable single-line label with theme paint, configurable border and hover."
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

> 🌐 [Read in English](../../en/components/button.md)

# Button — `button`

Clickable single-line label with theme paint, configurable border and hover.

- Manifiesto: `components/button/data/component.json` (id `button`, version `0.1.0`)
- API tipada: `bamboo::button::build(ButtonProps)`
- Cabecera: `include/bamboo/components/button/ButtonApi.hpp`

## Cómo se crea

button::build(props) devuelve un Element listo para on_click(fn). El color vacío en props string significa token del tema.

### Ancho: `fit_content` explícito y `width` legacy

- `fit_content = true` es el camino nuevo y explícito: el botón mide su
  etiqueta + padding con `Length::Fit` (`Element::fit_width()`) y no se estira
  en el eje cruzado.
- `width > 0` fija un ancho en píxeles lógicos.
- **Deprecado:** `width <= 0` (default del manifiesto `0`) sigue dejando el
  ancho en `Auto` por compatibilidad, pero ya no es la vía recomendada; si
  migrás código, reemplazá `width = 0` / condicionales por
  `fit_content = true`.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("button", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/button/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `value` | string | `"Button"` |
| `size` | number | `15` |
| `weight` | string | `"semibold"` |
| `width` | number | `0` |
| `fit_content` | boolean | `false` |
| `height` | number | `40` |
| `padding_x` | number | `16` |
| `compact` | boolean | `false` |
| `radius` | number | `-1` |
| `border` | boolean | `true` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `align` | string | `"center"` |
| `text_x` | number | `0` |
| `text_y` | number | `0` |
| `hover` | boolean | `true` |
| `hover_background` | string | `""` |
| `hover_border_color` | string | `""` |
| `hover_text_color` | string | `""` |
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
| `leading` | number | `1.2` |
| `padding_left` | number | `-1` |
| `padding_right` | number | `-1` |

## Animaciones enlazadas

- Rol `hover_transition` → clip `global/transition/hover_soft` (cableado automático por el registro).
- Rol `hover` → clip `button/feedback/hover_nudge` (cableado automático por el registro).
- Rol `press` → clip `button/feedback/press_compress` (cableado automático por el registro).
- Rol `click` → clip `button/click/tap_pop` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
