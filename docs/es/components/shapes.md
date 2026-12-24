---
title: "Shapes (shapes)"
group: components
order: 190
summary: "Squares, rects, lines at any angle, triangles and regular polygons with a custom thickness."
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

> 🌐 [Read in English](../../en/components/shapes.md)

# Shapes — `shapes`

Squares, rects, lines at any angle, triangles and regular polygons with a custom thickness.

- Manifiesto: `components/shapes/data/component.json` (id `shapes`, version `0.1.0`)
- API tipada: `bamboo::shapes::build(ShapesProps)`
- Cabecera: `include/bamboo/components/shapes/ShapesApi.hpp`

## Cómo se crea

Geometria analítica de una instancia SDF: cuadrado, recta a cualquier ángulo, triángulo, poligono regular y circulo, con grosor propio.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("shapes", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/shapes/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `shape` | string | `"square"` |
| `width` | number | `96` |
| `height` | number | `96` |
| `angle` | number | `0` |
| `thickness` | number | `0` |
| `sides` | number | `5` |
| `radius` | number | `0` |
| `fill` | string | `""` |
| `stroke` | string | `""` |

## Animaciones enlazadas

- Rol `enter` → clip `shapes/enter/grow_in` (cableado automático por el registro).
- Rol `hover` → clip `shapes/feedback/hover_pop` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
