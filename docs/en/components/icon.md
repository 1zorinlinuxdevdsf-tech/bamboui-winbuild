---
title: "Icon (icon)"
group: components
order: 110
summary: "Monochrome SVG icons loaded from node_modules icon packages or a directory."
---

> 🌐 [Leer en español](../../es/components/icon.md)

# Icon — `icon`

Monochrome SVG icons loaded from node_modules icon packages or a directory.

- Manifest: `components/icon/data/component.json` (id `icon`, version `0.1.0`)
- Typed API: `bamboo::icon::set(...).size().color()`
- Header: `include/bamboo/components/icon/IconApi.hpp`

## How it is created

The chainable builder converts to Element. Names resolve in the icon pack; inline SVG also works as a name.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("icon", ui, Props{});
```

## Manifest props

Table generated from `components/icon/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `name` | string | `"home"` |
| `size` | number | `20` |
| `color` | string | `""` |

## Bound animations

- Role `hover` → clip `icon/feedback/hover_pop` (automatic wiring by the registry).
- Role `press` → clip `icon/feedback/press_tap` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
