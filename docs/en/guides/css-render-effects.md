---
title: "CSS renderer effects: 2D/3D transform, filters, clip-path, and gradients"
group: guides
order: 104
summary: "Real painting of rotate/skew/matrix and 3D with perspective projection, staged filter/backdrop-filter chains, SDF clip-path, and animatable linear/radial gradients."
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

> 🌐 [Leer en español](../../es/guides/css-render-effects.md)

# CSS renderer effects

Phase 2 adds real painting to the renderer for CSS properties that previously
remained as state. Everything is modeled as data in `Style`
(`include/bamboo/ui/style.hpp`) and independent value modules:

| Module | API | Responsibility |
| --- | --- | --- |
| `include/bamboo/ui/transform.hpp`, `src/ui/transform.cpp` | `Mat4`, `Point3`, `transform_list_matrix`, `project_point`, `style_transform_matrix` | 4×4 matrices, 2D/3D operations, CSS projection. |
| `include/bamboo/ui/filter.hpp`, `src/ui/filter.cpp` | `FilterList`, `parse_filter_list`, `interpolate_filter_list`, `apply_filter_color` | Filter chains, interpolation, and identity. |
| `include/bamboo/ui/clip_path.hpp`, `src/ui/clip_path.cpp` | `ClipPath`, `ResolvedClipPath`, `parse_clip_path`, `interpolate_clip_path`, `clip_path_contains` | Basic shapes and their SDF/point-in-shape on CPU. |
| `include/bamboo/ui/paint.hpp` | `GradientKind`, `GradientStop`, `Gradient` | Linear/radial gradients up to 4 stops. |
| `shaders/rect.wgsl`, `shaders/text.wgsl`, `shaders/image.wgsl` | projected quads, clip-path, gradients | Per-instance painting. |
| `shaders/filter.wgsl`, `src/render/effects/filter/filter_effect.cpp` | post-content/backdrop pass | Filter chains and backdrop-filter. |

## 2D and 3D transform

`transform` accepts 2D functions (`translate*`, `scale*`, `rotate`,
`skew*`, `matrix`) and 3D ones: `perspective()`, `translateZ()`,
`translate3d()`, `rotateX/Y/Z()`, `scale3d()`, `scaleZ()`, and `matrix3d()`.
`resolve_transform()` keeps the canonical 2D form for tests and components;
`write_css_property()` also fills the 3D fields of `Style`
(`anim_translate_z`, `anim_scale_z`, `anim_rotate_x/y_deg`,
`anim_perspective_px`) and, when the list is 3D without percentage translates,
stores the exact 4×4 matrix in `Style::transform_matrix`.

In the renderer, each node computes a local matrix around its box center
(CSS origin 50% 50%) and composes it with the inherited transform from
ancestors; the parent's `perspective` property also applies around
its center when passing to children. Each transformed rect/glyph/image instance
stores its four projected corners and its homogeneous `w`; the
vertex shader emits the projected quad with `position.w = w`, so the
GPU interpolates local/UV coordinates perspectively and the fragment
shader evaluates the SDF, gradient, and clip-path in local space.
Instances without transform keep exactly the axis-aligned path and
the opaque `simple` path.

Documented approximations: there is no real 3D plane intersection or
`transform-style: preserve-3d`; paint order follows tree order
(with `z-index`/`index`), and text is painted as projected quads (not
re-rasterized at projected resolution, so very large rotations or heavily
magnified textures can lose sharpness). Hit-testing keeps using the layout
box, not the transformed silhouette.

## Filters: `filter` and `backdrop-filter`

`parse_filter_list()` supports chains up to `kMaxFilterOps` (7) with:
`blur()`, `brightness()`, `contrast()`, `saturate()`, `grayscale()`,
`sepia()`, `hue-rotate()`, `invert()`, `opacity()`, and `drop-shadow()`.
`interpolate_filter_list()` interpolates per function and fills with identity
when lists have different lengths or types.

Painting uses the existing backdrop capture service
(`capture_backdrop`) and a modular `FilterEffect` pass:

- `backdrop_filter` opens a barrier before the node's content: captures what
  is already painted behind, applies the chain, and composites it masked by radius and
  clip.
- `filter` opens a barrier after the node's content (children included):
  captures the node's painted region and writes it back filtered.

The `filter.wgsl` shader applies color matrices in straight alpha, a bounded
17-sample blur (ring + cross), and a `drop-shadow` approximated by
offset alpha sampling inside the captured box. Honest limitations:
content blur is a fixed-tap-radius approximation (not
hierarchical like backdrop blur), `drop-shadow` does not expand outside the node
box (clipped to the captured region), and the content pass
composites with standard premultiplied blending (on semitransparent content
there can be slight double blending at edges). `filter: blur()` also keeps
historical compatibility with `Style::effect` when the chain contains a
single `blur()`; the renderer prioritizes the `Style::filter` chain.

## `clip-path`

`inset()`, `circle()`, `ellipse()`, and `polygon()` are supported (up to
`kMaxClipPolygonPoints` = 12 points in the parser; the rects shader evaluates
up to 6 polygon points). `path()` is accepted with a subset of straight
commands and flattened to a polygon with a warning.

The mask is painted in the rects fragment shader with SDF/point-in-polygon
in local coordinates, with edge softened by `fwidth`, before applying
color and border. It is animatable and interpolable per shape (`interpolate_clip_path`).
Honest limit: glyphs and images inside a node with `clip-path` are not
yet clipped by the shape (only the node's own rects/borders/shadows geometry);
child nodes do not inherit the mask.

## Animatable gradients

`background-image` accepts `linear-gradient()` (angle/direction and up to 4
stops with position) and basic `radial-gradient()` (circle/ellipse with center
and radius in %). `Gradient` keeps `from/to/angle` for the historical
2-stop path and adds `kind`, `stops[]`, `radial_*`. Interpolation interpolates
angle (short path), colors, and positions/stops with edge padding;
`linear-gradient()` and `radial-gradient()` of different class are not
interpolated (snap at midpoint, like CSS with different image type).

The rects shader evaluates up to 4 stops in local space and a radial mode
by normalized distance (both the rounded-interior path and the
border use the same radial function). Limit: no `conic-gradient()`,
`repeating-*`, or `background-size/position`; scrollbar gradients
keep using the 2-stop path.

### Gradient over glyphs (`text_gradient` / `background-clip:text`)

`Style::text_gradient` (`Element::text_gradient(g)` / `Element::text_gradient(from, to, angle)`)
marks that `Style::gradient` is used as glyph fill
instead of painting a background rectangle (equivalent to `background-clip:
text`). Text color is made transparent and the renderer uploads a block of
32 floats per node to the `shaders/text.wgsl` storage buffer; each glyph carries
the gradient index in `params[2]` and the fragment evaluates the gradient in
the node's local space. Since `background-image` is an animatable CSS property,
a paint-only CSS clip can animate `background-image` with gradients (`shiny_text`'s sweep is now animated by a timer in its component)
without rebuild; `Element::disable_text_gradient()` returns to flat fill.
Limit: the gradient is computed in the node box, not per glyph or with
`background-size/position`; CSS clips setting `background-image` on
a node with `text_gradient` do not also paint the rectangular background.

## Data and validation

All types are validated in `parse_css_value()` and `parse_css_declaration()`;
unknown properties and unsupported functions produce clear errors or warnings
in the converter (`bamboo_anim_css2json`). New `Style` fields are included in
the retained scene/state hash so incremental repaint detects filter, clip-path,
gradient, and 3D transform changes.
