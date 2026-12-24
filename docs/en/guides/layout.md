---
title: "Layout"
group: guides
order: 10
summary: "How everything is placed: div/row/col primitives, flex (direction, grow, CSS shrink, wrap, align, justify), block, grid, sizes with fit_content, spacing, absolute/relative positioning, relayout of dirty subtrees, and overflow diagnostics."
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

> 🌐 [Leer en español](../../es/guides/layout.md)

# Layout

BamboUI has no retained layout tree to reconcile. Every fluent call writes directly to the current frame's node (`include/bamboo/ui/element.hpp`, `include/bamboo/ui/style.hpp`), and the layout pass (`src/layout/layout.cpp`) measures and places that tree once per frame. Chaining never leaves dangling references or allocates: the handle is a by-value id.

## Primitives

Three functions create nodes, and they are all you need to compose by hand:

```cpp
Element box   = div();          // contenedor
Element rowEl = row();          // div().flex()      → dirección Row
Element colEl = col();          // div().flex_col() → dirección Column
Element label = text("Hola");   // nodo Text con ese contenido
Element gapEl = spacer();       // div().grow(): empuja ocupando el hueco
```

Default `Style`: Row direction, `grow = 0`, `shrink = 1`, `align_items = Stretch`, `justify = Start`. That is why a bare `div()` stretches its children: if you want column behavior, say so with `flex_col()`.

## Flex: day to day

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

Pieces you will use constantly:

| Need | Call |
| --- | --- |
| Fill the rest | `.grow(1.0f)` ; flexible base with `.basis(px(0))` |
| Do not shrink even when space is tight | `.shrink(0.0f)` |
| Fit the content | `.fit_content()` / `.fit_width()` / `.fit_height()` |
| Wrap to the next line | `.wrap()` (`.nowrap()` reverts) |
| Center content | `.items_center()` + `.justify_center()` |
| Spread to the ends | `.justify_between()` |
| Align by text baseline | `.items_baseline()` |
| Auto margin (center on the axis) | `.margin_auto_x()` / `.margin_auto_y()` |
| Order different from tree order | `.order(n)` (stable: equal order keeps tree order) |

The example cards use exactly this to flow in rows: a `.flex().wrap().justify_center()` container with fixed-width cards (`examples/text/view.cpp`).

### CSS-compatible shrink and overflow

By default **all** flex items participate in shrink with their
`Style::shrink` (default `1`): if the sum of bases, margins, and gaps exceeds the
main axis, each item yields space in proportion to `shrink * base` and the
distribution is recomputed if any reaches its floor (`min_w` in a row, `min_h` in a
column). `.shrink(0.0f)` is the explicit opt-out: that item keeps its size
and the rest absorbs the deficit (if nobody shrinks, the overflow is intentional).

The exception is a **scroll container** (`scroll_enabled()`): its content
keeps its natural size so the viewport has something to scroll. `block` mode
does not flow-shrink either, and `resizable` nodes (whose
size the host controls) are exempt so an auto-sized parent does not shrink them. This eliminates the classic case of
fixed-width buttons overflowing a narrow panel (e.g., 214 + 118 +
gap 10 in a 300 panel: both shrink and the right edge stays inside).

To diagnose real overflows (those remaining after shrink, due to
`shrink(0)` or `min` floors), `BAMBOO_LAYOUT_DEBUG` controls the
`[overflow]` warning from `src/layout/layout.cpp`: `0` turns it off, `1` warns about the residual,
`2` adds per-item detail and the overflows shrink resolved. Without the
variable, level is `1` in debug builds (`!NDEBUG`) and `0` in release. See
[Environment variables](../reference/environment-variables.md) and the
[Devtools](devtools.md) overlay.

## Sizes: Length, not float

Width and height are `Length` (`include/bamboo/ui/units.hpp`): a value plus a unit, auto by default.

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

`Length::Unit` has `Auto`, `Px`, `Percent`, and `Fit` (`fit_length()`). An
untouched axis is `Auto`: content or parent decides (cross-axis stretch
fills it). `Fit` is the **explicit** intent to fit content and does not
stretch on the cross axis. In legacy numeric component props, `width <= 0` still means
"no fixed width" for compatibility, but it is **deprecated**: in `button` use
`fit_content = true` (see [button](../components/button.md)).

## Spacing

`p/px/py/pt/pr/pb/pl` for padding and `m/mx/my` for margin, plus the `p_1…p_8` scale (4 px per step) and `gap_1…gap_6`. Auto margins absorb free space on the main axis, which is how you center a block without flex.

## Block and grid

Flex is the default mode and the one almost everything uses. There are two more in `Style` (`Display`):

```cpp
// Block: hijos apilados en vertical, ocupando el ancho (flujo CSS block).
Element page = div().block().gap(8.0f);

// Grid: tracks iguales, o auto-fill tipo CSS repeat(auto-fill, minmax(220px, 1fr)).
Element cards  = div().grid().grid_cols(3);
Element photos = div().grid().grid_auto_fill(220.0f);

// Colocación explícita (0-based) y spans.
Element wide = cell.grid_col(0).grid_row(0).grid_span(2, 1);
```

A photo album that adapts to width without media queries is the natural case for `grid_auto_fill`. Tracks can also be given as a template with `track_px()`, `fr()`, and `track_auto()` (see the `Element` reference).

## Absolute positioning and layers

```cpp
Element badge = div().absolute().top(4.0f).right(4.0f).allow_overlap();
Element panel = div().index(1000); // capa de paint por encima del árbol base
```

