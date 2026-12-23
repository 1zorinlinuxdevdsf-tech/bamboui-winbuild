---
title: "GIF Viewer (gifviewer)"
group: components
order: 100
summary: "Animated GIF viewer with configurable size, aspect fit, rounded corners, border and background."
---

> 🌐 [Leer en español](../../es/components/gifviewer.md)

# GIF Viewer — `gifviewer`

Animated GIF viewer with configurable size, aspect fit, rounded corners, border and background.

- Manifest: `components/gifviewer/data/component.json` (id `gifviewer`, version `0.1.0`)
- Typed API: `bamboo::gifviewer::build(props)`
- Header: `include/bamboo/components/gifviewer/GifViewerApi.hpp`

## How it is created

Same size and fit model as imagecontainer; frames advance in the renderer without manual ticking by the app.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("gifviewer", ui, Props{});
```

## Manifest props

Table generated from `components/gifviewer/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `src` | string | `""` |
| `width` | number | `0` |
| `height` | number | `0` |
| `fit` | string | `"cover"` |
| `radius` | number | `0` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `radius_bl` | number | `-1` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `opacity` | number | `1` |

## Bound animations

- Role `enter` → clip `gifviewer/enter/reveal` (automatic wiring by the registry).
- Role `hover` → clip `gifviewer/feedback/hover_zoom` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
