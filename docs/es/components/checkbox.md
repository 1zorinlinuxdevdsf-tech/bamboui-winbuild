---
title: "Checkbox (checkbox)"
group: components
order: 30
summary: "Square checkmark control with a replaceable SVG tick and configurable corner radius."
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

> 🌐 [Read in English](../../en/components/checkbox.md)

# Checkbox — `checkbox`

Square checkmark control with a replaceable SVG tick and configurable corner radius.

- Manifiesto: `components/checkbox/data/component.json` (id `checkbox`, version `0.1.0`)
- API tipada: `bamboo::checkbox::build(props, ui)`
- Cabecera: `include/bamboo/components/checkbox/CheckboxApi.hpp`

## Cómo se crea

La forma con Ui reproduce el clip de estado enlazado en el manifiesto; sin Ui el tick aparece al instante. Es controlado: on_change reporta el siguiente valor.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("checkbox", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/checkbox/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `checked` | boolean | `false` |
| `size` | number | `18` |
| `radius` | number | `-1` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `check` | string | `""` |
| `check_size` | number | `0` |
| `check_scale` | number | `0.68` |
| `check_color` | string | `""` |
| `disabled` | boolean | `false` |

## Animaciones enlazadas

- Rol `state` → clip `checkbox/state/check` (consumido por el componente con `ui.anim().step()`).
- Rol `hover` → clip `checkbox/feedback/hover_pop` (cableado automático por el registro).
- Rol `press` → clip `checkbox/feedback/press_squish` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
