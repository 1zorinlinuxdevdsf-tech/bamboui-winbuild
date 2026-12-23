---
title: "Shader Surface (`shader_surface`)"
group: components
order: 300
summary: "Quad GPU con un preset WGSL data-driven de `shaders/surfaces/<id>.json + .wgsl`: uniforms estándar (16 slots + pointer_smooth), alpha_mode premultiplied, pointer easing, presets 1:1 de React Bits, offscreen al tamaño del nodo, Style/transform/clip-path/radius, daño local, paint_hz y placeholder de error."
---

# Shader Surface (`shader_surface`)

Quad GPU con un preset WGSL data-driven de `shaders/surfaces/<id>.json + .wgsl`: uniforms estándar, params, offscreen al tamaño del nodo, Style/transform/clip-path/radius, daño local, paint_hz y placeholder de error.

- Manifiesto: `components/shader_surface/data/component.json`
- Cabecera pública: `include/bamboo/components/shader_surface/`

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `preset` | string | `"aurora"` |
| `texture` | string | `""` |
| `width` | number | `320` |
| `height` | number | `180` |
| `radius` | number | `0` |
| `opacity` | number | `1` |
| `resolution_scale` | number | `-1` |
| `paint_hz` | number | `-1` |
| `paused` | boolean | `false` |
| `pointer_follow` | boolean | `false` |
| `params` | string | `""` |


## Presets y formato

Presets embebidos (réplicas 1:1 de React Bits): `aurora`, `plasma`, `orb`, `galaxy` y `ripple_grid` (ver [Shader Surfaces](../guides/shader-surfaces.md)). Los fondos `dot_grid`, `particles` y `waves` de React Bits viven como componentes Canvas2D (`components/{dot_grid,particles,waves}`). Cada preset se declara en `shaders/surfaces/<id>.json` con `entry`, `alpha_mode`, bloque opcional `pointer`, `resolution_scale`, `paint_hz`, `uniforms` (slot 0..15/component, min/max/default) y su `.wgsl` con `params[16]` + `pointer_smooth: vec4<f32>`.

```cpp
#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
shadersurface::ShaderSurfaceProps p;
p.preset = "plasma"; p.width = 360; p.height = 180; p.radius = 12;
p.numbers["speed"] = 1.4; p.colors["color"] = "primary";
Element el = shadersurface::build(p);
```
En el registro las props uniformes se pasan en `params` como JSON: `{"speed":1.4,"color":"#a6a3b8"}`.

## Integración y límites

Render offscreen `RGBA8Unorm` del tamaño `rect × scale × resolution_scale`, composición por SDF con radios/clip/clip-path/transform 2D-3D/opacidad, filtros del nodo después, culling por pantalla y daño local por firma. Errores de preset/WGSL se registran y muestran placeholder con color de error. Límites: target sin HDR, textura de usuario fija blanca, puntero local sin inversión 3D exacta, estado de puntero genérico suavizado (sin muelles por preset) y sin ripples de click persistentes en `ripple_grid`.

