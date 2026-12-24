---
title: "Sombras"
group: guides
order: 70
summary: "Un solo sistema de sombras para todos los componentes: la silueta sale de la caja y los radii del propio nodo; presets sm/md/lg del tema y control por capa (dx, dy, blur, spread, intensidad, opacidad, color)."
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

> 🌐 [Read in English](../../en/guides/shadows.md)

# Sombras

La sombra de BamboUI no es una imagen ni un rect aparte: es la silueta del
propio nodo desplazada y difuminada por el shader de rects redondeados. Por
eso un menú con radios por esquina difumina siguiendo esas mismas esquinas,
y cambiar el radio cambia la sombra sin tocar código de sombras.

## La forma rápida: presets del tema

En props de componente, basta `shadow: true` (preset md) o un preset con
nombre. Los tamaños (blur y dy) salen del tema, así que cambiar de tema
repinta sin reconstruir props:

```cpp
Props{}.set("shadow", true)                          // md del tema
Props{}.set("shadow_preset", "sm")                   // sm|md|lg (también activa)
Props{}.set("shadow_preset", "lg").set("shadow_intensity", 0.7)
```

En la API tipada, el mismo sistema vive en `shadow::ShadowProps` y se
aplica al elemento con `shadow::apply(el, props)` cuando construyes a mano.

## Control fino: una capa, todos los ejes

Cada capa es un `ShadowLayer` (`include/bamboo/ui/shadow.hpp`):

```cpp
Element card = div().bg(t.surface).rounded(10.0f);
card.shadow({
    .dx = 0.0f, .dy = 12.0f,        // dirección (negativo = hacia arriba)
    .blur = 26.0f,                  // suavidad (0 = borde duro con AA de 1 px)
    .spread = 2.0f,                 // dispersión uniforme (+ crece, - encoge)
    .spread_x = 0.0f, .spread_y = -2.0f, // dispersión por eje sobre la uniforme
    .intensity = 1.3f,              // densidad del halo (>1 concentra sin recolorear)
    .opacity = 0.85f,               // alfa final sobre el color
    .color = colors::transparent,   // transparente = Theme::shadow_color
});
```

- `spread_x` mayor que `spread_y` con `dy = 0` es una sombra lateral; un
  `dy` negativo con `spread_y` negativo es una sombra que solo alcanza
  hacia arriba (el ejemplo del campo con halo superior usa dy -8, blur 18).
- `intensity` y `opacity` no son lo mismo: la intensidad densifica el
  núcleo del halo; la opacidad atenúa todo el degradado.
- El color transparente no es «sin sombra»: significa «el color del tema»,
  así que ningún componente lleva su propio hex de sombra.

Props equivalentes en el manifiesto: `shadow_dx/dy/blur`,
`shadow_spread`, `shadow_spread_x/y`, `shadow_intensity`,
`shadow_opacity` y `shadow_color`. El centinela -1 significa «lo que
el preset y el tema digan»; cualquier otro valor es literal, incluidos los
desplazamientos negativos. `shadow: true` sin preset equivale a md.

## Varias capas y atajos de Element

```cpp
el.shadow(layer);                       // reemplaza desde la capa 0
el.shadow_add(layer2);                  // apila (máx. 4 capas; el resto se ignora)
el.shadow_stack({far, near});           // lista completa, de lejos a cerca
el.no_shadow();
el.shadow_sm(); el.shadow_md(); el.shadow_lg();  // presets del tema a mano
el.shadow_hover(layer);                 // solo cambia la sombra en hover
```

Las capas se pintan de lejos a cerca, antes del relleno del propio nodo. El
blur está acotado (`kMaxShadowBlur = 128`) porque el halo crece el quad de
la instancia: es fill-rate, no un pase de desenfoque.

## Dónde aparece en los componentes

Botón, input, select, tooltip, menú contextual, overlay y code editor
exponen las props de sombra de su manifiesto; el panel de un select lleva su
propia sombra independiente del disparador. La card de sombras del ejemplo
(`examples/text/cards/shadows.cpp`) ejercita las cinco superficies con
sliders vivos sobre intensidad, opacidad, dx y dy: es el mejor sitio para ver
qué hace cada knob antes de decidir valores en tu app.

## Límites

- Máximo 4 capas por nodo; una quinta se ignora en silencio.
- El blur es analítico en el shader (SDF), no un blur de imagen: una sombra
  enorme cuesta fill-rate, no memoria.
- En un nodo con relleno opaco, el renderer recorta la geometría de cada capa
  al halo exterior (el interior que tapa el propio relleno no se rasteriza) y
  el shader descarta los píxeles fuera del blur. El resultado visual es el
  mismo que evaluar el quad completo; el coste baja a la banda visible.

## Siguientes pasos

- [Estilo y tema](styling-and-theme.md) — los tokens de sombra del tema.
- [Overlays, menús y tooltips](overlays-menus-tooltips.md) — dónde más se ven.
