---
title: "Aurora (`aurora`)"
group: components
order: 303
summary: "Fondo Aurora animado portado de React Bits usando el preset WGSL `aurora` de shader_surface. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
---

# Aurora (`aurora`)

Fondo Aurora animado portado de React Bits usando el preset WGSL `aurora` de shader_surface. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.

- Manifiesto: `components/aurora/data/component.json`
- Cabecera pública: `include/bamboo/components/aurora/`

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `width` | number | `360` |
| `height` | number | `200` |
| `radius` | number | `0` |
| `opacity` | number | `1` |
| `color_a` | string | `"#7c5cff"` |
| `color_b` | string | `"#2ee6d6"` |
| `color_c` | string | `"#ff5fa2"` |
| `background` | string | `"#06070d"` |
| `speed` | number | `0.45` |
| `amplitude` | number | `0.34` |
| `density` | number | `2.3` |
| `intensity` | number | `1.0` |
| `paint_hz` | number | `-1` |
| `paused` | boolean | `false` |
| `pointer_follow` | boolean | `false` |


## Uso

```cpp
Element a = ui.components().create("aurora", ui,
    Props{}.set("width", 320.0).set("height", 170.0).set("radius", 10.0)
           .set("speed", 0.6).set("color_a", "#7c5cff"));
// o tipado:
aurora::AuroraProps p; p.width = 320; p.height = 170;
Element b = aurora::build(p);
```
Aurora envuelve `shader_surface` con el preset `aurora` y cualquiera de sus uniforms (`speed`, `amplitude`, `density`, `intensity`, `color_a/b/c`, `background`). `pointer_follow` activa el seguimiento del puntero. Animación de entrada: `global/enter/fade_up`.

Los defaults de color y rango viven en `components/aurora/data/component.json` (registro) y `shaders/surfaces/aurora.json` (preset WGSL); la lógica C++ no duplica hex ni cotas. Por API tipada, los colores vacíos (`AuroraProps{}` por defecto) heredan los defaults del preset `aurora`, mientras que el registro inyecta los del manifiesto del componente; las claves de props y el preset están centralizados en `bamboo::aurora::contract` (`AuroraTypes.hpp`).

## Fuente y licencia

Port de **React Bits Aurora** — https://reactbits.dev/backgrounds/aurora · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Reimplementación WGSL propia inspirada en el componente; ver [Portar React Bits](../guides/porting-reactbits.md).

