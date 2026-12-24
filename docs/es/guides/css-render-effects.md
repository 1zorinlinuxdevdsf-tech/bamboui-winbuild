---
title: "Efectos de renderer CSS: transform 2D/3D, filtros, clip-path y gradientes"
group: guides
order: 104
summary: "Pintura real de rotate/skew/matrix y 3D con proyección en perspectiva, cadenas filter/backdrop-filter por etapas, clip-path SDF, y gradientes lineales/radiales animables."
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

> 🌐 [Read in English](../../en/guides/css-render-effects.md)

# Efectos de renderer CSS

La fase 2 añade al renderer pintura real para las propiedades CSS que antes
quedaban como estado. Todo se modela como datos en `Style`
(`include/bamboo/ui/style.hpp`) y los módulos de valor independientes:

| Módulo | API | Responsabilidad |
| --- | --- | --- |
| `include/bamboo/ui/transform.hpp`, `src/ui/transform.cpp` | `Mat4`, `Point3`, `transform_list_matrix`, `project_point`, `style_transform_matrix` | Matrices 4×4, operaciones 2D/3D, proyección CSS. |
| `include/bamboo/ui/filter.hpp`, `src/ui/filter.cpp` | `FilterList`, `parse_filter_list`, `interpolate_filter_list`, `apply_filter_color` | Cadenas de filtros, interpolación e identidad. |
| `include/bamboo/ui/clip_path.hpp`, `src/ui/clip_path.cpp` | `ClipPath`, `ResolvedClipPath`, `parse_clip_path`, `interpolate_clip_path`, `clip_path_contains` | Formas básicas y su SDF/Point-in-shape en CPU. |
| `include/bamboo/ui/paint.hpp` | `GradientKind`, `GradientStop`, `Gradient` | Gradientes lineales/radiales de hasta 4 paradas. |
| `shaders/rect.wgsl`, `shaders/text.wgsl`, `shaders/image.wgsl` | quads proyectados, clip-path, gradientes | Pintura por instancia. |
| `shaders/filter.wgsl`, `src/render/effects/filter/filter_effect.cpp` | pase post-contenido/backdrop | Cadenas de filtros y backdrop-filter. |

## Transform 2D y 3D

`transform` acepta las funciones 2D (`translate*`, `scale*`, `rotate`,
`skew*`, `matrix`) y las 3D: `perspective()`, `translateZ()`,
`translate3d()`, `rotateX/Y/Z()`, `scale3d()`, `scaleZ()` y `matrix3d()`.
`resolve_transform()` mantiene la forma canónica 2D para tests y componentes;
`write_css_property()` además rellena los campos 3D de `Style`
(`anim_translate_z`, `anim_scale_z`, `anim_rotate_x/y_deg`,
`anim_perspective_px`) y, cuando la lista es 3D sin translates porcentuales,
guarda la matriz 4×4 exacta en `Style::transform_matrix`.

En el renderer, cada nodo calcula una matriz local alrededor del centro de su
caja (origen CSS 50 % 50 %) y la compone con la transformación heredada de
ancestros; la propiedad `perspective` del padre se aplica también alrededor
de su centro al pasar a los hijos. Cada instancia de rect/glifo/imagen
transformada guarda sus cuatro esquinas proyectadas y su `w` homogénea; el
vertex shader emite el quad proyectado con `position.w = w`, de modo que la
GPU interpola perspectivamente las coordenadas locales/UV y el fragment
shader evalúa el SDF, gradiente y clip-path en el espacio local. Las
instancias sin transformación conservan exactamente el camino axis-aligned y
la ruta `simple` opaca.

Aproximaciones documentadas: no hay intersección real de planos 3D ni
`transform-style: preserve-3d`; el orden de pintado sigue el orden del árbol
(con `z-index`/`index`), y el texto se pinta como quads proyectados (sin
rasterizar de nuevo a la resolución proyectada, por lo que rotaciones muy
grandes o texturas muy ampliadas pueden perder nitidez). El hit-testing sigue
usando la caja de layout, no la silueta transformada.

## Filtros: `filter` y `backdrop-filter`

`parse_filter_list()` soporta cadenas de hasta `kMaxFilterOps` (7) con:
`blur()`, `brightness()`, `contrast()`, `saturate()`, `grayscale()`,
`sepia()`, `hue-rotate()`, `invert()`, `opacity()` y `drop-shadow()`.
`interpolate_filter_list()` interpola por función y rellena con la identidad
cuando las listas tienen distinta longitud o tipo.

