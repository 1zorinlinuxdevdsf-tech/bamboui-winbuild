---
title: "Titlebar (titlebar)"
group: components
order: 230
summary: "Custom window title bar with minimize/maximize/close controls."
---

# Titlebar — `titlebar`

Custom window title bar with minimize/maximize/close controls.

- Manifiesto: `components/titlebar/data/component.json` (id `titlebar`, version `0.1.0`)
- API tipada: `bamboo::titlebar::build(props, ui)`
- Cabecera: `include/bamboo/components/titlebar/TitlebarApi.hpp`

## Cómo se crea

Para ventanas frameless (native_titlebar=false). render_left/render_center dejan huecos para el chrome propio de la app.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("titlebar", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/titlebar/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `title` | string | `"BamboUI"` |
| `height` | number | `36` |
| `show_minimize` | boolean | `true` |
| `show_maximize` | boolean | `true` |
| `show_close` | boolean | `true` |

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
