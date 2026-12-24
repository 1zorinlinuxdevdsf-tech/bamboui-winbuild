---
title: "Multiline Input (multilineinput)"
group: components
order: 140
summary: "Scrollable multiline text field with the input surface and a bottom-right resize grip."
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

> 🌐 [Read in English](../../en/components/multilineinput.md)

# Multiline Input — `multilineinput`

Scrollable multiline text field with the input surface and a bottom-right resize grip.

- Manifiesto: `components/multilineinput/data/component.json` (id `multilineinput`, version `0.1.0`)
- API tipada: `bamboo::multilineinput::build(props)`
- Cabecera: `include/bamboo/components/multilineinput/MultiLineInputApi.hpp`

## Cómo se crea

Misma superficie y atajos que input, con scroll compartido y grip de resize abajo-derecha. Enter inserta salto, no envia.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("multilineinput", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/multilineinput/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `name` | string | `""` |
| `value` | string | `""` |
| `placeholder` | string | `"Escribe un mensaje…"` |
| `size` | number | `15` |
| `weight` | string | `"regular"` |
| `width` | number | `0` |
| `height` | number | `120` |
| `min_width` | number | `160` |
| `min_height` | number | `88` |
| `padding_x` | number | `12` |
| `radius` | number | `-1` |
| `border` | number | `1` |
| `border_width` | number | `-1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `placeholder_color` | string | `""` |
| `focused` | boolean | `false` |
| `disabled` | boolean | `false` |
| `enable_select_all` | boolean | `true` |
| `enable_copy` | boolean | `true` |
| `enable_cut` | boolean | `true` |
| `enable_paste` | boolean | `true` |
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

## Límites

- **El grip de resize viene siempre y no se puede apagar.** El builder adjunta el grip abajo-derecha siempre que el campo está habilitado (`if (!values.disabled) grip.resize_grip()` en `components/multilineinput/api/api.cpp`, que además pone `resizable(!disabled)`) y ni el manifiesto ni `MultilineInputProps` exponen ninguna prop para desactivarlo con el campo activo; `min_width`/`min_height` solo acotan hasta dónde puede encoger el usuario. Si necesitas un textarea multilínea sin grip, no existe como tal en BamboUI: construye el campo con un elemento editable multilínea propio (`editable()` + `multiline()`) o acepta el grip.

## Animaciones enlazadas

- Rol `hover` → clip `multilineinput/feedback/hover_lift` (cableado automático por el registro).
- Rol `enter` → clip `multilineinput/enter/grow_in` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
