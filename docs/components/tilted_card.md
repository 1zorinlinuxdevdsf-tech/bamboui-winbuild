---
title: "Tilted Card (`tilted_card`)"
group: components
order: 304
summary: "Tarjeta con inclinación 3D real y glare radial que sigue al puntero, portada de React Bits TiltedCard. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
---

# Tilted Card (`tilted_card`)

Tarjeta con inclinación 3D real y glare radial que sigue al puntero, portada de React Bits TiltedCard. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.

- Manifiesto: `components/tilted_card/data/component.json`
- Cabecera pública: `include/bamboo/components/tilted_card/`

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `width` | number | `280` |
| `height` | number | `170` |
| `radius` | number | `-1` |
| `padding` | number | `16` |
| `max_tilt` | number | `12` |
| `perspective` | number | `800` |
| `scale_hover` | number | `1.04` |
| `glare` | number | `0.45` |
| `title` | string | `"Tilted Card"` |
| `subtitle` | string | `"Move the pointer to tilt"` |
| `surface` | string | `""` |
| `title_color` | string | `""` |
| `subtitle_color` | string | `""` |
| `border_color` | string | `""` |
| `glare_color` | string | `"#ffffff"` |
| `title_size` | number | `15` |
| `subtitle_size` | number | `11` |


## Uso y estado

```cpp
auto built = tiltedcard::build_with_state(
    {.width = 280, .height = 160, .max_tilt = 14, .title = "Tilted"});
Element el = built.element; // callbacks de hover ya conectados al estado
// opcional: built.state->move(x, y, 280, 160); built.state->leave();
```
`glare_color` vacío (default de la API tipada) usa `Theme::current().fg`; el registro inyecta `#ffffff` desde el manifiesto. El estado usa `Signal<float>` (`rotate_x/rotate_y/scale/lift/glare/glare_x/glare_y`) y `bind_style`; el renderer proyecta el nodo y sus hijos con `rotateX/rotateY`, perspectiva y escala reales, y el layer de glare aplica un gradiente radial que sigue al puntero. Roles de animación: `press → global/click/tap_pop`, `enter → global/enter/pop_in`.

## Fuente y licencia

Port de **React Bits TiltedCard** — https://reactbits.dev/components/tilted-card · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Adaptación C++/BamboUI sin física spring por frame ni flip trasero; ver [Portar React Bits](../guides/porting-reactbits.md).

