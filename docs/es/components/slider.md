---
title: "Slider (slider)"
group: components
order: 200
summary: "Draggable horizontal or vertical range control with oval or cube shapes."
---

> 🌐 [Read in English](../../en/components/slider.md)

# Slider — `slider`

Draggable horizontal or vertical range control with oval or cube shapes.

- Manifiesto: `components/slider/data/component.json` (id `slider`, version `0.1.0`)
- API tipada: `bamboo::slider::build(SliderProps)`
- Cabecera: `include/bamboo/components/slider/SliderApi.hpp`

## Cómo se crea

Controlado: on_change(float) reporta el siguiente valor. Horizontal o vertical, oval o cubo.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("slider", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/slider/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `value` | number | `0` |
| `min` | number | `0` |
| `max` | number | `100` |
| `step` | number | `1` |
| `width` | number | `240` |
| `height` | number | `28` |
| `track_height` | number | `4` |
| `thumb_size` | number | `16` |
| `shape` | string | `"oval"` |
| `orientation` | string | `"horizontal"` |
| `radius` | number | `-1` |
| `disabled` | boolean | `false` |

## Animaciones enlazadas

- Rol `state` → clip `slider/state/thumb_glide` (consumido por el componente con `ui.anim().step()`).
- Rol `hover_thumb` → clip `slider/feedback/thumb_hover` (consumido por el componente/host con `ui.components().animation()`).
- Rol `press_thumb` → clip `slider/feedback/thumb_press` (consumido por el componente/host con `ui.components().animation()`).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
