---
title: "Shadows"
group: guides
order: 70
summary: "One shadow system for all components: the silhouette comes from the node's own box and radii; theme sm/md/lg presets and per-layer control (dx, dy, blur, spread, intensity, opacity, color)."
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

> 🌐 [Leer en español](../../es/guides/shadows.md)

# Shadows

BamboUI's shadow is not an image or a separate rect: it is the node's own
silhouette offset and blurred by the rounded-rect shader. That is why a menu with per-corner radii blurs along those same corners,
and changing the radius changes the shadow without touching shadow code.

## The quick form: theme presets

In component props, `shadow: true` (md preset) or a named preset is enough.
Sizes (blur and dy) come from the theme, so switching themes repaints without
rebuilding props:

```cpp
Props{}.set("shadow", true)                          // md del tema
Props{}.set("shadow_preset", "sm")                   // sm|md|lg (también activa)
Props{}.set("shadow_preset", "lg").set("shadow_intensity", 0.7)
```

In the typed API, the same system lives in `shadow::ShadowProps` and is
applied to the element with `shadow::apply(el, props)` when building by hand.

## Fine control: one layer, all axes

Each layer is a `ShadowLayer` (`include/bamboo/ui/shadow.hpp`):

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

- `spread_x` greater than `spread_y` with `dy = 0` is a side shadow; a
  negative `dy` with negative `spread_y` is a shadow that only reaches
  upward (the example field with top halo uses dy -8, blur 18).
- `intensity` and `opacity` are not the same: intensity densifies the
  halo core; opacity attenuates the whole gradient.
- Transparent color is not "no shadow": it means "the theme color",
  so no component carries its own shadow hex.

Equivalent manifest props: `shadow_dx/dy/blur`,
`shadow_spread`, `shadow_spread_x/y`, `shadow_intensity`,
`shadow_opacity`, and `shadow_color`. Sentinel -1 means "whatever
the preset and theme say"; any other value is literal, including negative
offsets. `shadow: true` without a preset equals md.

## Multiple layers and Element shortcuts

```cpp
el.shadow(layer);                       // reemplaza desde la capa 0
el.shadow_add(layer2);                  // apila (máx. 4 capas; el resto se ignora)
el.shadow_stack({far, near});           // lista completa, de lejos a cerca
el.no_shadow();
el.shadow_sm(); el.shadow_md(); el.shadow_lg();  // presets del tema a mano
el.shadow_hover(layer);                 // solo cambia la sombra en hover
```

Layers are painted far to near, before the node's own fill. Blur is bounded
(`kMaxShadowBlur = 128`) because the halo grows the instance quad: it is fill-rate, not a blur pass.

## Where it appears in components

Button, input, select, tooltip, context menu, overlay, and code editor
expose their manifest shadow props; a select panel carries its own shadow
independent of the trigger. The example shadows card
(`examples/text/cards/shadows.cpp`) exercises the five surfaces with live
sliders over intensity, opacity, dx, and dy: it is the best place to see
what each knob does before deciding values in your app.

## Limits

- At most 4 layers per node; a fifth is silently ignored.
- Blur is analytic in the shader (SDF), not an image blur: a huge shadow
  costs fill-rate, not memory.
- On a node with an opaque fill, the renderer clips each layer's geometry
  to the outer halo (the interior covered by the node's own fill is not rasterized) and
  the shader discards pixels outside the blur. The visual result is the
  same as evaluating the full quad; cost drops to the visible band.

## Next steps

- [Styling and theme](styling-and-theme.md) — the theme's shadow tokens.
- [Overlays, menus, and tooltips](overlays-menus-tooltips.md) — where else they show up.
