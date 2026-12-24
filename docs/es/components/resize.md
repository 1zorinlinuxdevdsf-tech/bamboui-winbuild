---
title: "Resize (resize)"
group: components
order: 160
summary: "Standalone split bar that rebalances the two flow siblings around it; full line, three-dot, short capsule, or edge-to-edge hairline handle that uses the shapes line primitive and can be rotated to any angle."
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

> 🌐 [Read in English](../../en/components/resize.md)

# Resize — `resize`

Standalone split bar that rebalances the two flow siblings around it; full line, three-dot, short capsule, or edge-to-edge hairline handle that uses the shapes line primitive and can be rotated to any angle.

- Manifiesto: `components/resize/data/component.json` (id `resize`, version `0.1.0`)
- API tipada: `bamboo::resize::build(props, ui)`
- Cabecera: `include/bamboo/components/resize/ResizeApi.hpp`

## Cómo se crea

Construye solo la barra: va entre dos hermanos en flujo y rebalancea sus espacios. Sin Ui no hay feedback animado.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("resize", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/resize/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `axis` | string | `"horizontal"` |
| `handle` | string | `"line"` |
| `line_thickness` | number | `0` |
| `angle` | number | `-1` |
| `line_color` | string | `""` |
| `thickness` | number | `12` |
| `ratio` | number | `0.5` |
| `min_a` | number | `40` |
| `min_b` | number | `40` |
| `radius` | number | `-1` |
| `disabled` | boolean | `false` |
| `animated` | boolean | `true` |
| `key` | string | `""` |

## Animaciones enlazadas

- Rol `hover_dots` → clip `resize/feedback/hover` (consumido por el componente/host con `ui.components().animation()`).
- Rol `press_dot` → clip `resize/feedback/press` (consumido por el componente/host con `ui.components().animation()`).
- Rol `press_capsule` → clip `resize/feedback/press-capsule` (consumido por el componente/host con `ui.components().animation()`).
- Rol `enter` → clip `resize/enter/handle_in` (cableado automático por el registro).
- Rol `loop` → clip `resize/loop/handle_breathe` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
