---
title: "Drag & Drop (dragdrop)"
group: components
order: 80
summary: "Behavior that turns any box into a draggable item, a drop target, or both, with groups that travel together."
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

> 🌐 [Read in English](../../en/components/dragdrop.md)

# Drag & Drop — `dragdrop`

Behavior that turns any box into a draggable item, a drop target, or both, with groups that travel together.

- Manifiesto: `components/dragdrop/data/component.json` (id `dragdrop`, version `0.1.0`)
- API tipada: `bamboo::dragdrop::build / apply`
- Cabecera: `include/bamboo/components/dragdrop/DragDropApi.hpp`

## Cómo se crea

Es un comportamiento, no un widget: apply(el, props) decora un nodo existente como origen, destino o ambos. Ver la guía de arrastrar y soltar.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("dragdrop", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/dragdrop/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `mode` | string | `"both"` |
| `key` | string | `""` |
| `group` | string | `""` |
| `accepts` | string | `"*"` |
| `enabled` | boolean | `true` |
| `width` | number | `0` |
| `height` | number | `0` |
| `padding` | number | `0` |
| `gap` | number | `0` |
| `direction` | string | `"column"` |
| `align` | string | `"stretch"` |
| `justify` | string | `"start"` |
| `background` | string | `""` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `radius` | number | `0` |
| `clip` | boolean | `false` |

## Animaciones enlazadas

- Rol `hover` → clip `dragdrop/feedback/hover_target` (cableado automático por el registro).
- Rol `loop` → clip `dragdrop/loop/drop_breathe` (cableado automático por el registro).
- Rol `click` → clip `dragdrop/click/snap_bounce` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
