---
title: "Layout, auto, and FLIP animations"
group: guides
order: 102
summary: "Layout channels animatable from CSS keyframes, width/height auto interpolation with interpolate-size, incremental subtree relayout, and paint-only FLIP transitions."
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

> 🌐 [Leer en español](../../es/guides/css-layout-animations.md)

# Layout, auto, and FLIP animations

Phase 2 CSS animations separate two paths by property in the central
registry `include/bamboo/anim/CssProperties.hpp`:

- **Paint** (`transform`, colors, shadows, filters, `clip-path`,
  `background-image`): sampled every frame in `advance_motion` and do not touch
  layout (`apply_css_layers_paint_only`).
- **Layout** (`width`, `height`, `min-*`, `max-*`, `padding-*`, `margin-*`,
  `top/right/bottom/left`, `gap`, `row-gap`, `column-gap`, `flex-basis`,
  `flex-grow`, `flex-shrink`, `font-size`, `border-width`): sampled in
  `include/bamboo/anim/CssLayout.hpp` / `src/anim/css_layout.cpp` with
  `sample_css_layout_layers()`, written into the node's `Style` **before**
  frame layout, and mark the subtree dirty.

The base capture (`CssBaseLayout`, `include/bamboo/core/frame.hpp`) stores layout
fields and the node's base rect. Before each sample the base style is restored,
so `fill-mode: none`, `replace`, `add`, and `accumulate`
see the style built by the component and when the animation ends the node
returns exactly to its base state.

## Incremental layout

`layout::relayout_animated_node()` (`src/layout/layout.cpp`) derives the node's new
outer box from its `Style` and base rect, invalidates only that
subtree's measure memo, measures and arranges only that subtree, and does not
re-measure siblings. `layout::relayout_dirty()` detects nodes with a valid
`CssBaseLayout` and routes them through this path; nodes without layout
animation keep the previous behavior of walking up to the ancestor with defined
size. If the change affects parent distribution (`flex-basis`,
`flex-grow`, `flex-shrink`, margins), the host marks the parent dirty so the
flex line is recomputed; siblings outside that parent are not re-measured.

When no node has a CSS layer with layout properties, the layout path is not
evaluated: `css_layers_have_layout()` returns false and only the existing
paint-only path runs.

## CSS values and `auto`

The registry accepts `px`, `%` (in `width`/`height`/`min-*`/`max-*`/`flex-basis`
stored as `Length::Unit::Percent`; in padding/margin/inset/gap/font-size
layout sampling resolves the percentage against the container box),
numbers for `flex-grow`/`flex-shrink`, and `auto` where applicable. Shorthands
`padding`, `margin`, `inset`, `gap`, and `border-width` are expanded in
`parse_css_declaration()` so JSON and the converter share rules.

### `width: auto` / `height: auto`

Keyframes can use `"auto"` in `width`, `height`, `min-width`,
`min-height`, `max-width`, and `max-height` (practical equivalent to
`interpolate-size: allow-keywords`; the clip declares it with
`"interpolate_size": true` in `animation`, which the converter emits when it sees
`interpolate-size: allow-keywords`). Base capture stores the intrinsic size measured
by the layout engine (`auto_w`/`auto_h`). Sampling converts `auto` to that
intrinsic px and then interpolates px→px with
`CssLengthContext`. A content change between frames rebuilds the node and
captures intrinsic size again; if content changes without rebuild it is not
detected automatically (documented limit).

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

## FLIP / layout transitions

`include/bamboo/anim/Flip.hpp` exposes `FlipTracker` and the node opts in with
`Element::layout_transition(key, duration_ms, timing)`. The host captures old
rects before the rebuild (`capture`), lets real layout produce the
final rect, and starts (`start`) a `FlipRun` per key. Each frame
`advance()` writes only paint fields (`anim_offset_x/y`,
`anim_scale_x/y`) to move the new rect to the old one without re-measuring or
arranging; the node's `rect` is always the layout's final rect. When done, the
transform is cleared and the node stays settled. It works with multiple
keys at once. FLIP scale uses the same center origin as the renderer
(50% 50%); children inherit the paint-only offset, not the scale (same
as other phase 1 CSS transforms), and hit-testing keeps using the final rect.

## Honest limits

- Incremental layout of an animated node only recomputes its subtree; flow
  changes that should move siblings (for example animating `width`
  of a child inside a flex row) do not reflow siblings. To distribute space
  between siblings, animate `flex-grow`/`flex-basis` inside a fixed
  container (the host marks the parent dirty), or accept full reflow
  in `layout::compute()`.
- Padding/margin/inset/gap/font-size percentages resolve against the
  parent box at sample time, not against a scroll container or nested percentage
  chains.
- `height: auto` with content changing without rebuild does not re-measure intrinsic size
  until the next rebuild.
- Text re-measures and re-shapes when `font-size` changes; incremental relayout
  invalidates the subtree's text memo.