La pintura usa el servicio de captura de backdrop existente
(`capture_backdrop`) y un pase modular `FilterEffect`:

- `backdrop_filter` abre una barrera antes del contenido del nodo: captura lo
  ya pintado detrás, aplica la cadena y lo compone enmascarado por radio y
  clip.
- `filter` abre una barrera después del contenido del nodo (incluidos hijos):
  captura la región pintada del nodo y la reescribe filtrada.

El shader `filter.wgsl` aplica matrices de color en alfa recto, un blur
acotado de 17 muestras (anillo + cruz) y un `drop-shadow` aproximado por
muestreo desplazado del alfa dentro de la caja capturada. Limitaciones
honestas: el blur de contenido es una aproximación de radio fijo en taps (no
jerárquica como el backdrop blur), `drop-shadow` no se expande fuera de la
caja del nodo (se recorta a la región capturada), y el pase de contenido
compone con blending premultiplicado estándar (en contenido semitransparente
puede haber una leve doble mezcla en bordes). `filter: blur()` mantiene además
la compatibilidad histórica con `Style::effect` cuando la cadena contiene un
único `blur()`; el renderer prioriza la cadena `Style::filter`.

## `clip-path`

Se soportan `inset()`, `circle()`, `ellipse()` y `polygon()` (hasta
`kMaxClipPolygonPoints` = 12 puntos en el parser; el shader de rects evalúa
hasta 6 puntos de polígono). `path()` se acepta con un subconjunto de
comandos rectos y se aplana a polígono con aviso.

La máscara se pinta en el fragment shader de rects con SDF/point-in-polygon
en coordenadas locales, con borde suavizado por `fwidth`, antes de aplicar
color y borde. Es animable e interpolable por forma (`interpolate_clip_path`).
Límite honesto: glifos e imágenes dentro de un nodo con `clip-path` no se
recortan todavía por la forma (sólo la geometría de rects/bordes/shadows del
propio nodo); los nodos hijos no heredan la máscara.

## Gradientes animables

`background-image` acepta `linear-gradient()` (ángulo/dirección y hasta 4
paradas con posición) y `radial-gradient()` básico (círculo/elipse con centro
y radio en %). `Gradient` conserva `from/to/angle` para el camino histórico de
2 paradas y añade `kind`, `stops[]`, `radial_*`. La interpolación interpola
ángulo (por el camino corto), colores y posiciones/paradas con relleno en
extremos; `linear-gradient()` y `radial-gradient()` con distinta clase no se
interpolan (snap al punto medio, como CSS con distinto tipo de imagen).

El shader de rects evalúa hasta 4 paradas en espacio local y un modo radial
por distancia normalizada (tanto el camino de interiores redondeados como el
borde usan la misma función radial). Límite: no hay `conic-gradient()`,
`repeating-*` ni `background-size/position`; los gradientes de scrollbars
siguen usando la ruta de 2 paradas.

### Gradiente sobre glifos (`text_gradient` / `background-clip:text`)

`Style::text_gradient` (`Element::text_gradient(g)` / `Element::text_gradient(from, to, angle)`)
marca que el gradiente de `Style::gradient` se usa como relleno de los glifos
en lugar de pintar un rectángulo de fondo (equivalente a `background-clip:
text`). El color de texto se pone transparente y el renderer sube un bloque de
32 floats por nodo al storage buffer de `shaders/text.wgsl`; cada glifo lleva
el índice del gradiente en `params[2]` y el fragment evalúa el gradiente en
espacio local del nodo. Como `background-image` es una propiedad CSS animable,
un clip CSS paint-only puede animar `background-image` con gradientes (el barrido de `shiny_text` se anima ahora por timer en su componente)
sin rebuild; `Element::disable_text_gradient()` vuelve al relleno plano.
Límite: el gradiente se calcula en el box del nodo, no por glifo ni con
`background-size/position`; los clips CSS que fijen `background-image` sobre
un nodo con `text_gradient` no pintan además el fondo rectangular.

## Datos y validación

Todos los tipos se validan en `parse_css_value()` y `parse_css_declaration()`;
las propiedades desconocidas y las funciones no soportadas producen errores o
avisos claros en el convertidor (`bamboo_anim_css2json`). Los campos nuevos de
`Style` se incorporan al hash de escena/estado retenido para que el repintado
incremental detecte cambios de filtro, clip-path, gradiente y transform 3D.
