---
title: "Switch (switch)"
group: components
order: 210
summary: "Toggle track with a sliding thumb; the thumb corners and its content (any SVG or any element) are configurable."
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

> 🌐 [Read in English](../../en/components/switch.md)

# Switch — `switch`

Toggle track with a sliding thumb; the thumb corners and its content (any SVG or any element) are configurable.

- Manifiesto: `components/switch/data/component.json` (id `switch`, version `0.1.0`)
- API tipada: `bamboo::toggle::build(props, ui)`
- Cabecera: `include/bamboo/components/switch/SwitchApi.hpp`

## Cómo se crea

Ojo: switch es palabra clave en C++, por eso el namespace es toggle. La forma con Ui reproduce el clip state; sin Ui el thumb salta al final.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("switch", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/switch/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `checked` | boolean | `false` |
| `width` | number | `40` |
| `height` | number | `22` |
| `radius` | number | `-1` |
| `track_color` | string | `""` |
| `track_on_color` | string | `""` |
| `border_width` | number | `0` |
| `border_color` | string | `""` |
| `inset` | number | `2` |
| `thumb_size` | number | `0` |
| `thumb_radius` | number | `-1` |
| `thumb_color` | string | `""` |
| `thumb_on_color` | string | `""` |
| `thumb` | string | `""` |
| `thumb_content_size` | number | `0` |
| `thumb_content_color` | string | `""` |
| `disabled` | boolean | `false` |

## Animaciones enlazadas

- Rol `state` → clip `switch/state/thumb` (consumido por el componente con `ui.anim().step()`).
- Rol `hover` → clip `switch/feedback/hover_halo` (cableado automático por el registro).
- Rol `press` → clip `switch/feedback/press_squish` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
