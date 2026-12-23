---
title: "Base (base)"
group: components
order: 10
summary: "Full-window themed surface that hosts other components."
---

> 🌐 [Leer en español](../../es/components/base.md)

# Base — `base`

Full-window themed surface that hosts other components.

- Manifest: `components/base/data/component.json` (id `base`, version `0.1.0`)
- Typed API: `bamboo::base::build(BaseProps)`
- Header: `include/bamboo/components/base/BaseApi.hpp`

## How it is created

ui.components().create("base", ui, Props{}.set("padding", 32.0).set("gap", 12.0)) contains the whole window: a column with scroll by default. It is the usual starting point.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("base", ui, Props{});
```

## Manifest props

Table generated from `components/base/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `padding` | number | `32` |
| `gap` | number | `12` |
| `scroll` | boolean | `true` |
| `scrollbar` | string | `"auto"` |
| `scrollbar_side` | string | `"right"` |
| `scrollbar_width` | number | `4` |
| `scrollbar_hover_width` | number | `8` |
| `scrollbar_inset` | number | `2` |
| `scrollbar_radius` | number | `-1` |
| `scrollbar_min_thumb` | number | `20` |
| `scrollbar_reserve` | boolean | `true` |
| `scrollbar_color` | string | `""` |
| `scrollbar_track_color` | string | `""` |
| `scroll_key` | string | `""` |

## Bound animations

- Role `enter` → clip `base/enter/surface_fade` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
