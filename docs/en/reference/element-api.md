---
title: "Element API"
group: reference
order: 20
summary: "All of Element's fluent mutators grouped by family, exactly as they are in include/bamboo/ui/element.hpp, with the div/row/col/text/spacer primitives."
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

> 🌐 [Leer en español](../../es/reference/element-api.md)

# Element API (reference)

`Element` (`include/bamboo/ui/element.hpp`) is a by-value handle
to a node in the frame's arena. Each mutator writes to the node immediately
and returns the handle itself for chaining. This page lists the public
surface by family; layout semantics are in the
[Layout guide](../guides/layout.md).

Primitives: `div()` (container), `row()` (div in a row),
`col()` (div in a column), `text(s)` (plain text node), and
`spacer()` (growing div). Readers: `id()`, `valid()`,
`rect()`, and `style()`.

## Flex and flow

`flex()` / `flex_row()`, `flex_col()`, `grow(v)`,
`shrink(v)` (default 1; `shrink(0)` opt-out), `basis(len)`, `wrap()` / `nowrap()`
`items(Align)` + `items_start/center/end/stretch/baseline()`
`justify(Justify)` + `justify_start/center/end/between()`
`gap(v)` + `gap_1..gap_6()` (4 to 24 px in 4 px steps)

## Block, grid, and order

`block()`, `grid()`, `grid_cols(n|template)`,
`grid_rows(n|template)`, `grid_auto_fill(min_width)`,
`grid_col(c)`, `grid_row(r)`, `grid_span(cols, rows)`
`order(n)`, `align_content(v)`
`margin_auto_x()` / `margin_auto_y()` (auto margins on the axis)

## Size and spacing

`w(len)`, `h(len)`, `size(w, h)`, `size_full()`,
`full_width()`, `fit_content()`, `fit_width()`, `fit_height()` (explicit
`Length::Fit` intent, they do not stretch on the cross axis), `aspect_ratio(v)`,
`min_w/min_h(len)`, `max_w/max_h(len)`
`p/px/py/pt/pr/pb/pl(v)` + `p_1/p_2/p_3/p_4/p_5/p_6/p_8()`
`m(v)`, `mx(v)`, `my(v)`

## Position and layers

