---
title: "Resize (resize)"
group: components
order: 160
summary: "Standalone split bar that rebalances the two flow siblings around it; full line, three-dot, short capsule, or edge-to-edge hairline handle that uses the shapes line primitive and can be rotated to any angle."
---

> 🌐 [Leer en español](../../es/components/resize.md)

# Resize — `resize`

Standalone split bar that rebalances the two flow siblings around it; full line, three-dot, short capsule, or edge-to-edge hairline handle that uses the shapes line primitive and can be rotated to any angle.

- Manifest: `components/resize/data/component.json` (id `resize`, version `0.1.0`)
- Typed API: `bamboo::resize::build(props, ui)`
- Header: `include/bamboo/components/resize/ResizeApi.hpp`

## How it is created

Builds only the bar: it sits between two siblings in flow and rebalances their space. Without Ui there is no animated feedback.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("resize", ui, Props{});
```

## Manifest props

Table generated from `components/resize/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `axis` | string | `"horizontal"` |
| `handle` | string | `"line"` |
| `line_thickness` | number | `0` |
| `angle` | number | `-1` |
| `line_color` | string | `""` |
| `thickness` | number | `12` |
| `ratio` | number | `0.5` |
| `min_a` | number | `40` |
| `min_b` | number | `40` |
| `radius` | number | `-1` |
| `disabled` | boolean | `false` |
| `animated` | boolean | `true` |
| `key` | string | `""` |

## Bound animations

- Role `hover_dots` → clip `resize/feedback/hover` (consumed by the component/host with `ui.components().animation()`).
- Role `press_dot` → clip `resize/feedback/press` (consumed by the component/host with `ui.components().animation()`).
- Role `press_capsule` → clip `resize/feedback/press-capsule` (consumed by the component/host with `ui.components().animation()`).
- Role `enter` → clip `resize/enter/handle_in` (automatic wiring by the registry).
- Role `loop` → clip `resize/loop/handle_breathe` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
