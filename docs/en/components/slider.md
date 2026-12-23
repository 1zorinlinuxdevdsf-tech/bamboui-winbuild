---
title: "Slider (slider)"
group: components
order: 200
summary: "Draggable horizontal or vertical range control with oval or cube shapes."
---

> 🌐 [Leer en español](../../es/components/slider.md)

# Slider — `slider`

Draggable horizontal or vertical range control with oval or cube shapes.

- Manifest: `components/slider/data/component.json` (id `slider`, version `0.1.0`)
- Typed API: `bamboo::slider::build(SliderProps)`
- Header: `include/bamboo/components/slider/SliderApi.hpp`

## How it is created

Controlled: on_change(float) reports the next value. Horizontal or vertical, oval or cube.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("slider", ui, Props{});
```

## Manifest props

Table generated from `components/slider/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `value` | number | `0` |
| `min` | number | `0` |
| `max` | number | `100` |
| `step` | number | `1` |
| `width` | number | `240` |
| `height` | number | `28` |
| `track_height` | number | `4` |
| `thumb_size` | number | `16` |
| `shape` | string | `"oval"` |
| `orientation` | string | `"horizontal"` |
| `radius` | number | `-1` |
| `disabled` | boolean | `false` |

## Bound animations

- Role `state` → clip `slider/state/thumb_glide` (consumed by the component with `ui.anim().step()`).
- Role `hover_thumb` → clip `slider/feedback/thumb_hover` (consumed by the component/host with `ui.components().animation()`).
- Role `press_thumb` → clip `slider/feedback/thumb_press` (consumed by the component/host with `ui.components().animation()`).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
