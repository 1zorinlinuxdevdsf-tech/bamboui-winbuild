---
title: "Color Picker (colorpicker)"
group: components
order: 50
summary: "HSV colour picker: saturation/value field, hue strip, hex input and swatches."
---

> 🌐 [Read in English](../../en/components/colorpicker.md)

# Color Picker — `colorpicker`

HSV colour picker: saturation/value field, hue strip, hex input and swatches.

- Manifiesto: `components/colorpicker/data/component.json` (id `colorpicker`, version `0.1.0`)
- API tipada: `bamboo::colorpicker::build(ui, props)`
- Cabecera: `include/bamboo/components/colorpicker/ColorPickerApi.hpp`

## Cómo se crea

Necesita Ui porque su estado (color y alpha) vive en el host bajo state_key. Muestra campo HSV, tira de hue, hex editable y presets.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("colorpicker", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/colorpicker/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `value` | string | `"#808080"` |
| `width` | number | `280` |
| `show_alpha` | boolean | `false` |
| `show_presets` | boolean | `true` |
| `compact` | boolean | `false` |
| `alpha` | number | `1.0` |
| `state_key` | string | `"colorpicker"` |

## Animaciones enlazadas

- Rol `enter` → clip `colorpicker/enter/palette_pop` (cableado automático por el registro).
- Rol `click` → clip `colorpicker/click/swatch_pop` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