`absolute()`, `allow_overlap(bool)` (default: no overlapping in flow)
`top/right/bottom/left(v)` (in flow they offset relatively without moving siblings; in
absolute mode they resolve against the container's padding box)
`index(n)` — subtree paint layer (0 = tree order; kOverlayIndex = 1000 for window overlays)

## Incremental layout

`layout_dirty(bool = true)` — marks this subtree for
`layout::relayout_dirty()` (`<bamboo/ui/layout.hpp>`): only the
ancestor with defined width and height is re-measured/placed, without touching clean siblings. Limits and
fallback in [Layout](../guides/layout.md#incremental-relayout-of-dirty-subtrees).

## Painting

`bg(color)`, `bg_gradient(from, to, angle)` (0 = left→right, 90 = top→bottom)
`opacity(v)`, `clip()`, `rounded(v)` + `rounded_full/sm/md/lg/xl()`
`rounded_tl/tr/br/bl(v)`, `superellipse(power)`
`border(width, color)`, `border_color(color)`
`effect(Effect)`, `blur(sigma)`, `blur_mask(top, bottom)`, `liquid_glass(LiquidGlass)` (glass with refraction) and `grain(Grain)` / `grain(intensity, scale, dither, speed)` (grain + post-content dithering) and `border_beam(BorderBeam)` (animated gradient border with glow) and `vibrancy(sigma, Vibrancy)` (blur + saturation/brightness/contrast/tint; see [Effects](../components/effects.md)). For data-driven WGSL post-processes use `element.effect(effects::make_post_effect(id, numbers, colors))` or the helper `effects::post_process(element, id, numbers, colors)` (see [Custom effects](../guides/custom-effects.md))
`custom_paint(std::shared_ptr<const CustomPaintSource>)` attaches a GPU surface (`shader_surface`, `canvas`, `scene3d`) to the node: the renderer paints/composites it with the node's `Style` and follows its `content_signature()` for local damage
`text_gradient(Gradient)` / `text_gradient(from, to, angle)` / `disable_text_gradient()` fills the glyphs of a text node with the gradient (equivalent to `background-clip:text`); compatible with CSS clips that animate `background-image`
`anim_offset(x, y)`, `anim_scale(s)`, `translate_pct(x, y)`

## Shadows

`shadow(layer)` (replaces), `shadow_add(layer)` (stacks, max 4),
`shadow_stack({...})`, `no_shadow()`
`shadow(blur, dy, color)` (single-layer compatibility signature)
`shadow_sm()` / `shadow_md()` / `shadow_lg()` (theme presets)
`shadow_hover(layer)` (the shadow changes on hover; the rest does not)
Details in [Shadows](../guides/shadows.md).

## Text (generic surface)

`text_size(v)`, `text_color(color)`, `font_weight(w)`, `font_family(name)` (per-node family; the `text` manifest does not expose it, it is set after creation)
`letter_spacing(v)`, `leading(v)` (line-height), `text_align(v)`,
`cell_grid(w)` (layout in fixed columns of `w` px; terminal)
`text_wrap(v)` (Wrap/NoWrap/Ellipsis/Balance), `line_clamp(n)`,
`ellipsis()` (one line + cut), `text_offset(x, y)`
`text_selectable(bool)`, `text_runs(runs)`, `text_placeholder(bool)`
`shape(ShapePaint)` — analytic shape inscribed in the box (rect/line/polygon/ellipse)

## Media and icons on the node

`icon_svg(svg)`, `icon_tint(color)`, `icon_stretch()`
`image_path(path)`, `image_fit(Stretch/Contain/Cover)`
`editable(bool)`, `multiline(bool)`, `selection_bezier(bool)` (rounded corners on the selection)

## Per-node IME

`ime_enabled(bool)` (default `true`) enables/disables the IME client for the
field or surface. `ime_preedit(text, cursor, underline)` /
`clear_ime_preedit()` write the inline overlay into `Node::ime_state`
(`NodeImeState`: `preedit_text`, `preedit_cursor`, selection, visibility, and
underline; the renderer uses the `Theme::ime_preedit*` tokens). Focusable
surface hooks: `on_ime_commit(fn(std::string_view))`,
`on_ime_delete_surrounding(fn(offset, n) -> bool)`, `on_ime_reset(fn)`,
`on_ime_cursor_rect(fn(x, y, w, h) -> bool)`, and
`on_ime_surrounding_text(fn(text, cursor, anchor) -> bool)`. Details in
[IME input](../guides/input-ime.md).

## Resize and splits

`resizable` / `resize_grip(bool)` / `resize_key(k)` / `resize_limits(min_w, min_h)`
`splitter(FlexDirection)`, `split_ratio(v)`, `split_limits(a, b)`,
`split_radius(v)`, `split_style_panels(bool)`, `split_key(k)`
The `resize` component is the recommended path for bars between panels.

## Retained bindings (live values)

`bind_style(fn(Style&), {&signals}, {state_keys})`, `bind_bg`,
`bind_opacity`, `bind_text_color`, `bind_border_color`,
`bind_text(fn()->std::string)`, `bind_bounds(fn(Rect current, Rect parent)->Rect)`.
They attach a declarative value to the node; the host re-evaluates it in place when
a source changes (`Signal` or `State` key) and automatically classifies it as
paint-only, geometry override, or layout. There is no need to call
`set_paint_update`/`request_paint`. Details and examples in
[Retained updates and bindings](../guides/retained-updates.md).

**Recommended path:** bindings are the automatic default for every normal app
(labels, counters, bars, lists, animated values); the engine picks
paint-only, retained geometry, incremental layout, or full as appropriate.
See [decision guide](../guides/paint-only-guide.md).

**Advanced/legacy (escape hatch):** `Element::text_value(s)`,
`Element::set_bounds(rect)`, `Ui::find(key)`, `Ui::set_paint_update()`, and
`Ui::request_paint()`. Only for profiled hot paths with static layout and a fixed
box; they do not update layout/hit-testing/focus/scroll/children and can leave
the UI inconsistent if misused. Verify with `BAMBOO_PAINT_AUDIT=1`.
`Ui::refresh_bindings()` re-evaluates all bindings on the next frame.

## Composition

`child(Element)` (by value and by reference), `when(cond, fn)`
(fluent conditional), `key(k)` (stable node identity, e.g., in drag-and-drop)

## Events

`on_click(fn)`, `on_right_click(fn(x, y))`, `on_click_outside(fn)`
`on_hover_enter(fn)`, `on_hover_leave(fn)`, `hover_style(style)`
`on_drag(fn(normalized))`, `drag_vertical(bool)`, `on_drag_xy(fn(nx, ny))`
`on_text_change(fn(text))`, `on_enter(fn)`, `on_escape(fn)`
`on_wheel(fn(dx, dy)) -> bool` (raw wheel before scroll containers;
the terminal uses it for mouse reporting) and `on_layout(fn(Rect))` (final box
after every layout; the terminal derives its grid from that).
Item drag-and-drop: `drag_item(key, group)`, `drag_axis(axis)`,
`drag_bounds(bool)`, `drop_target(accepts, on_drop)`, `on_drop(fn)`,
`on_drag_start(fn)` — details in [Drag and drop](../guides/drag-and-drop.md).
`ignore_drag(bool)` removes a node (and its entire subtree) from the hit test that looks
for a drag source: a button or selector inside a draggable surface
(titlebar, panel header) keeps its click and does not start dragging the
ancestor.

## Links

`on_link(std::function<bool(std::string_view href)>)` intercepts clicks on
link runs (`TextRun::link`) throughout the subtree. The nearest ancestor wins;
returning `true` consumes the click and `false` lets it pass to the next ancestor
and, finally, to the system opener. `on_click` is still for the node;
`on_link` is per text range. Details in
[Events](../guides/events.md#links-in-text).

## Cursor

`cursor(Cursor)` (forces a shape in the subtree; `Cursor::Auto` = the host's),
`disable_cursor(Cursor)`, `disable_cursors(CursorSet)` (e.g., `{Cursor::IBeam, Cursor::Hand}`),
`disable_all_cursors()` (hides the pointer). A forbidden shape falls back to the arrow;
with the arrow forbidden, the pointer is hidden. Details in
[Events and input](../guides/events.md#pointer-cursor).

## Scrolling on the node

`scroll_enabled(bool)`, `scroll_options(ScrollOptions)`
`scroll_reveal(v)`, `scroll_reveal_on_hover(bool)`, `scroll_key(k)`
`virtualized(bool)`, `virtual_row_height(v)`, `virtual_overscan_rows(n)` (extra rows above/below the virtualized window) — details in [Scroll](../guides/scroll.md).

## Focusable surfaces (components that are apps)

`focusable(bool)` marks the node as a surface with its own keyboard (needs `key()`): a press on it or a descendant gives it focus; `Ui::request_focus(key)` focuses it in code and `Ui::surface_focused(key)` queries it. Its handlers, offered before the host's fields:
`on_key(fn(key, action, mods) -> bool consume)`, `on_char(fn(codepoint) -> bool consume)`,
`on_pointer_down/move/up(fn(x, y local))` (down implies capture until release).
The surface IME hooks are `on_ime_commit`, `on_ime_delete_surrounding`,
`on_ime_reset`, `on_ime_cursor_rect`, and `on_ime_surrounding_text` (see
[Per-node IME](#per-node-ime)).
Details in [Creating a component](../components/creating-a-component.md).

## Per-node shortcuts

`shortcut_enabled(Shortcut, bool)`, `disable_shortcut(Shortcut)`,
`shortcuts_enabled(bool)` (all four editing shortcuts at once).

## Animation and transitions

`motion(step)` attaches a paint-only player (v1 or CSS schema 2) returned by
`ui.anim().motion/play/.../play_css`; the core samples it every frame without
layout. `hover_transition(clip_id)` enables opt-in blending of the hover style with
a clip's curve. `transition(css)` registers a list of CSS transitions
(`"opacity 200ms ease, transform 300ms cubic-bezier(...) 50ms"`)
so that hovering a node with `hover_style` interpolates each property with its
duration, timing, and delay; on nodes without `hover_style` the same engine interpolates
style changes between frames (general transitions). Without calling it, hover
stays instantaneous.
`layout_transition(key, duration_ms = 300, timing = ease())` marks the node for
FLIP: the host captures its rect before the rebuild, lets the real layout
produce the final rect, and animates the difference with paint-only translate+scale without
per-frame layout. `on_animation_event(fn)` registers a callback that receives
`anim::CssEvent` (`animationstart/iteration/end/cancel` and
`transitionrun/end/cancel`) with timestamps from the runtime clock.
Details in [Animations](../guides/animations.md),
[CSS animations and transitions](../guides/css-animations.md),
[Layout, auto, and FLIP animations](../guides/css-layout-animations.md), and
[General transitions, events, and scroll timelines](../guides/css-timelines-events.md).

## Next steps

- [Layout guide](../guides/layout.md) — how they combine.
- [C++ API](cpp-api.md) — the rest of the headers.
