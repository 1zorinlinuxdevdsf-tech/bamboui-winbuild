---
title: "Shiny Text (`shiny_text`)"
group: components
order: 305
summary: "Texto con relleno de gradiente animado por el clip CSS `shiny_text/loop/shine`, portado de React Bits ShinyText. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
---

# Shiny Text (`shiny_text`)

Texto con relleno de gradiente animado por el clip CSS `shiny_text/loop/shine`, portado de React Bits ShinyText. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.

- Manifiesto: `components/shiny_text/data/component.json`
- Cabecera pública: `include/bamboo/components/shiny_text/`

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `text` | string | `"Shiny Text"` |
| `color` | string | `"#b5b5b5"` |
| `shine_color` | string | `"#ffffff"` |
| `size` | number | `22` |
| `angle` | number | `110` |
| `bold` | boolean | `true` |


## Uso

```cpp
using namespace bamboo::shinytext;
Element el = build({.text = "SHINY TEXT", .size = 28, .color = "#b5b5b5",
                    .shine_color = "#ffffff", .angle = 110}, &ui);
// o registro:
Element reg = ui.components().create("shiny_text", ui,
    Props{}.set("text", "SHINY").set("size", 26.0));
```
En modo animado el nodo es un `Text` con `Style::text_gradient` y recibe el clip CSS v2 `shiny_text/loop/shine` (rol `loop`), que interpola `background-image` con un gradiente lineal de 4 paradas; `shaders/text.wgsl` rellena los glifos con ese gradiente leyendo un storage buffer de gradientes por glifo. `animated=false`/modo estático usa `text_color`/gradiente inicial.

Por registro (`ui.components().create("shiny_text", ...)`) los defaults de `color`/`shine_color` son los del manifiesto (`#b5b5b5` y `#ffffff`). Por API tipada, `ShinyTextProps` deja ambos strings vacíos por defecto y `initial_gradient()`/`build()` los resuelven con tokens del tema activo (`Theme::current().fg_muted` para la base y `Theme::current().fg` para el brillo); un valor explícito hex o token tiene prioridad. El id del clip/rol y las paradas del gradiente están en `bamboo::shinytext::contract` (`ShinyTextTypes.hpp`).

## Fuente y licencia

Port de **React Bits ShinyText** — https://reactbits.dev/text-animations/shiny-text · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. El clip fija la paleta gris/blanco; ver [Portar React Bits](../guides/porting-reactbits.md) y [Shader/animaciones](../guides/animations.md).

