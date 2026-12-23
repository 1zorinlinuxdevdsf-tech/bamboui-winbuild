---
title: "Color Picker (colorpicker)"
group: components
order: 50
summary: "HSV colour picker: saturation/value field, hue strip, hex input and swatches."
---

> 🌐 [Leer en español](../../es/components/colorpicker.md)

# Color Picker — `colorpicker`

HSV colour picker: saturation/value field, hue strip, hex input and swatches.

- Manifest: `components/colorpicker/data/component.json` (id `colorpicker`, version `0.1.0`)
- Typed API: `bamboo::colorpicker::build(ui, props)`
- Header: `include/bamboo/components/colorpicker/ColorPickerApi.hpp`

## How it is created

It needs Ui because its state (color and alpha) lives in the host under state_key. It shows an HSV field, hue strip, editable hex, and presets.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("colorpicker", ui, Props{});
```

## Manifest props

Table generated from `components/colorpicker/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `value` | string | `"#808080"` |
| `width` | number | `280` |
| `show_alpha` | boolean | `false` |
| `show_presets` | boolean | `true` |
| `compact` | boolean | `false` |
| `alpha` | number | `1.0` |
| `state_key` | string | `"colorpicker"` |

## Bound animations

- Role `enter` → clip `colorpicker/enter/palette_pop` (automatic wiring by the registry).
- Role `click` → clip `colorpicker/click/swatch_pop` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
