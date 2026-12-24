---
title: "Layout"
group: guides
order: 10
summary: "Cómo se coloca todo: primitivas div/row/col, flex (dirección, grow, shrink CSS, wrap, align, justify), block, grid, tamaños con fit_content, espaciado, posición absoluta/relativa, relayout por subárboles sucios y diagnóstico de overflow."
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

> 🌐 [Read in English](../../en/guides/layout.md)

# Layout

BamboUI no tiene un árbol de layout retenido que reconciliar. Cada llamada fluida escribe directamente en el nodo del frame actual (`include/bamboo/ui/element.hpp`, `include/bamboo/ui/style.hpp`), y el pase de layout (`src/layout/layout.cpp`) mide y coloca ese árbol una vez por frame. Encadenar nunca deja referencias colgando ni asigna: el handle es un id por valor.

## Primitivas

Tres funciones crean nodos, y son todo lo que necesitas para componer a mano:

```cpp
Element box   = div();          // contenedor
Element rowEl = row();          // div().flex()      → dirección Row
Element colEl = col();          // div().flex_col() → dirección Column
Element label = text("Hola");   // nodo Text con ese contenido
Element gapEl = spacer();       // div().grow(): empuja ocupando el hueco
```

`Style` por defecto: dirección Row, `grow = 0`, `shrink = 1`, `align_items = Stretch`, `justify = Start`. Por eso un `div()` suelto estira a sus hijos: si quieres comportamiento de columna, dilo con `flex_col()`.

## Flex: el día a día

```cpp
Element root = div()
    .flex_col()              // main axis vertical
    .gap(12.0f)              // hueco entre hijos (o gap_1..gap_6: 4,8,12,16,20,24)
    .p(24.0f)                // padding en los 4 lados (p_1..p_8: 4,8,…,32)
    .w(pct(100.0f))          // 100% del padre; px(v); sin tocar = auto
    .items_center()          // eje cruzado: start/center/end/stretch/baseline
    .justify_center();       // eje principal: start/center/end/between/around

Element header = div().flex().items_center().gap(8.0f).w(pct(100.0f));
header.child(logo).child(spacer()).child(actions); // spacer empuja actions a la derecha
```

Piezas que usarás constantemente:

| Necesidad | Llamada |
| --- | --- |
| Ocupar el resto | `.grow(1.0f)` ; base flexible con `.basis(px(0))` |
| No encoger aunque falte espacio | `.shrink(0.0f)` |
| Ajustar al contenido | `.fit_content()` / `.fit_width()` / `.fit_height()` |
| Que envuelva a la siguiente línea | `.wrap()` ( `.nowrap()` vuelve) |
| Centrar contenido | `.items_center()` + `.justify_center()` |
| Repartir a los extremos | `.justify_between()` |
| Alinear por la baseline del texto | `.items_baseline()` |
| Margen automático (centrar en el eje) | `.margin_auto_x()` / `.margin_auto_y()` |
| Orden distinto al del árbol | `.order(n)` (estable: igual orden conserva el orden del árbol) |

Las tarjetas del ejemplo usan exactamente esto para fluir en filas: un contenedor `.flex().wrap().justify_center()` con tarjetas de ancho fijo (`examples/text/view.cpp`).

### Shrink CSS-compatible y overflow

Por defecto **todos** los ítems flex participan del shrink con su
`Style::shrink` (default `1`): si la suma de bases, márgenes y gaps supera el
eje principal, cada ítem cede espacio en proporción a `shrink * base` y el
reparto se recalcula si alguno llega a su piso (`min_w` en fila, `min_h` en
columna). `.shrink(0.0f)` es el opt-out explícito: ese ítem conserva su tamaño
y el resto absorbe el déficit (si nadie encoge, el desborde es intencional).

La excepción es el **contenedor con scroll** (`scroll_enabled()`): su contenido
conserva el tamaño natural para que el viewport tenga algo que desplazar. El
modo `block` tampoco hace shrink de flujo, y los nodos `resizable` (cuyo
tamaño controla el host) quedan exentos para que un padre auto-sized no los
encoja. Esto elimina el caso clásico de
botones de ancho fijo que se salían de un panel estrecho (p. ej. 214 + 118 +
gap 10 en un panel de 300: ambos encogen y el borde derecho queda dentro).

Para diagnosticar desbordes reales (los que quedan tras el shrink, por
`shrink(0)` o pisos `min`), `BAMBOO_LAYOUT_DEBUG` controla el aviso
`[overflow]` de `src/layout/layout.cpp`: `0` lo apaga, `1` avisa del residual,
`2` añade el detalle por ítem y los overflows que el shrink resolvió. Sin la
variable, el nivel es `1` en builds debug (`!NDEBUG`) y `0` en release. Ver
[Variables de entorno](../reference/environment-variables.md) y el overlay de
[Devtools](devtools.md).

