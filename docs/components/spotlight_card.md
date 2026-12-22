---
title: "Spotlight Card (`spotlight_card`)"
group: components
order: 307
summary: "Tarjeta con foco radial que sigue al puntero mediante gradiente radial SDF y bindings retenidos, portada de React Bits SpotlightCard. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
---

# Spotlight Card (`spotlight_card`)

Tarjeta con foco radial que sigue al puntero mediante gradiente radial SDF y bindings retenidos, portada de React Bits SpotlightCard. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.

- Manifiesto: `components/spotlight_card/data/component.json`
- Cabecera pública: `include/bamboo/components/spotlight_card/`

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `width` | number | `280` |
| `height` | number | `170` |
| `radius` | number | `-1` |
| `padding` | number | `16` |
| `intensity` | number | `0.18` |
| `spotlight_size` | number | `180` |
| `title` | string | `"Spotlight Card"` |
| `subtitle` | string | `"Hover to move the light"` |
| `title_color` | string | `""` |
| `subtitle_color` | string | `""` |
| `surface` | string | `""` |
| `spotlight_color` | string | `""` |
| `border_color` | string | `""` |
| `title_size` | number | `15` |
| `subtitle_size` | number | `11` |


## Uso y estado

```cpp
auto built = spotlightcard::build_with_state(
    {.width = 280, .height = 160, .intensity = 0.2, .title = "Spotlight"});
Element card = built.element; // hover callbacks conectados
built.state->move(x, y, 280, 160); built.state->leave();
```
La luz es un hijo absoluto con gradiente radial SDF (`Gradient` radial de 3 paradas) cuyo centro/opacidad se actualiza con `Signal<float>` + `bind_style` (sin rebuild). El borde y la superficie usan tokens del tema (`theme.surface`, `theme.border`, `theme.primary` por defecto). Roles: `enter → global/enter/fade_up`, `click → global/css/ripple_expand`.

## Fuente y licencia

Port de **React Bits SpotlightCard** — https://reactbits.dev/components/spotlight-card · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Sin `shape: beam` ni grano SVG; ver [Portar React Bits](../guides/porting-reactbits.md).

