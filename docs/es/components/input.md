---
title: "Input (input)"
group: components
order: 130
summary: "Single-line text field with a theme-default surface, per-component style overrides and real horizontal/vertical scroll."
---

<!--
  Copyright 2026 BamboUI Contributors

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.

  SPDX-License-Identifier: Apache-2.0
-->

> 🌐 [Read in English](../../en/components/input.md)

# Input — `input`

Single-line text field with a theme-default surface, per-component style overrides and real horizontal/vertical scroll.

- Manifiesto: `components/input/data/component.json` (id `input`, version `0.1.0`)
- API tipada: `bamboo::field::build(InputProps)`
- Cabecera: `include/bamboo/components/input/InputApi.hpp`

## Cómo se crea

Ojo: el namespace C++ es field, no input. Adjunta on_text_change al `Element` devuelto para leer el buffer fresco antes del siguiente build (el evento sube desde el editor interno hasta el wrapper del campo).

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("input", ui, Props{});
```

## Scroll y edición

El campo monta un viewport real del componente `scroll` (`bamboo::scroll::ScrollProps scroll` en `InputProps`) alrededor del texto editable:

- **Horizontal automático por defecto:** si el texto no cabe en el ancho, el campo hace pan horizontal siguiendo el caret (como cualquier input) sin dibujar barra horizontal (`scrollbar_x` = `"hidden"`). El offset se conserva por `name` mediante la clave de scroll del campo.
- **Vertical visible:** si el contenido supera el alto del campo (por ejemplo `height` pequeño o un `value` con saltos de línea), aparece la barra vertical real de BamboUI con el estilo y geometría del API de scroll (`scrollbar` = `"auto"` por defecto, `scrollbar_width`, colores, gradientes, liquid glass, etc.).
- **Desactivable:** `scroll: false` en el manifiesto (o `props.scroll.enabled = false` en la API tipada) apaga el scroll y recorta el contenido sin mover el viewport.
- **Eje y apariencia:** `scroll_axis` (`"both"`, `"horizontal"`, `"vertical"`), `scroll_horizontal: true`, `scrollbar_x` (`"hidden"`, `"auto"`, `"always"`, `"hover"`, `"inherit"`) y el resto de props de scrollbar comparten exactamente el API de [scroll](scroll.md). `scrollbar_x: "inherit"` hace que la barra horizontal use el mismo modo que `scrollbar`. El valor por defecto de `scrollbar_reserve` en input es `false` para que las barras sean overlay y el texto conserve todo el ancho; los campos verticales reservan su canal.

Ejemplo tipado:

```cpp
field::InputProps p;
p.name = "query";
p.value = long_text;
p.height = 36.0f;
p.scroll.enabled = true;
p.scroll.axis = ScrollAxis::Both;
p.scroll.mode = ScrollbarMode::Auto;     // barra vertical visible si desborda
p.scroll.mode_x = ScrollbarMode::Hidden; // horizontal automática sin barra
Element input = field::build(p);
input.on_text_change([&ui](const std::string& value) {
    ui.state().set_string("query", value);
});
```

Por registro:

```cpp
Element el = ui.components().create(
    "input", ui,
    Props{}
        .set("name", "query")
        .set("scroll_axis", "both")
        .set("scrollbar", "auto")
        .set("scrollbar_x", "auto")   // muestra también la barra horizontal
        .set("scrollbar_width", 6.0));