## Tamaños: Length, que no float

Ancho y alto son `Length` (`include/bamboo/ui/units.hpp`): un valor más una unidad, con auto por defecto.

```cpp
.w(px(120.0f))        // píxeles lógicos
.w(pct(100.0f))       // porcentaje del padre
.size(px(40), px(40))
.size_full()          // 100% × 100%
.min_w(px(80)).max_w(px(320))
.aspect_ratio(16.0f / 9.0f)  // 0 desactiva; deriva el eje auto desde el definido
.fit_content()        // width y height = Length::Fit (ajusta al contenido)
.fit_width()          // solo ancho; no lo estira el eje cruzado del padre
.fit_height()         // solo alto
```

`Length::Unit` tiene `Auto`, `Px`, `Percent` y `Fit` (`fit_length()`). Un
eje sin tocar es `Auto`: lo manda el contenido o el padre (el stretch del eje
cruzado lo rellena). `Fit` es la intención **explícita** de ajustar al
contenido y no se estira en el eje cruzado. En props numéricos legacy de
componentes, `width <= 0` sigue significando «sin ancho fijo» por
compatibilidad, pero está **deprecado**: en `button` usá
`fit_content = true` (ver [button](../components/button.md)).

## Espaciado

`p/px/py/pt/pr/pb/pl` para padding y `m/mx/my` para margen, más la escala `p_1…p_8` (4 px por paso) y `gap_1…gap_6`. Los márgenes auto absorben el espacio libre del eje principal, que es como se centra un bloque sin flex.

## Block y grid

Flex es el modo por defecto y el que usa casi todo. Hay dos más en `Style` (`Display`):

```cpp
// Block: hijos apilados en vertical, ocupando el ancho (flujo CSS block).
Element page = div().block().gap(8.0f);

// Grid: tracks iguales, o auto-fill tipo CSS repeat(auto-fill, minmax(220px, 1fr)).
Element cards  = div().grid().grid_cols(3);
Element photos = div().grid().grid_auto_fill(220.0f);

// Colocación explícita (0-based) y spans.
Element wide = cell.grid_col(0).grid_row(0).grid_span(2, 1);
```

Un álbum de fotos que se adapta al ancho sin media queries es el caso natural de `grid_auto_fill`. Los tracks también se pueden dar como plantilla con `track_px()`, `fr()` y `track_auto()` (ver la referencia de `Element`).

## Posición absoluta y capas

```cpp
Element badge = div().absolute().top(4.0f).right(4.0f).allow_overlap();
Element panel = div().index(1000); // capa de paint por encima del árbol base
```

- `absolute()` saca al nodo del flujo; `top/right/bottom/left` lo colocan contra el **padding box** del contenedor (un `left(0).top(0)` cubre también el padding), y los porcentajes/auto-span usan ese mismo box.
- Un nodo en flujo (`PositionMode::Relative`, default) con `top/left` (o `bottom/right`) se desplaza visualmente sin mover a sus hermanos ni cambiar el layout del padre.
- Los hijos en flujo **no se solapan por defecto** (`Overlap::Avoid`): solapar es una decisión explícita con `allow_overlap()` (badges, overlays).
- `index(n)` pinta el subárbol en una capa propia, en orden ascendente, y gana el hit-test contra capas inferiores. La constante del sistema para overlays de ventana es `kOverlayIndex = 1000`.

## Cuando un componente ya trae su layout

No pelees con el layout de un componente desde fuera si su superficie ya lo resuelve: `base` es columna con padding/gap y scroll; `containers` acepta dirección y alineación por props. Compón dentro, no fuerces fuera. La página de cada componente lista sus props de geometría.

## Relayout incremental por subárboles sucios

`layout::compute()` mide y coloca todo el árbol, pero el motor también expone
`layout::relayout_dirty(frame, root, scale)`
(cabecera pública `<bamboo/ui/layout.hpp>`) para re-layoutear solo los subárboles marcados con
`Element::layout_dirty()` (o `Node::layout_dirty`):

```cpp
#include <bamboo/ui/layout.hpp>

panel_a.layout_dirty(true);              // el panel tiene width y height definidos
if (!layout::relayout_dirty(frame, frame.root(), 1.0f)) {
    layout::compute(frame, frame.root(), w, h, 1.0f); // fallback seguro
}
```

- Cada nodo sucio se sube a su ancestro más cercano con `width` y `height`
  **definidos** (`px`/`pct`); ese es el subárbol que se invalida y se mide/coloca
  de nuevo. Los nodos fuera de esos subárboles **no se re-miden**: conservan su
  memo de measure y su `measure_calls`.
