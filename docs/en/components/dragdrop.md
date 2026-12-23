---
title: "Drag & Drop (dragdrop)"
group: components
order: 80
summary: "Behavior that turns any box into a draggable item, a drop target, or both, with groups that travel together."
---

> 🌐 [Leer en español](../../es/components/dragdrop.md)

# Drag & Drop — `dragdrop`

Behavior that turns any box into a draggable item, a drop target, or both, with groups that travel together.

- Manifest: `components/dragdrop/data/component.json` (id `dragdrop`, version `0.1.0`)
- Typed API: `bamboo::dragdrop::build / apply`
- Header: `include/bamboo/components/dragdrop/DragDropApi.hpp`

## How it is created

It is a behavior, not a widget: apply(el, props) decorates an existing node as a source, target, or both. See the drag-and-drop guide.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("dragdrop", ui, Props{});
```

## Manifest props

Table generated from `components/dragdrop/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `mode` | string | `"both"` |
| `key` | string | `""` |
| `group` | string | `""` |
| `accepts` | string | `"*"` |
| `enabled` | boolean | `true` |
| `width` | number | `0` |
| `height` | number | `0` |
| `padding` | number | `0` |
| `gap` | number | `0` |
| `direction` | string | `"column"` |
| `align` | string | `"stretch"` |
| `justify` | string | `"start"` |
| `background` | string | `""` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `radius` | number | `0` |
| `clip` | boolean | `false` |

## Bound animations

- Role `hover` → clip `dragdrop/feedback/hover_target` (automatic wiring by the registry).
- Role `loop` → clip `dragdrop/loop/drop_breathe` (automatic wiring by the registry).
- Role `click` → clip `dragdrop/click/snap_bounce` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