```

## Props del manifiesto

Tabla generada desde `components/input/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `name` | string | `""` |
| `value` | string | `""` |
| `placeholder` | string | `"Escribe algo…"` |
| `size` | number | `15` |
| `weight` | string | `"regular"` |
| `width` | number | `0` |
| `height` | number | `42` |
| `padding_x` | number | `12` |
| `radius` | number | `-1` |
| `border` | number | `1` |
| `border_width` | number | `-1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `placeholder_color` | string | `""` |
| `focused` | boolean | `false` |
| `disabled` | boolean | `false` |
| `enable_select_all` | boolean | `true` |
| `enable_copy` | boolean | `true` |
| `enable_cut` | boolean | `true` |
| `enable_paste` | boolean | `true` |
| `scroll` | boolean | `true` |
| `scrollbar` | string | `"auto"` |
| `scrollbar_side` | string | `"right"` |
| `scrollbar_x` | string | `"hidden"` |
| `scroll_axis` | string | `"both"` |
| `scroll_horizontal` | boolean | `false` |
| `scrollbar_width` | number | `4` |
| `scrollbar_hover_width` | number | `8` |
| `scrollbar_inset` | number | `2` |
| `scrollbar_radius` | number | `-1` |
| `scrollbar_min_thumb` | number | `20` |
| `scrollbar_reveal` | string | `"inherit"` |
| `scrollbar_reserve` | boolean | `false` |
| `scroll_auto_bottom` | boolean | `false` |
| `scroll_key` | string | `""` |
| `scrollbar_color` | string | `""` |
| `scrollbar_track_color` | string | `""` |
| `scrollbar_hover_color` | string | `""` |
| `scrollbar_opacity` | number | `1` |
| `scrollbar_hover_opacity` | number | `-1` |
| `scrollbar_gradient_from` | string | `""` |
| `scrollbar_gradient_to` | string | `""` |
| `scrollbar_gradient_angle` | number | `0` |
| `scrollbar_hover_gradient_from` | string | `""` |
| `scrollbar_hover_gradient_to` | string | `""` |
| `scrollbar_hover_gradient_angle` | number | `0` |
| `scrollbar_liquid_glass` | boolean | `false` |
| `scrollbar_hover_liquid_glass` | boolean | `false` |
| `scrollbar_glass_refraction` | number | `1` |
| `scrollbar_glass_magnify` | number | `0` |
| `scrollbar_glass_dispersion` | number | `0.12` |
| `scrollbar_glass_bend_curve` | number | `1.6` |
| `scrollbar_glass_bevel` | number | `0` |
| `scrollbar_glass_blur` | number | `0` |
| `scrollbar_glass_tint` | number | `0.6` |
| `scrollbar_glass_tint_color` | string | `""` |
| `scrollbar_glass_saturation` | number | `1` |
| `scrollbar_glass_rim` | number | `1` |
| `scrollbar_glass_fresnel` | number | `1` |
| `scrollbar_glass_light` | number | `1` |
| `scrollbar_glass_light_angle` | number | `270` |
| `scrollbar_glass_cursor_light` | boolean | `true` |
| `scrollbar_glass_mirror` | number | `1` |
| `scrollbar_glass_shadow` | number | `1` |
| `scrollbar_glass_opacity` | number | `1` |
| `scrollbar_track_opacity` | number | `1` |
| `scrollbar_track_gradient_from` | string | `""` |
| `scrollbar_track_gradient_to` | string | `""` |
| `scrollbar_track_gradient_angle` | number | `0` |
| `scrollbar_track_liquid_glass` | boolean | `false` |
| `scrollbar_track_glass_refraction` | number | `1` |
| `scrollbar_track_glass_magnify` | number | `0` |
| `scrollbar_track_glass_dispersion` | number | `0.12` |
| `scrollbar_track_glass_bend_curve` | number | `1.6` |
| `scrollbar_track_glass_bevel` | number | `0` |
| `scrollbar_track_glass_blur` | number | `0` |
| `scrollbar_track_glass_tint` | number | `0.6` |
| `scrollbar_track_glass_tint_color` | string | `""` |
| `scrollbar_track_glass_saturation` | number | `1` |
| `scrollbar_track_glass_rim` | number | `1` |
| `scrollbar_track_glass_fresnel` | number | `1` |
| `scrollbar_track_glass_light` | number | `1` |
| `scrollbar_track_glass_light_angle` | number | `270` |
| `scrollbar_track_glass_cursor_light` | boolean | `true` |
| `scrollbar_track_glass_mirror` | number | `1` |
| `scrollbar_track_glass_shadow` | number | `1` |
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

## Límites

- La barra horizontal está oculta por defecto para replicar el comportamiento de un input nativo; activala con `scrollbar_x="auto"` / `scrollbar_x="always"` o `scroll.mode_x`.
- La barra vertical solo se dibuja cuando el contenido desborda de verdad (modo `auto`). Si `scroll` está apagado, no hay pan por caret ni barras.
- El viewport interno no usa el padding del campo para el pan: el padding horizontal vive en el texto editable y el caret conserva ese margen al hacer scroll.

## Animaciones enlazadas

- Rol `hover` → clip `input/feedback/hover_lift` (cableado automático por el registro).
- Rol `enter` → clip `input/enter/slide_in` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
- [Scroll](../guides/scroll.md)