- Límites: el box exterior del subárbol sucio no debe cambiar de tamaño ni de
  posición (si cambia, usá `compute()` o marcá el ancestro), el frame tiene que
  haber sido medido en la misma generación/forma, y los ancestros que dependen
  de la baseline del subárbol no deben estar alineados por baseline. Si algo no
  se puede aislar, devuelve `false` y las flags quedan para que `compute()` las
  consuma/limpie.
- En éxito consume las flags, corre los `on_layout` del subárbol y bumpea el
  `layout_epoch` una vez. El camino automático de la escena retenida usa
  `relayout_subtree()` para sus raíces fijas; `relayout_dirty()` es la API
  pública para hosts que marcan cambios ellos mismos (ver
  [Actualizaciones retenidas](retained-updates.md)).

## Medir el motor

El microbench reproducible `tests/layout_bench.cpp` (target
`bamboo_layout_bench`) construye un árbol determinista de contenedores
(flex fila/columna, wrap y grid), ejecuta 200 pasadas de `layout::compute()`
variando el ancho para forzar measure+arrange y reporta allocations de heap,
bytes y ms por pasada:

```bash
cmake --build build --target bamboo_layout_bench
./build/bamboo_layout_bench 300
```

El motor usa una arena de scratch por pasada (`ScratchArena` +
`LayoutScratch`, thread_local y reutilizada) más el bitmap de ocupación de
grid; tras el warm-up las pasadas no asignan heap en las rutas de
measure/arrange. Los números de esta máquina están en
[Benchmarks](benchmarks.md#microbench-de-layout).

## Layout animado desde CSS

El registro de propiedades CSS (`include/bamboo/anim/CssProperties.hpp`) marca
qué canales son de layout (`width`, `height`, `min/max-*`, `padding-*`,
`margin-*`, `top/right/bottom/left`, `gap`/`row-gap`/`column-gap`,
`flex-basis`, `flex-grow`, `flex-shrink`, `font-size`, `border-width`). El
muestreo de una capa CSS separa pintura de layout (`CssLayout.hpp`):

- Si la capa toca layout, el host escribe los valores en el `Style` del nodo
  antes del layout, captura la base en `Node::css_layout_base` y marca el
  subárbol sucio. `layout::relayout_animated_node()` deriva la caja exterior
  desde el `Style` y el rect base, mide/arregla solo ese subárbol y no re-mide
  hermanos. `layout::relayout_dirty()` enruta por esta ruta a los nodos con
  base de layout válida; el resto sigue el camino anterior de subir al ancestro
  con tamaño definido.
- `width/height/min/max/flex-basis` aceptan `px` y `%`; `grow/shrink` números;
  `padding/margin/inset/gap/font-size` resuelven porcentajes contra la caja del
  contenedor. `auto` en width/height/min/max usa el intrínseco medido
  (`interpolate_size`) e interpola px→px.
- `row-gap` y `column-gap` se aplican en layout (wrap, grid y flex) con
  fallback al `gap` clásico cuando son negativos.
- Si ninguna capa CSS activa tiene propiedades de layout, el camino no se
  evalúa (cero costo adicional sobre paint-only).

Guía completa y límites en
[Animaciones de layout, auto y FLIP](css-layout-animations.md).

## Límites

- Sigue siendo un subconjunto de CSS: flex con shrink/grow/basis/wrap, block y
  grid con tracks/span/auto-fill; sin márgenes negativos reales, sin
  `position: fixed` ni alineaciones exóticas del spec.
- Los porcentajes se resuelven contra el espacio definido del padre; un porcentaje dentro de un contenedor sin alto definido cae a comportamiento auto.

## Transformaciones de pintura

El layout coloca el rect de cada nodo; las animaciones no lo mueven. `Element::translate_pct()` sí
desplaza el rect en `arrange` (por eso los porcentajes se resuelven contra la caja propia dentro
del layout), mientras que las transformaciones paint-only que escribe el runtime de animaciones
CSS (`Style::anim_offset_x/y`, `anim_translate_pct_x/y`, `anim_scale_x/y`) se aplican en el
renderer sin reflow ni cambio de hit-testing. Desde la fase 2 el renderer pinta
rotate/skew/matrix, 3D con perspectiva, filtros, clip-path y gradientes
animados; los canales de layout se aplican antes del layout con relayout
incremental. Detalle en
[Animaciones y transiciones CSS](css-animations.md),
[Animaciones de layout, auto y FLIP](css-layout-animations.md) y
[Efectos de renderer CSS](css-render-effects.md).

## Siguientes pasos

- [Estilo y tema](styling-and-theme.md) — pintar lo que el layout coloca.
- [Actualizaciones retenidas](retained-updates.md) — relayout incremental y bindings.
- [Devtools](devtools.md) — overlay de rects y overflow.
- [Referencia de Element](../reference/element-api.md) — la lista completa.
