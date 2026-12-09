---
title: "Layout"
group: guides
order: 10
summary: "Cómo se coloca todo: primitivas div/row/col, flex (dirección, grow, wrap, align, justify), block, grid, tamaños, espaciado y posición absoluta. Todo sale de Element y Style."
---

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
| Que envuelva a la siguiente línea | `.wrap()` ( `.nowrap()` vuelve) |
| Centrar contenido | `.items_center()` + `.justify_center()` |
| Repartir a los extremos | `.justify_between()` |
| Alinear por la baseline del texto | `.items_baseline()` |
| Margen automático (centrar en el eje) | `.margin_auto_x()` / `.margin_auto_y()` |
| Orden distinto al del árbol | `.order(n)` (estable: igual orden conserva el orden del árbol) |

Las tarjetas del ejemplo usan exactamente esto para fluir en filas: un contenedor `.flex().wrap().justify_center()` con tarjetas de ancho fijo (`examples/text/view.cpp`).

## Tamaños: Length, que no float

Ancho y alto son `Length` (`include/bamboo/ui/units.hpp`): un valor más una unidad, con auto por defecto.

```cpp
.w(px(120.0f))        // píxeles lógicos
.w(pct(100.0f))       // porcentaje del padre
.size(px(40), px(40))
.size_full()          // 100% × 100%
.min_w(px(80)).max_w(px(320))
.aspect_ratio(16.0f / 9.0f)  // 0 desactiva; deriva el eje auto desde el definido
```

Un cero en los props de componente (p. ej. `width` de un botón) significa «deja decidir al flujo», no «ancho cero». En `Element`, en cambio, ancho sin tocar es auto y lo manda el contenido o el padre.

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

- `absolute()` saca al nodo del flujo; `top/right/bottom/left` lo colocan.
- Los hijos en flujo **no se solapan por defecto** (`Overlap::Avoid`): solapar es una decisión explícita con `allow_overlap()` (badges, overlays).
- `index(n)` pinta el subárbol en una capa propia, en orden ascendente, y gana el hit-test contra capas inferiores. La constante del sistema para overlays de ventana es `kOverlayIndex = 1000`.

## Cuando un componente ya trae su layout

No pelees con el layout de un componente desde fuera si su superficie ya lo resuelve: `base` es columna con padding/gap y scroll; `containers` acepta dirección y alineación por props. Compón dentro, no fuerces fuera. La página de cada componente lista sus props de geometría.

## Límites

- Es un subconjunto flex: suficiente para las apps de ejemplo del árbol (`discord_example`, `text`), pero no es CSS completo.
- Los porcentajes se resuelven contra el espacio definido del padre; un porcentaje dentro de un contenedor sin alto definido cae a comportamiento auto.

## Siguientes pasos

- [Estilo y tema](styling-and-theme.md) — pintar lo que el layout coloca.
- [Referencia de Element](../reference/element-api.md) — la lista completa.
