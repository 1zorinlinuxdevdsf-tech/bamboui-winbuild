---
title: "Multiline Input (multilineinput)"
group: components
order: 140
summary: "Scrollable multiline text field with the input surface and a bottom-right resize grip."
---

> 🌐 [Leer en español](../../es/components/multilineinput.md)

# Multiline Input — `multilineinput`

Scrollable multiline text field with the input surface and a bottom-right resize grip.

- Manifest: `components/multilineinput/data/component.json` (id `multilineinput`, version `0.1.0`)
- Typed API: `bamboo::multilineinput::build(props)`
- Header: `include/bamboo/components/multilineinput/MultiLineInputApi.hpp`

## How it is created

Same surface and shortcuts as input, with shared scroll and a bottom-right resize grip. Enter inserts a newline, it does not send.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("multilineinput", ui, Props{});
```

## Manifest props

Table generated from `components/multilineinput/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `name` | string | `""` |
| `value` | string | `""` |
| `placeholder` | string | `"Escribe un mensaje…"` |
| `size` | number | `15` |
| `weight` | string | `"regular"` |
| `width` | number | `0` |
| `height` | number | `120` |
| `min_width` | number | `160` |
| `min_height` | number | `88` |
| `padding_x` | number | `12` |
| `radius` | number | `-1` |
| `border` | number | `1` |
| `border_width` | number | `-1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `placeholder_color` | string | `""` |
| `focused` | boolean | `false` |
| `disabled` | boolean | `false` |
| `enable_select_all` | boolean | `true` |
| `enable_copy` | boolean | `true` |
| `enable_cut` | boolean | `true` |
| `enable_paste` | boolean | `true` |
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

## Limits

- **The resize grip is always present and cannot be turned off.** The builder attaches the bottom-right grip whenever the field is enabled (`if (!values.disabled) grip.resize_grip()` in `components/multilineinput/api/api.cpp`, which also sets `resizable(!disabled)`), and neither the manifest nor `MultilineInputProps` exposes any prop to disable it while the field is active; `min_width`/`min_height` only bound how far the user can shrink it. If you need a multiline textarea without a grip, it does not exist as such in BamboUI: build the field with your own multiline editable element (`editable()` + `multiline()`) or accept the grip.

## Bound animations

- Role `hover` → clip `multilineinput/feedback/hover_lift` (automatic wiring by the registry).
- Role `enter` → clip `multilineinput/enter/grow_in` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
