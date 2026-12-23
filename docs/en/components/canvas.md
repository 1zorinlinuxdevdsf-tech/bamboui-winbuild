---
title: "Canvas 2D (`canvas`)"
group: components
order: 301
summary: "Native Canvas2D surface in C++ compiled into the existing SDF/triangles/glyphs/images batch, with imperative API, declarative preset, and manual/paint_hz/static refresh modes."
---

> 🌐 [Leer en español](../../es/components/canvas.md)

# Canvas 2D (`canvas`)

Native Canvas2D surface in C++ compiled into the existing SDF/triangles/glyphs/images batch, with imperative API, declarative preset, and manual/paint_hz/static refresh modes.

- Manifest: `components/canvas/data/component.json`
- Public header: `include/bamboo/components/canvas/`

## Manifest props

| Prop | Type | Default |
| --- | --- | --- |
| `preset` | string | `"rings"` |
| `width` | number | `0` |
| `height` | number | `0` |
| `radius` | number | `-1` |
| `opacity` | number | `1` |
| `paint_hz` | number | `-1` |
| `paused` | boolean | `false` |


## API and refresh modes

```cpp
#include <bamboo/components/canvas/CanvasApi.hpp>
auto c = std::make_shared<canvas::Canvas2D>();
c->set_fill(rgb(0x7c5cff));
c->fill_round_rect(0, 0, 200, 100, 12);
c->set_fill_linear(0, 0, 200, 0, {{0.f, rgb(0x7c5cff)}, {1.f, rgb(0x2ee6d6)}});
c->set_font(14, true); c->fill_text("hola", 12, 80);
canvas::CanvasProps cp; cp.width = 200; cp.height = 100; cp.canvas = c;
Element el = canvas::build(cp);
```
`Canvas2D` records primitives and the renderer compiles them to `RectInstance`, triangles, glyphs, and images (see [Canvas 2D](../guides/canvas-2d.md)). `request_redraw()` changes the static signature; `set_paint_hz()` + `set_animation_callback()` redraw per tick; if nothing changes, the retained texture keeps the node. The registry's default preset is `rings` (`canvas/rings.json`).

## Limits

Normal premultiplied blend (no multiply/screen/add), rectangular clip, paths without even-odd holes, text/image without rotation (approximated by AABB), text gradient resolved to a color sampled at the anchor.
