---
title: "Effects (effects)"
group: components
order: 90
summary: "Backdrop effects. blur blurs what is painted behind the node (CSS backdrop-filter) with an optional vertical mask gradient; the first effect of the family."
---

# Effects — `effects`

Backdrop effects. blur blurs what is painted behind the node (CSS backdrop-filter) with an optional vertical mask gradient; the first effect of the family.

- Manifiesto: `components/effects/data/component.json` (id `effects`, version `0.1.0`)
- API tipada: `bamboo::effects::blur(elemento, sigma)`
- Cabecera: `include/bamboo/components/effects/EffectsApi.hpp`

## Cómo se crea

La API tipada adjunta un blur de fondo a un Element existente; el manifiesto expone kind/blur/mask_top/mask_bottom para la via por registro.

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("effects", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/effects/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `kind` | string | `"blur"` |
| `blur` | number | `8` |
| `mask_top` | number | `0` |
| `mask_bottom` | number | `1` |

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
