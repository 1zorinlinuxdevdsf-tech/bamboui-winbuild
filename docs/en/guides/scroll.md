---
title: "Scroll"
group: guides
order: 60
summary: "Smooth scrolling viewports that never pay for layout: ScrollOptions, the scroll component, base/containers with scrolling, capsule bars, auto_bottom, and virtualized lists."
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

> 🌐 [Leer en español](../../es/guides/scroll.md)

# Scroll

Scrolling in BamboUI offsets already placed rects: a wheel gesture animates the
offset toward its target without re-measuring or re-placing anything
(`layout::step_scroll`). That is why a long list can wheel-scroll at
60 fps even with huge content: moving is not rebuilding.

## The single option: ScrollOptions

All behavior lives in `ScrollOptions`
(`include/bamboo/ui/scroll.hpp`):

| Field | Default | What it does |
| --- | --- | --- |
| `enabled` | false in struct; true via components | Enables the viewport |
| `mode` | Auto | Auto (only if overflowing), Always, Hover, or Hidden (wheel without bar) |
| `mode_x` | Inherit | Override for the horizontal bar mode (`Inherit` uses the same `mode` as vertical). In the registry passed as `scrollbar_x` |
| `side` | Right | Vertical bar side (Left/Right) |
| `axis` | Vertical | Vertical, Horizontal, or Both |
| `width` / `hover_width` | 4 / 8 | Thin capsule bar that grows on hover |
| `inset` / `radius` / `min_thumb` | 2 / capsule / 20 | Spacing, radius (-1 = full capsule), and minimum thumb size |
| `reserve_space` | true | Reserves a gutter for the bar (content never goes underneath) unless intentionally overlaying |
| `auto_bottom` | false | Sticks the viewport to the bottom when growing (consoles/logs) |
| `reveal` | Inherit | Always visible or only with the pointer over the container |

The app's global reveal is set with
`scroll::set_reveal_on_container_hover_default(bool)`; a specific node
overrides it with `scroll_reveal()` or `scroll_reveal_on_hover(bool)`.

## Three ways to get a viewport

```cpp
// 1. Un div cualquiera con el comportamiento puesto a mano.
Element panel = div().flex_col().scroll_enabled(true).scroll_key("panel");
panel.scroll_options(ScrollOptions{.enabled = true, .mode = ScrollbarMode::Auto});

// 2. El componente scroll: viewport fijo con tamaño propio.
Element list = ui.components().create("scroll", ui,
    Props{}.set("width", 220.0).set("height", 82.0)
           .set("scrollbar_side", "left").set("scrollbar_width", 3.0));

// 3. Superficies que ya scrollean: base y containers lo traen activo.
Element root = ui.components().create("base", ui, Props{}.set("padding", 32.0));
```

The manifest's flat props (`scrollbar`, `scrollbar_side`,
`scrollbar_width`, `scroll_key`…) are the same option without the struct
prefix: the three components (`base`, `containers`, `scroll`)
share the `scroll::from_props()` parser.

## Horizontal axis and both axes

`scroll_axis: "horizontal"` adds the bottom bar on column containers,
where the cross axis is width; `"both"` serves both bars.
The `scroll_horizontal: true` prop is the boolean shortcut for the former.

`scrollbar_x` (or `ScrollProps::mode_x`) allows a different mode for the
horizontal bar. The `input` component uses it for its default behavior: automatic
horizontal scroll following the caret with `scrollbar_x: "hidden"`, and a real
vertical bar (`"auto"`) when content exceeds the field height.

## auto_bottom: self-following logs

`auto_bottom: true` sticks the viewport to the bottom when content grows.
It is console behavior: new lines at the bottom without anyone scrolling.
Turn it off if your log should respect the user reading above.

## Middle button: autoscroll

Any viewport created by layout — `scroll` or `base`, a list, a card, the
editor, or a markdown document — supports middle-mouse-button autoscroll:

1. A middle click on the viewport activates it and sets the **anchor** at the
   pointer.
2. Moving farther down or up scrolls in that direction. Distance sets
   speed (up to 6000 px/s), so the farther away, the faster.
3. Another middle click, a left or right click, the wheel, or `Esc` stops it.
   Losing window focus does too.

While active, the pointer uses the **real system theme vertical resize cursor**
(`GLFW_VRESIZE_CURSOR`), not an app-drawn icon. Motion reuses the same smooth
loop as the wheel: there is no per-frame rebuild or layout, unless the viewport is
`virtualized`, which remounts its window as with any other scroll.

It is host behavior, not a prop: any `scroll_enabled(true)` in the
tree inherits it without touching the component.

## Long lists: virtualize

Scrolling is cheap; building ten thousand nodes is not. That is what
virtualized mode is for: the host marks the viewport and the view paints only the visible
window, reading the current offset with `ui.scroll_offset(key)`.

```cpp
Element feed = div().flex_col().scroll_enabled(true).scroll_key("feed")
                    .virtualized(true).virtual_row_height(28.0f);
const float off = ui.scroll_offset("feed"); // px de contenido ya desplazados
```

With `virtualized` active the wheel does not rebuild per event either: the
gesture keeps offsetting rects and the host rebuilds the window only when the
viewport's **current** offset leaves the row span already built
(`virtual_row_height * virtual_overscan_rows`). Wheel events must not
mark the tree dirty or preempt that rebuild by comparing against the far target;
the window refreshes when the real offset crosses the edge, not on every notch.
`virtual_overscan_rows` must match the overscan rows the view builds on each
side: the editor uses 24, Scrakk's explorer uses 12.

During a glide, that window rebuild happens within the frame interval: the
scroll branch does the build/layout and lets the same scheduled frame paint the new
window, without presenting an extra frame between two steps. The glide clock
(`m_scroll_next_time`) advances at display cadence and is not reset by
callbacks; only a real delay (>1.6 intervals) adjusts `dt`. This avoids 2–8 ms double
frames and pacing jumps that appeared when a virtualized window was
rebuilt between steps.

While a glide is active, the host defers pending rebuilds (for example
streaming repaints or animations) until scroll settles; only a virtualized
window leaving its range forces a rebuild during the glide. Thus an app requesting
repaint every frame cannot leave the wheel unresponsive. For diagnostics there are
`BAMBOO_SCROLL_TRACE` (wheel/smooth/frame draw) and `BAMBOO_REBUILD_TRACE`
(build/layout times and whether the rebuild happened during scroll).

## Limits

- The bar only appears if content actually overflows (Auto mode): a
  viewport that fits shows no empty gutter, even if `reserve_space` is true.
- The offset persisted by `scroll_key` survives rebuilds; without a key,
  the host derives a structural path, which may change if you reorder the tree.

## Next steps

- [Shadows](shadows.md) — elevating the scrolling panel.
- Component page: [scroll](../components/scroll.md).
