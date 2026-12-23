---
title: "Checkbox (checkbox)"
group: components
order: 30
summary: "Square checkmark control with a replaceable SVG tick and configurable corner radius."
---

> 🌐 [Leer en español](../../es/components/checkbox.md)

# Checkbox — `checkbox`

Square checkmark control with a replaceable SVG tick and configurable corner radius.

- Manifest: `components/checkbox/data/component.json` (id `checkbox`, version `0.1.0`)
- Typed API: `bamboo::checkbox::build(props, ui)`
- Header: `include/bamboo/components/checkbox/CheckboxApi.hpp`

## How it is created

The form with Ui plays the state clip bound in the manifest; without Ui the tick appears instantly. It is controlled: on_change reports the next value.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("checkbox", ui, Props{});
```

## Manifest props

Table generated from `components/checkbox/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `checked` | boolean | `false` |
| `size` | number | `18` |
| `radius` | number | `-1` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `check` | string | `""` |
| `check_size` | number | `0` |
| `check_scale` | number | `0.68` |
| `check_color` | string | `""` |
| `disabled` | boolean | `false` |

## Bound animations

- Role `state` → clip `checkbox/state/check` (consumed by the component with `ui.anim().step()`).
- Role `hover` → clip `checkbox/feedback/hover_pop` (automatic wiring by the registry).
- Role `press` → clip `checkbox/feedback/press_squish` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
