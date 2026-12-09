---
title: "Icon (icon)"
group: components
order: 110
summary: "Monochrome SVG icons loaded from node_modules icon packages or a directory."
---

# Icon — `icon`

Monochrome SVG icons loaded from node_modules icon packages or a directory.

- Manifiesto: `components/icon/data/component.json` (id `icon`, version `0.1.0`)
- API tipada: `bamboo::icon::set(...).size().color()`
- Cabecera: `include/bamboo/components/icon/IconApi.hpp`

## Cómo se crea

El builder encadenable convierte a Element. Los nombres se resuelven en el pack de iconos; un SVG en línea tambien sirve como nombre.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("icon", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/icon/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `name` | string | `"home"` |
| `size` | number | `20` |
| `color` | string | `""` |

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
