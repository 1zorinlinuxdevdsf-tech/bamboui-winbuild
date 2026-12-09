---
title: "Button (button)"
group: components
order: 20
summary: "Clickable single-line label with theme paint, configurable border and hover."
---

# Button — `button`

Clickable single-line label with theme paint, configurable border and hover.

- Manifiesto: `components/button/data/component.json` (id `button`, version `0.1.0`)
- API tipada: `bamboo::button::build(ButtonProps)`
- Cabecera: `include/bamboo/components/button/ButtonApi.hpp`

## Cómo se crea

button::build(props) devuelve un Element listo para on_click(fn). El color vacío en props string significa token del tema.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("button", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/button/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `value` | string | `"Button"` |
| `size` | number | `15` |
| `weight` | string | `"semibold"` |
| `width` | number | `0` |
| `height` | number | `40` |
| `padding_x` | number | `16` |
| `compact` | boolean | `false` |
| `radius` | number | `-1` |
| `border` | boolean | `true` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `align` | string | `"center"` |
| `text_x` | number | `0` |
| `text_y` | number | `0` |
| `hover` | boolean | `true` |
| `hover_background` | string | `""` |
| `hover_border_color` | string | `""` |
| `hover_text_color` | string | `""` |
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
| `leading` | number | `1.2` |
| `padding_left` | number | `-1` |
| `padding_right` | number | `-1` |

## Animaciones enlazadas

- Rol `hover` → clip `global/feedback/hover`

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta (ver [guía de animaciones](../guides/animations.md)).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
