---
title: "Icon (icon)"
group: components
order: 110
summary: "Monochrome SVG icons loaded from node_modules icon packages or a directory."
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

> 🌐 [Read in English](../../en/components/icon.md)

# Icon — `icon`

Monochrome SVG icons loaded from node_modules icon packages or a directory.

- Manifiesto: `components/icon/data/component.json` (id `icon`, version `0.1.0`)
- API tipada: `bamboo::icon::set(...).size().color()`
- Cabecera: `include/bamboo/components/icon/IconApi.hpp`

## Cómo se crea

El builder encadenable convierte a Element. Los nombres se resuelven en el pack de iconos; un SVG en línea tambien sirve como nombre.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("icon", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/icon/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `name` | string | `"home"` |
| `size` | number | `20` |
| `color` | string | `""` |

## Animaciones enlazadas

- Rol `hover` → clip `icon/feedback/hover_pop` (cableado automático por el registro).
- Rol `press` → clip `icon/feedback/press_tap` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