- `absolute()` takes the node out of flow; `top/right/bottom/left` place it against the container's **padding box** (`left(0).top(0)` covers padding too), and percentages/auto-span use that same box.
- An in-flow node (`PositionMode::Relative`, default) with `top/left` (or `bottom/right`) is visually offset without moving siblings or changing the parent's layout.
- In-flow children **do not overlap by default** (`Overlap::Avoid`): overlapping is an explicit decision with `allow_overlap()` (badges, overlays).
- `index(n)` paints the subtree on its own layer, in ascending order, and wins hit-testing against lower layers. The system constant for window overlays is `kOverlayIndex = 1000`.

## When a component already brings its layout

Do not fight a component's layout from outside if its surface already resolves it: `base` is a column with padding/gap and scroll; `containers` accepts direction and alignment as props. Compose inside, do not force outside. Each component page lists its geometry props.

## Incremental relayout of dirty subtrees

`layout::compute()` measures and places the whole tree, but the engine also exposes
`layout::relayout_dirty(frame, root, scale)`
(public header `<bamboo/ui/layout.hpp>`) to re-layout only subtrees marked with
`Element::layout_dirty()` (or `Node::layout_dirty`):

```cpp
#include <bamboo/ui/layout.hpp>

panel_a.layout_dirty(true);              // el panel tiene width y height definidos
if (!layout::relayout_dirty(frame, frame.root(), 1.0f)) {
    layout::compute(frame, frame.root(), w, h, 1.0f); // fallback seguro
}
```

- Each dirty node walks up to its nearest ancestor with **defined** `width` and `height`
  (`px`/`pct`); that is the subtree invalidated and measured/placed
  again. Nodes outside those subtrees are **not re-measured**: they keep their
  measure memo and `measure_calls`.
- Limits: the outer box of the dirty subtree must not change size or
  position (if it does, use `compute()` or mark the ancestor), the frame must have
  been measured in the same generation/shape, and ancestors depending
  on the subtree baseline must not be baseline-aligned. If something cannot
  be isolated, it returns `false` and flags remain for `compute()` to
  consume/clear.
- On success it consumes the flags, runs the subtree's `on_layout` callbacks, and bumps
  `layout_epoch` once. The automatic retained-scene path uses
  `relayout_subtree()` for its fixed roots; `relayout_dirty()` is the public
  API for hosts marking changes themselves (see
  [Retained updates](retained-updates.md)).

## Measuring the engine

The reproducible microbench `tests/layout_bench.cpp` (target
`bamboo_layout_bench`) builds a deterministic container tree
(flex row/column, wrap, and grid), runs 200 `layout::compute()` passes
varying width to force measure+arrange, and reports heap allocations,
bytes, and ms per pass:

```bash
cmake --build build --target bamboo_layout_bench
./build/bamboo_layout_bench 300
```

The engine uses a per-pass scratch arena (`ScratchArena` +
`LayoutScratch`, thread_local and reused) plus the grid occupancy bitmap;
after warm-up, passes allocate no heap in the
measure/arrange paths. This machine's numbers are in
[Benchmarks](benchmarks.md#layout-microbench).

## Layout animated from CSS

The CSS property registry (`include/bamboo/anim/CssProperties.hpp`) marks
which channels are layout (`width`, `height`, `min/max-*`, `padding-*`,
`margin-*`, `top/right/bottom/left`, `gap`/`row-gap`/`column-gap`,
`flex-basis`, `flex-grow`, `flex-shrink`, `font-size`, `border-width`). Sampling
a CSS layer separates paint from layout (`CssLayout.hpp`):

- If the layer touches layout, the host writes the values into the node's `Style`
  before layout, captures the base in `Node::css_layout_base`, and marks the
  subtree dirty. `layout::relayout_animated_node()` derives the outer box
  from `Style` and the base rect, measures/arranges only that subtree, and does not
  re-measure siblings. `layout::relayout_dirty()` routes nodes with a valid
  layout base through this path; the rest keep the earlier path of walking up to the
  ancestor with a defined size.
- `width/height/min/max/flex-basis` accept `px` and `%`; `grow/shrink` numbers;
  `padding/margin/inset/gap/font-size` resolve percentages against the
  container box. `auto` in width/height/min/max uses measured intrinsic size
  (`interpolate_size`) and interpolates px→px.
- `row-gap` and `column-gap` apply in layout (wrap, grid, and flex) with
  fallback to classic `gap` when negative.
- If no active CSS layer has layout properties, the path is not
  evaluated (zero added cost over paint-only).

Full guide and limits in
[Layout, auto, and FLIP animations](css-layout-animations.md).

## Limits

- It is still a subset of CSS: flex with shrink/grow/basis/wrap, block, and
  grid with tracks/span/auto-fill; no real negative margins, no
  `position: fixed`, and no exotic spec alignments.
- Percentages resolve against the parent's defined space; a percentage inside a container with no defined height falls back to auto behavior.

## Paint transforms

Layout places each node's rect; animations do not move it. `Element::translate_pct()` does
offset the rect in `arrange` (so percentages resolve against its own box inside
layout), while paint-only transforms written by the CSS animation runtime
(`Style::anim_offset_x/y`, `anim_translate_pct_x/y`, `anim_scale_x/y`) apply in the
renderer without reflow or hit-testing change. Since phase 2 the renderer paints
rotate/skew/matrix, 3D with perspective, filters, clip-path, and animated
gradients; layout channels apply before layout with incremental relayout.
Details in
[CSS animations and transitions](css-animations.md),
[Layout, auto, and FLIP animations](css-layout-animations.md), and
[CSS renderer effects](css-render-effects.md).

## Next steps

- [Styling and theme](styling-and-theme.md) — painting what layout places.
- [Retained updates](retained-updates.md) — incremental relayout and bindings.
- [Devtools](devtools.md) — rect and overflow overlay.
- [Element reference](../reference/element-api.md) — the complete list.
