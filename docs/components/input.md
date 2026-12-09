---
title: "Input (input)"
group: components
order: 130
summary: "Single-line text field with a theme-default surface and per-component style overrides."
---

# Input — `input`

Single-line text field with a theme-default surface and per-component style overrides.

- Manifiesto: `components/input/data/component.json` (id `input`, version `0.1.0`)
- API tipada: `bamboo::field::build(InputProps)`
- Cabecera: `include/bamboo/components/input/InputApi.hpp`

## Cómo se crea

Ojo: el namespace C++ es field, no input. Adjunta on_text_change para leer el buffer fresco antes del siguiente build.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("input", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/input/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `name` | string | `""` |
| `value` | string | `""` |
| `placeholder` | string | `"Escribe algo…"` |
| `size` | number | `15` |
| `weight` | string | `"regular"` |
| `width` | number | `0` |
| `height` | number | `42` |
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
| `shadow` | boolean | `false` |
| `shadow_preset` | string | `"none"` |
| `shadow_dx` | number | `-1` |
| `shadow_dy` | number | `-1` |
| `shadow_blur` | number | `-1` |
| `shadow_spread` | number | `0` |
| `shadow_spread_x` | number | `0` |
| `shadow_spread_y` | number | `0` |
| `shadow_intensity` | number | `1` |
| `shadow_opacity` | number | `1` |
| `shadow_color` | string | `""` |

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
