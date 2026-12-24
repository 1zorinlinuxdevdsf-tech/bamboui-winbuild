---
title: "Animaciones de layout, auto y FLIP"
group: guides
order: 102
summary: "Canales de layout animables desde keyframes CSS, interpolación de width/height auto con interpolate-size, relayout incremental por subárbol y transiciones FLIP paint-only."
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

> 🌐 [Read in English](../../en/guides/css-layout-animations.md)

# Animaciones de layout, auto y FLIP

Las animaciones CSS de fase 2 separan dos rutas por propiedad en el registro
central de `include/bamboo/anim/CssProperties.hpp`:

- **Pintura** (`transform`, colores, sombras, filtros, `clip-path`,
  `background-image`): se muestrean cada frame en `advance_motion` y no tocan
  el layout (`apply_css_layers_paint_only`).
- **Layout** (`width`, `height`, `min-*`, `max-*`, `padding-*`, `margin-*`,
  `top/right/bottom/left`, `gap`, `row-gap`, `column-gap`, `flex-basis`,
  `flex-grow`, `flex-shrink`, `font-size`, `border-width`): se muestrean en
  `include/bamboo/anim/CssLayout.hpp` / `src/anim/css_layout.cpp` con
  `sample_css_layout_layers()`, se escriben en el `Style` del nodo **antes** del
  layout del frame y marcan el subárbol sucio.

La captura base (`CssBaseLayout`, `include/bamboo/core/frame.hpp`) guarda los
campos de layout y el rect base del nodo. Antes de cada muestra se restaura el
estilo base, de modo que `fill-mode: none`, `replace`, `add` y `accumulate`
ven el estilo construido por el componente y al terminar la animación el nodo
vuelve exactamente a su estado base.

## Layout incremental

`layout::relayout_animated_node()` (`src/layout/layout.cpp`) deriva la nueva
caja exterior del nodo desde su `Style` y su rect base, invalida sólo la memo de
medida de ese subárbol, mide y arregla únicamente ese subárbol y no re-mide a
los hermanos. `layout::relayout_dirty()` detecta los nodos con
`CssBaseLayout` válido y los enruta por esta ruta; los nodos sin animación de
layout conservan el comportamiento anterior de subir al ancestro con tamaño
definido. Si el cambio afecta la distribución del padre (`flex-basis`,
`flex-grow`, `flex-shrink`, márgenes) el host marca sucio al padre para que la
línea flex se recalcule; los hermanos fuera de ese padre no se re-miden.

Cuando ningún nodo tiene una capa CSS con propiedades de layout, el camino de
layout no se evalúa: `css_layers_have_layout()` devuelve false y sólo corre el
camino paint-only existente.

## Valores CSS y `auto`

El registro acepta `px`, `%` (en `width`/`height`/`min-*`/`max-*`/`flex-basis`
se guarda como `Length::Unit::Percent`; en padding/margin/inset/gap/font-size
el muestreo del layout resuelve el porcentaje contra la caja del contenedor),
números para `flex-grow`/`flex-shrink` y `auto` donde aplica. Los shorthands
`padding`, `margin`, `inset`, `gap` y `border-width` se expanden en
`parse_css_declaration()` para que el JSON y el convertidor compartan reglas.

### `width: auto` / `height: auto`

Los keyframes pueden usar `"auto"` en `width`, `height`, `min-width`,
`min-height`, `max-width` y `max-height` (equivalente práctico a
`interpolate-size: allow-keywords`; el clip lo declara con
`"interpolate_size": true` en `animation`, que el convertidor emite al ver
`interpolate-size: allow-keywords`). Al capturar la base se guarda el tamaño
intrínseco medido por el motor de layout (`auto_w`/`auto_h`). El muestreo
convierte `auto` a ese px intrínseco y luego interpola px→px con
`CssLengthContext`. Un cambio de contenido entre frames reconstruye el nodo y
vuelve a capturar el intrínseco; si el contenido cambia sin rebuild no se
detecta automáticamente (límite documentado).

```json
{
  "schema": 2,
  "id": "global/css/card_auto_height",
  "scope": "global",
  "target": "*",
  "role": "css",
  "trigger": "manual",
  "description": "Altura auto a 160px.",
  "keyframes": {
    "from": { "height": "auto" },
    "to": { "height": "160px" }
  },
  "animation": {
    "duration_ms": 700,
    "timing_function": "cubic-bezier(0.22, 1, 0.36, 1)",
    "fill_mode": "both",
    "interpolate_size": true
  }
}
```

## FLIP / transiciones de layout

`include/bamboo/anim/Flip.hpp` expone `FlipTracker` y el nodo opta con
`Element::layout_transition(key, duration_ms, timing)`. El host captura los
rects viejos antes del rebuild (`capture`), deja que el layout real produzca el
rect final y arranca (`start`) una `FlipRun` por clave. Cada frame
`advance()` escribe sólo campos de pintura (`anim_offset_x/y`,
`anim_scale_x/y`) para llevar el rect nuevo al viejo sin volver a medir ni
arreglar; el `rect` del nodo es siempre el final del layout. Al terminar se
limpia la transformación y el nodo queda asentado. Funciona con múltiples
claves simultáneas. La escala FLIP usa el mismo origen central que el renderer
(50 % 50 %); los hijos heredan el desplazamiento paint-only, no la escala (igual
que el resto de transformaciones CSS de la fase 1), y el hit-testing sigue
usando el rect final.

## Límites honestos

- El layout incremental de un nodo animado sólo recalcula su subárbol; los
  cambios de flujo que deberían mover a hermanos (por ejemplo animar `width`
  de un hijo dentro de una fila flex) no reflotan a los hermanos. Para
  distribuir espacio entre hermanos animá `flex-grow`/`flex-basis` dentro de
  un contenedor fijo (el host marca sucio al padre) o aceptá el reflow completo
  en `layout::compute()`.
- Los porcentajes de padding/margin/inset/gap/font-size se resuelven contra la
  caja del padre en el momento de la muestra, no contra un bloque contenedor
  con scroll ni cadenas de porcentajes anidadas.
- `height: auto` con contenido que cambia sin rebuild no re-mide el intrínseco
  hasta el siguiente rebuild.
- El texto re-mide y re-shapea al cambiar `font-size`; el relayout incremental
  invalida la memo de texto del subárbol.
