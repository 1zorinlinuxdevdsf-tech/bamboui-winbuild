---
title: "Catálogo de animaciones"
group: guides
order: 105
summary: "Catálogo completo de los 117 clips de BamboUI (13 históricos, 66 nuevos y 38 clips CSS schema 2): id, ámbito, disparador, propiedades, qué hace, cómo se reproduce e inspiración con enlaces."
---

# Catálogo de animaciones

Este catálogo se genera desde los JSON de `animations/` y los enlaces de
`components/*/data/component.json`. Cada clip es dato puro: el runtime no
conoce ninguno por nombre. La app [`examples/anim_gallery/`](../../examples/anim_gallery/)
muestra todos los clips (id, descripción, disparador, duración, canales e
inspiración salen del propio JSON) **sobre el componente real de su ámbito**:
`button`, `checkbox`, `switch`, `slider`, `input`, `multilineinput`, `text`,
`select`, `contextmenu`, `overlay`, `tooltip`, `code_editor`, `terminal`,
`scroll`, `markdown`, `effects`, `containers`, `colorpicker`, `dragdrop`,
`dynamicimage`, `gifviewer`, `imagecontainer`, `icon`, `shapes`, `resize`,
`titlebar` y `base` se instancian con el registro o su API tipada y props de
ejemplo; para `global` se usan componentes reales representativos (button,
containers, shapes, text). El clip del JSON anima ese componente real
(wrapper con `Motion.hpp` para hover/press/click/loop/entrada, estado real en
checkbox/switch/slider, caret real en code_editor, o geometría dirigida para
`exit`) con «Reproducir», auto-play y pestañas por ámbito en una fila
desplazable; la galería viste todo con un tema local monocromo (negro y
grises) y tarjetas de altura uniforme. El test `tests/anim_test.cpp`
comprueba que cada clip existe, se parsea, está referenciado por su
componente y se reproduce de forma determinista.

```bash
cmake --build build -j2 --target bamboo_anim_gallery_example bamboo_anim_tests
./build/bamboo_anim_gallery_example   # galería interactiva
ctest --test-dir build --output-on-failure -R anim
```

- **Total:** 117 clips (13 históricos + 66 nuevos + 37 clips CSS schema 2 bajo `global/css/` + 1 clip CSS de componente `shiny_text/loop/shine`).
- **Disparadores:** hover, press, click, toggle, loop, entrada, salida, estado y manual.
- **Modos de reproducción v1:** *progress* (por defecto: `t` es la curva y
  `offset_x/offset_y/scale` son valores finales multiplicados por el progreso) y
  *direct* (`"direct": true`: los canales se publican absolutos sobre la fase,
  para entradas, salidas, loops y pulsos de click).
- **Clips CSS v2 (`"schema": 2`):** keyframes con selectores CSS (`from`, `to`,
  porcentajes y listas múltiples), `animation` objeto o shorthand, timing
  functions CSS (`cubic-bezier()`, `steps()`, `linear()`, keywords), delay,
  fill, direction, iteraciones infinitas, pause, composición y propiedades
  `transform`/`opacity`/color/radio/sombra/blur. Ver
  [Animaciones y transiciones CSS](css-animations.md) y la sección
  [Clips CSS v2](#clips-css-v2-schema-2) al final.
- **Vocabulario de easings v1:** `linear`, `in/out/in_out_quad`, `in/out/in_out_cubic`,
  `in/out/in_out_quart`, `in/out/in_out_quint`, `in/out/in_out_sine`,
  `in/out/in_out_expo`, `in/out/in_out_circ`, `in/out/in_out_back`,
  `in/out/in_out_elastic`, `in/out/in_out_bounce`, `spring_soft`, `spring_snappy`.
  Los clips CSS v2 aceptan además las funciones de CSS Easing Functions Level 1.

## Fuentes de inspiración

- [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion)
- [Arc UI glass tab bar](http://uiarc.dev/components/glass-tabbar)
- [Chrome: stagger with sibling-index()](https://developer.chrome.com/docs/modern-web-guidance/guides/ui-behaviors/dynamic-sibling-animations)
- [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui)
- [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown)
- [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign)
- [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming)
- [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works)
- [Moonb: UI animation 12 real examples](https://www.moonb.io/blog/ui-animation)
- [Motion and micro-interaction patterns](https://dennypratama.com/blog/motion-micro-interaction-patterns-production-ui-ux)
- [Motion: Skeleton shimmer example](https://motion.dev/examples/react-skeleton-shimmer)
- [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations)
- [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast)
- [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life)
- [Stripe hover arrow button effects](https://www.aicssanimations.com/guides/button-hover-effect-examples)
- [Stripe payment success page patterns](https://stripe.com/resources/more/payment-successful-pages)
- [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md)
- [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app)
- [Vercel Web Interface Guidelines](https://vercel.com/design/guidelines)

## Resumen por ámbito

| Ámbito | Clips | Nuevos | Disparadores |
| --- | --- | --- | --- |
| `global` | 30 | 24 | click, entrada, hover, loop |
| `base` | 1 | 1 | entrada |
| `button` | 3 | 3 | click, hover, press |
| `checkbox` | 3 | 2 | estado, hover, press |
| `code_editor` | 4 | 2 | entrada, estado, loop |
| `colorpicker` | 2 | 2 | click, entrada |
| `containers` | 2 | 2 | entrada, hover |
| `contextmenu` | 3 | 3 | entrada, hover, press |
| `dragdrop` | 3 | 3 | click, hover, loop |
| `dynamicimage` | 2 | 2 | entrada, loop |
| `effects` | 2 | 2 | entrada, loop |
| `gifviewer` | 2 | 2 | entrada, hover |
| `icon` | 2 | 2 | hover, press |
| `imagecontainer` | 2 | 2 | hover, loop |
| `input` | 2 | 2 | entrada, hover |
| `markdown` | 2 | 2 | entrada, hover |
| `multilineinput` | 2 | 2 | entrada, hover |
| `overlay` | 3 | 3 | entrada, hover, salida |
| `resize` | 5 | 2 | entrada, hover, loop, press |
| `scroll` | 2 | 2 | entrada, hover |
| `select` | 3 | 3 | entrada, hover, press |
| `shapes` | 2 | 2 | entrada, hover |
| `slider` | 3 | 3 | estado, hover, press |
| `switch` | 3 | 2 | estado, hover, press |
| `terminal` | 2 | 2 | entrada, loop |
| `text` | 2 | 2 | entrada, loop |
| `titlebar` | 2 | 2 | entrada, hover |
| `tooltip` | 2 | 2 | entrada, salida |

## Catálogo completo por ámbito

### global (13)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `global/click/tap_pop` | nuevo / direct | click | 210 | t, scale, opacity | Pop táctil de énfasis al hacer click (escala 1.08 y vuelve); feedback inmediato para botones e iconos. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life) |
| `global/enter/fade_up` | nuevo / direct | entrada | 260 | t, opacity, offset_y, scale | Entrada genérica: fundido con deslizamiento vertical de 10 px; pensada para overlays y paneles. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `global/enter/pop_in` | nuevo / direct | entrada | 280 | t, opacity, scale, offset_y | Entrada con rebote elástico (spring/out_back) desde 86% de escala; para popovers y diálogos. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `global/enter/stagger_up` | nuevo / direct | entrada | 320 | t, opacity, offset_y, scale | Entrada corta para elementos de lista; combinar con phase_offset para una cascada escalonada. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Chrome: stagger with sibling-index()](https://developer.chrome.com/docs/modern-web-guidance/guides/ui-behaviors/dynamic-sibling-animations) |
| `global/feedback/hover` | histórico / progress | hover | 1 | t | Enter and leave of any hover style. Near-instant. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `global/feedback/lift` | histórico / progress | hover | 180 | t, offset_y, scale | Paint-only lift for any element. t is the curve; offset_y and scale are the final transform, so the same clip raises on enter and lowers on leave. Trigger it from hover, click or code. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |
| `global/feedback/shake` | nuevo / direct | click | 380 | t, offset_x, opacity | Sacudida horizontal de validación en error: oscilación amortiguada con retorno exacto al reposo. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Motion and micro-interaction patterns](https://dennypratama.com/blog/motion-micro-interaction-patterns-production-ui-ux) |
| `global/lab/drift` | histórico / progress | loop | 9000 | t, offset_x, offset_y | Paint-only looping orbit for the Effects Lab background blobs. Constant t=1 so motion multiplies channels directly; the core applies offset_x/offset_y without rebuilding or laying out the tree. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Vercel Web Interface Guidelines](https://vercel.com/design/guidelines) |
| `global/lab/drift_small` | histórico / progress | loop | 6000 | t, offset_x, offset_y | Paint-only looping orbit for the Effects Lab small background shapes (smaller amplitude). | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Vercel Web Interface Guidelines](https://vercel.com/design/guidelines) |
| `global/loop/breathe` | nuevo / direct | loop | 2400 | t, opacity | Respiración lenta de opacidad para focos y estados vivos; loop paint-only a 30 Hz. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |
| `global/state/thinking` | histórico / progress | loop | 1800 | t, opacity | Paint-only Thinking label pulse: 1.8s ease-in-out opacity 0.55 -> 1 -> 0.55, matching Boreal's label-pulse animation. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `global/state/thinking_dots` | histórico / progress | loop | — | t, opacity | Paint-only Thinking lattice wave: t is the cell pulse curve (rest 0.20 to 1.0) and opacity maps t linearly across 0.20..1.0, matching Boreal's diagonal 1.7s wave with per-cell phase offsets. | Clip global de utilidad: se reproduce con `ui.anim().play/hold/motion` o desde la galería. | [Moonb: UI animation 12 real examples](https://www.moonb.io/blog/ui-animation) |
| `global/transition/hover_soft` | nuevo / progress | hover | 140 | t | Interpolación del estilo de hover (color, borde, opacidad) frame a frame vía hover_mix; opt-in con hover_transition(). | `button` rol `hover_transition` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### base (1)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `base/enter/surface_fade` | nuevo / direct | entrada | 260 | t, opacity | Aparición suave de la superficie raíz de la app al montar la primera ventana. | `base` rol `enter` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### button (3)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `button/click/tap_pop` | nuevo / direct | click | 210 | t, scale, offset_y, opacity | Pop de confirmación tras el click: pequeño rebote de escala con elevación de 1 px. | `button` rol `click` (auto, cableado por el registro) | [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life) |
| `button/feedback/hover_nudge` | nuevo / progress | hover | 160 | t, offset_x | Hover con desplazamiento horizontal de 3 px: el botón acompaña la dirección de la acción (patrón flecha de Stripe). | `button` rol `hover` (auto, cableado por el registro) | [Stripe hover arrow button effects](https://www.aicssanimations.com/guides/button-hover-effect-examples) |
| `button/feedback/press_compress` | nuevo / progress | press | 110 | t, scale, offset_y | Compresión al pulsar: 95% de escala y 1.5 px de hundimiento, liberado al soltar. | `button` rol `press` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### checkbox (3)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `checkbox/feedback/hover_pop` | nuevo / progress | hover | 140 | t, scale | Hover del checkbox: la caja crece al 108% con curva out_back para invitar al click. | `checkbox` rol `hover` (auto, cableado por el registro) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `checkbox/feedback/press_squish` | nuevo / progress | press | 100 | t, scale | Press del checkbox: la caja se comprime al 88% mientras el dedo/ratón está abajo. | `checkbox` rol `press` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `checkbox/state/check` | histórico / progress | estado | 190 | t, scale | The tick lands: it fades in while growing past its size and settles back. Two channels because opacity and scale are different amounts of the same motion. | `checkbox` rol `state` (consumido por el componente vía `anim().step`) | [Stripe payment success page patterns](https://stripe.com/resources/more/payment-successful-pages) |

### code_editor (4)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `code_editor/enter/editor_reveal` | nuevo / direct | entrada | 240 | t, opacity, scale, offset_y | Entrada del editor: fundido con 6 px de descenso y escala 99% -> 100% al abrir el documento. | `code_editor` rol `enter` (auto, cableado por el registro) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `code_editor/loop/caret_pulse` | nuevo / direct | loop | 1200 | t, opacity | Pulso lumínico del caret del editor (55% -> 100% -> 55%) adjuntado a la barra del cursor. | `code_editor` rol `caret_loop` (consumido por el componente/host vía `components().animation`) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `code_editor/state/caret` | histórico / progress | estado | 80 | t | Caret travel between columns. The component feeds it an absolute x so the clip only decides how fast and with which curve the bar reaches the new column; deleting a character slides left instead of snapping. | `code_editor` rol `caret` (consumido por el componente/host vía `components().animation`) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `code_editor/state/caret_line` | histórico / progress | estado | 80 | t | Caret travel between rows. The component feeds it the absolute document y of the caret; changing a line with arrows, Home/End or a click eases the bar to the destination row instead of snapping. Independent from code_editor/state/caret (the column travel). | `code_editor` rol `caret_line` (consumido por el componente/host vía `components().animation`) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |

### colorpicker (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `colorpicker/click/swatch_pop` | nuevo / direct | click | 240 | t, scale, opacity | Rebote del selector al elegir un color: pulso de escala 103% como confirmación de selección. | `colorpicker` rol `click` (auto, cableado por el registro) | [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life) |
| `colorpicker/enter/palette_pop` | nuevo / direct | entrada | 240 | t, opacity, scale | Aparición del selector de color: pop de escala 95% -> 100% con out_back. | `colorpicker` rol `enter` (auto, cableado por el registro) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |

### containers (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `containers/enter/panel_reveal` | nuevo / direct | entrada | 280 | t, opacity, offset_y | Revelado de panel contenedor: asciende 10 px con fundido al montarse. | `containers` rol `enter` (auto, cableado por el registro) | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `containers/feedback/hover_lift` | nuevo / progress | hover | 160 | t, offset_y, scale | Hover de tarjeta/panel: elevación de 2 px y escala 100.5% solo-paint. | `containers` rol `hover` (auto, cableado por el registro) | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |

### contextmenu (3)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `contextmenu/enter/panel_pop` | nuevo / direct | entrada | 220 | t, opacity, scale, offset_y | Apertura del menú contextual: pop desde 94% de escala anclado a su esquina superior. | `contextmenu` rol `enter` (auto, cableado por el registro) | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `contextmenu/feedback/hover_lift` | nuevo / progress | hover | 140 | t, offset_y, scale | Hover del panel de menú: elevación de 1 px y escala 100.6% del conjunto. | `contextmenu` rol `hover` (auto, cableado por el registro) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |
| `contextmenu/feedback/press_soft` | nuevo / progress | press | 100 | t, scale | Press del menú: compresión al 98.5% al seleccionar una acción. | `contextmenu` rol `press` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### dragdrop (3)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `dragdrop/click/snap_bounce` | nuevo / direct | click | 280 | t, scale, offset_y, opacity | Rebote al soltar un elemento: absorbe el impacto encogiendo a 94%, rebota a 102% y asienta. | `dragdrop` rol `click` (auto, cableado por el registro) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `dragdrop/feedback/hover_target` | nuevo / progress | hover | 150 | t, scale, offset_y | Hover de zona de drop: crece al 101.5% y se eleva 2 px para invitar a soltar. | `dragdrop` rol `hover` (auto, cableado por el registro) | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |
| `dragdrop/loop/drop_breathe` | nuevo / direct | loop | 1400 | t, scale | Respiración de la zona de drop (escala 100% -> 101.5% -> 100%) para señalar que acepta arrastres. | `dragdrop` rol `loop` (auto, cableado por el registro) | [Motion: Skeleton shimmer example](https://motion.dev/examples/react-skeleton-shimmer) |

### dynamicimage (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `dynamicimage/enter/fade_scale` | nuevo / direct | entrada | 240 | t, opacity, scale | Entrada de la textura dinámica: fundido y escala 96% -> 100% al montar el frame. | `dynamicimage` rol `enter` (auto, cableado por el registro) | [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign) |
| `dynamicimage/loop/live_breathe` | nuevo / direct | loop | 2000 | t, scale | Respiración de una textura viva (escala 100% -> 101.2% -> 100%) que no reflowea ni reconstruye. | `dynamicimage` rol `loop` (auto, cableado por el registro) | [Motion: Skeleton shimmer example](https://motion.dev/examples/react-skeleton-shimmer) |

### effects (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `effects/enter/glass_reveal` | nuevo / direct | entrada | 300 | t, opacity, scale | Entrada de una superficie con efecto (glass/blur): crece de 95% a 100% con fundido. | `effects` rol `enter` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `effects/loop/glass_breathe` | nuevo / direct | loop | 2400 | t, scale | Respiración de la superficie de cristal (escala 100% -> 101.5% -> 100%) a 30 Hz. | `effects` rol `loop` (auto, cableado por el registro) | [Arc UI glass tab bar](http://uiarc.dev/components/glass-tabbar) |

### gifviewer (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `gifviewer/enter/reveal` | nuevo / direct | entrada | 280 | t, opacity, scale | Revelado del GIF: aparece desde 92% de escala con fundido al cargar el medio. | `gifviewer` rol `enter` (auto, cableado por el registro) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `gifviewer/feedback/hover_zoom` | nuevo / progress | hover | 180 | t, scale | Hover del GIF: pequeño zoom con rebote al 102.5% para invitar a reproducir/ampliar. | `gifviewer` rol `hover` (auto, cableado por el registro) | [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui) |

### icon (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `icon/feedback/hover_pop` | nuevo / progress | hover | 180 | t, scale | Hover del icono: crece al 116% con out_back, microinteracción de herramientas y menús. | `icon` rol `hover` (auto, cableado por el registro) | [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui) |
| `icon/feedback/press_tap` | nuevo / progress | press | 100 | t, scale | Press del icono: se encoge al 84% como un botón de escritorio de macOS. | `icon` rol `press` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### imagecontainer (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `imagecontainer/feedback/hover_zoom` | nuevo / progress | hover | 220 | t, scale | Zoom de imagen al hover: escala 104% con out_cubic, sin mover el layout. | `imagecontainer` rol `hover` (auto, cableado por el registro) | [Vercel Web Interface Guidelines](https://vercel.com/design/guidelines) |
| `imagecontainer/loop/ken_burns` | nuevo / direct | loop | 6000 | t, scale, offset_x | Ken Burns lento en loop: zoom 100% -> 106% y deriva horizontal de 2 px a 30 Hz. | `imagecontainer` rol `loop` (auto, cableado por el registro) | [Arc UI glass tab bar](http://uiarc.dev/components/glass-tabbar) |

### input (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `input/enter/slide_in` | nuevo / direct | entrada | 240 | t, opacity, offset_x, scale | Entrada del campo de texto deslizando 10 px desde la izquierda con fundido. | `input` rol `enter` (auto, cableado por el registro) | [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign) |
| `input/feedback/hover_lift` | nuevo / progress | hover | 150 | t, offset_y, scale | Hover del input: elevación de 1 px y escala 100.4% para destacar el campo activo. | `input` rol `hover` (auto, cableado por el registro) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |

### markdown (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `markdown/enter/document_reveal` | nuevo / direct | entrada | 300 | t, opacity, offset_y | Revelado del documento markdown: 12 px de ascenso suave con fundido al renderizar. | `markdown` rol `enter` (auto, cableado por el registro) | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |
| `markdown/feedback/hover_lift` | nuevo / progress | hover | 150 | t, offset_y, scale | Hover del bloque markdown: elevación de 1 px y escala 100.2% muy sutil. | `markdown` rol `hover` (auto, cableado por el registro) | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |

### multilineinput (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `multilineinput/enter/grow_in` | nuevo / direct | entrada | 240 | t, opacity, scale, offset_y | Entrada del textarea creciendo desde 97% de escala y 4 px abajo, como un compositor que se despliega. | `multilineinput` rol `enter` (auto, cableado por el registro) | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |
| `multilineinput/feedback/hover_lift` | nuevo / progress | hover | 150 | t, offset_y, scale | Hover del área multilínea: elevación sutil de 1 px sin alterar el área de edición. | `multilineinput` rol `hover` (auto, cableado por el registro) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |

### overlay (3)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `overlay/enter/scale_fade` | nuevo / direct | entrada | 240 | t, opacity, scale, offset_y | Aparición de overlay/modal: escala 93% -> 100% con 8 px de ascenso y fundido. | `overlay` rol `enter` (auto, cableado por el registro) | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `overlay/exit/dismiss` | nuevo / direct | salida | 180 | t, opacity, scale, offset_y | Salida de overlay/modal: se encoge al 95%, baja 6 px y se desvanece (disparada por el host al cerrar). | `overlay` rol `exit` (consumido por el componente/host vía `components().animation`) | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |
| `overlay/feedback/hover_lift` | nuevo / progress | hover | 160 | t, offset_y, scale | Hover del overlay: elevación de 2 px y escala 100.8% para indicar superficie flotante. | `overlay` rol `hover` (auto, cableado por el registro) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |

### resize (5)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `resize/enter/handle_in` | nuevo / direct | entrada | 180 | t, scale, opacity | Entrada del handle de resize: aparece creciendo de 96% a 100% de escala. | `resize` rol `enter` (auto, cableado por el registro) | [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown) |
| `resize/feedback/hover` | histórico / progress | hover | 140 | t, scale, opacity | Hover feedback for 3-dot resize handles: dots fade in. | `resize` rol `hover_dots` (consumido por el componente/host vía `components().animation`) | [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown) |
| `resize/feedback/press` | histórico / progress | press | 140 | t, scale, opacity | Press feedback for 3-dot resize handles: dots collapse and fade out. | `resize` rol `press_dot` (consumido por el componente/host vía `components().animation`) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `resize/feedback/press-capsule` | histórico / progress | press | 140 | t, scale, opacity | Press feedback for 3-dot resize handles: capsule grows and fades in. | `resize` rol `press_capsule` (consumido por el componente/host vía `components().animation`) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `resize/loop/handle_breathe` | nuevo / direct | loop | 1600 | t, opacity | Latido de opacidad del handle de resize (55% -> 100% -> 55%) para indicar que es arrastrable. | `resize` rol `loop` (auto, cableado por el registro) | [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown) |

### scroll (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `scroll/enter/viewport_reveal` | nuevo / direct | entrada | 260 | t, opacity, offset_y | Entrada del viewport con scroll: fundido y ascenso de 8 px conservando el offset guardado. | `scroll` rol `enter` (auto, cableado por el registro) | [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign) |
| `scroll/feedback/hover_lift` | nuevo / progress | hover | 150 | t, offset_y, scale | Hover del contenedor scrollable: elevación de 1 px y escala 100.3%. | `scroll` rol `hover` (auto, cableado por el registro) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |

### select (3)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `select/enter/menu_drop` | nuevo / direct | entrada | 220 | t, opacity, offset_y, scale | Despliegue del panel del select: cae 8 px desde el trigger y recupera su escala con out_back. | `select` rol `menu_drop` (consumido por el componente/host vía `components().animation`) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |
| `select/feedback/hover_lift` | nuevo / progress | hover | 160 | t, offset_y, scale | Hover del trigger de select: elevación de 1.5 px y escala 100.4%. | `select` rol `hover` (auto, cableado por el registro) | [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign) |
| `select/feedback/press_sink` | nuevo / progress | press | 110 | t, scale, offset_y | Press del select: hundimiento mínimo (98.8%) para confirmar el clic antes de abrir. | `select` rol `press` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### shapes (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `shapes/enter/grow_in` | nuevo / direct | entrada | 320 | t, opacity, scale | Entrada de formas geométricas: brotan desde 50% de escala con rebote y fundido. | `shapes` rol `enter` (auto, cableado por el registro) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `shapes/feedback/hover_pop` | nuevo / progress | hover | 160 | t, scale | Hover de forma decorativa: escala 110% con out_back manteniendo el punto de anclaje. | `shapes` rol `hover` (auto, cableado por el registro) | [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life) |

### slider (3)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `slider/feedback/thumb_hover` | nuevo / progress | hover | 140 | t, scale | Hover del thumb del slider: crece al 116% con out_back para señalar que es agarrable. | `slider` rol `hover_thumb` (consumido por el componente/host vía `components().animation`) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `slider/feedback/thumb_press` | nuevo / progress | press | 100 | t, scale | Press del thumb: se encoge al 88% mientras se arrastra el valor. | `slider` rol `press_thumb` (consumido por el componente/host vía `components().animation`) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `slider/state/thumb_glide` | nuevo / progress | estado | 110 | t | Deslizamiento del thumb entre el valor anterior y el nuevo (drag o cambio de estado), interpolando la fracción 0..1. | `slider` rol `state` (consumido por el componente vía `anim().step`) | [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown) |

### switch (3)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `switch/feedback/hover_halo` | nuevo / progress | hover | 160 | t, scale | Hover del switch: halo de escala 103% alrededor del track sin mover el thumb. | `switch` rol `hover` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `switch/feedback/press_squish` | nuevo / progress | press | 100 | t, scale | Press del switch: el track se comprime al 94% antes de completar el toggle. | `switch` rol `press` (auto, cableado por el registro) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `switch/state/thumb` | histórico / progress | estado | 170 | t | Thumb travel. The component turns this curve into a distance in its own geometry, so the same clip works at any switch size. | `switch` rol `state` (consumido por el componente vía `anim().step`) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |

### terminal (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `terminal/enter/boot_fade` | nuevo / direct | entrada | 320 | t, opacity, offset_y | Arranque del terminal: fundido con 6 px de descenso al montar la sesión. | `terminal` rol `enter` (auto, cableado por el registro) | [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui) |
| `terminal/loop/cursor_glow` | nuevo / direct | loop | 1600 | t, scale | Latido muy leve del bloque de terminal (escala 100% -> 100.3%) como eco del cursor activo. | `terminal` rol `loop` (auto, cableado por el registro) | [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui) |

### text (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `text/enter/fade_rise` | nuevo / direct | entrada | 300 | t, opacity, offset_y | Entrada de texto: fundido con 6 px de ascenso para títulos y mensajes nuevos. | `text` rol `enter` (auto, cableado por el registro) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `text/loop/soft_breathe` | nuevo / direct | loop | 2400 | t, offset_y | Flotación vertical muy leve del texto (0 -> -2 px -> 0) en loop para estados de espera. | `text` rol `loop` (auto, cableado por el registro) | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |

### titlebar (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `titlebar/enter/bar_slide` | nuevo / direct | entrada | 280 | t, opacity, offset_y | Entrada de la barra de título: se desliza 8 px desde arriba con fundido al abrir la ventana. | `titlebar` rol `enter` (auto, cableado por el registro) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `titlebar/feedback/btn_hover` | nuevo / progress | hover | 120 | t, scale | Hover de los botones de ventana (minimizar/maximizar/cerrar): escala 106% paint-only. | `titlebar` rol `btn_hover` (consumido por el componente/host vía `components().animation`) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### tooltip (2)

| Id | Tipo | Trigger | ms | Canales | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `tooltip/enter/rise_fade` | nuevo / direct | entrada | 170 | t, opacity, offset_y, scale | Aparición del tooltip: asciende 6 px desde el ancla con fundido y escala 97% -> 100%. | `tooltip` rol `enter` (auto, cableado por el registro) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |
| `tooltip/exit/fade_down` | nuevo / direct | salida | 140 | t, opacity, offset_y | Salida del tooltip: se desvanece bajando 4 px hacia su ancla. | `tooltip` rol `exit` (consumido por el componente/host vía `components().animation`) | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |

### shiny_text (1)

| Id | Tipo | Trigger | ms | Canales / propiedades | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `shiny_text/loop/shine` | CSS v2 / normal | loop | 2400 | background-image | Barrido de brillo sobre texto con degradado animado de 4 paradas; el renderer rellena los glifos con el gradiente. | Rol `loop` del componente `shiny_text` (wiring automático) o `play_css`; también `Element::text_gradient()` + `background-image`. | [React Bits ShinyText](https://reactbits.dev/text-animations/shiny-text) — MIT + Commons Clause v1.0, (c) 2026 David Haz |

## Clips CSS v2 (schema 2)

Los 37 clips de `animations/global/css/` usan el esquema CSS v2
(`"schema": 2`, `keyframes` + `animation`) y se muestran en la galería sobre
componentes reales; demuestran `cubic-bezier()` personalizada, `steps()`,
`linear()`, delay, `fill both/backwards/forwards`, `direction`
reverse/alternate, `iteration_count: infinite`, `play_state: paused`,
composición `add`/`accumulate`, listas de transform (`translate`, `scale`,
`rotate`, `skew`), colores, `border-radius`, `box-shadow`, `backdrop-filter`
y keyframes con múltiples selectores. `rotate`/`skew` quedan como estado
muestreado (`Style::anim_rotate_deg`, `anim_skew_*_deg`) porque el renderer es
axis-aligned; translate/scale/opacidad/color/radio/sombra/blur se pintan.

Evidencia visual en `examples/anim_gallery/screenshots/`: `19_css_global_top.png`
(global con las tarjetas CSS), `20_css_global_phases.png` y
`21_css_global_alt_phase.png` (el mismo clip `global/css/color_sweep` en dos
fases opuestas: fondo oscuro con radio pequeño y fondo claro con radio grande).

| Id | Tipo | Trigger | ms | Propiedades CSS | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `global/css/fade_in_up` | CSS v2 / normal | entrada | 560 | opacity, transform | Entrada CSS con cubic-bezier personalizada, retardo y fill both: fundido con translateY y scale. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN CSS animations](https://developer.mozilla.org/docs/Web/CSS/CSS_animations) |
| `global/css/bounce_in` | CSS v2 / normal | entrada | 720 | opacity, transform | Entrada con rebote elástico en seis keyframes porcentuales que escalan y aterrizan. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [Animate.css](https://animate.style/) |
| `global/css/shake_x` | CSS v2 / normal | click | 520 | transform | Sacudida horizontal de error con selectores múltiples (10%/30%/50%/70%/90% y 20%/40%/60%/80%). | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [CSS Easing Functions Level 1](https://drafts.csswg.org/css-easing-1/) |
| `global/css/pulse_soft` | CSS v2 / alternate | loop | 1400 | transform | Pulso continuo de escala con ease-in-out, iteraciones infinitas y dirección alternate. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN CSS animations](https://developer.mozilla.org/docs/Web/CSS/CSS_animations) |
| `global/css/spin_scale` | CSS v2 / normal | loop | 2400 | opacity, transform | Giro infinito lineal con rotate() en estado y scale/opacity pintados; la rotación es canal de estado en BamboUI. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN CSS transforms](https://developer.mozilla.org/docs/Web/CSS/transform) |
| `global/css/skeleton_steps` | CSS v2 / normal | loop | 1200 | background-color | Barrido de grises por escalones con steps(4, jump-none) para esqueletos de carga. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [Motion: Skeleton shimmer](https://motion.dev/examples/react-skeleton-shimmer) |
| `global/css/ripple_expand` | CSS v2 / normal | click | 620 | opacity, border-radius, box-shadow, transform | Onda de click que expande radio, sombra y escala desvaneciéndose con cubic-bezier. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `global/css/linear_swing` | CSS v2 / normal | entrada | 640 | opacity, transform | Entrada con timing linear() de cuatro paradas y retardo corto; interpola translate y scale. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [CSS Easing Functions Level 1](https://drafts.csswg.org/css-easing-1/) |
| `global/css/paused_badge` | CSS v2 / normal | hover | 800 | opacity, background-color, border-radius | Muestra el primer keyframe congelado: play_state paused con fill both, color y radio. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [Web Animations](https://www.w3.org/TR/web-animations-1/) |
| `global/css/alternate_breathe` | CSS v2 / alternate | loop | 1100 | opacity, border-radius, box-shadow | Respiración infinita en dirección alternate que anima opacidad, radio y sombra. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN CSS animations](https://developer.mozilla.org/docs/Web/CSS/CSS_animations) |
| `global/css/additive_lift` | CSS v2 / normal | hover | 240 | transform | Levantamiento aditivo (composition add): suma translate y multiplica scale sobre el estilo base. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [Web Animations](https://www.w3.org/TR/web-animations-1/) |
| `global/css/accumulate_ring` | CSS v2 / normal | click | 420 | transform | Pulso acumulativo (composition accumulate) que compone scale y rotate sobre el estado subyacente. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [Web Animations](https://www.w3.org/TR/web-animations-1/) |
| `global/css/reverse_outro` | CSS v2 / reverse | click | 520 | opacity, transform | Salida invertida con direction reverse y fill forwards: empieza visible y se desvanece al pulsar. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN CSS animations](https://developer.mozilla.org/docs/Web/CSS/CSS_animations) |
| `global/css/delay_backwards_pop` | CSS v2 / normal | click | 360 | opacity, transform | Retardo con fill backwards que retiene el keyframe inicial y luego estalla con cubic-bezier con overshoot. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [CSS Easing Functions Level 1](https://drafts.csswg.org/css-easing-1/) |
| `global/css/color_sweep` | CSS v2 / alternate | loop | 1800 | background-color, border-color, border-radius, color | Barrido de color de fondo, borde y texto con radio por esquinas y dirección alternate. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN CSS transitions](https://developer.mozilla.org/docs/Web/CSS/CSS_transitions) |
| `global/css/blur_focus` | CSS v2 / normal | hover | 320 | opacity, backdrop-filter, transform | Enfoque con backdrop-filter blur(), escala y opacidad; el desenfoque usa el pase de backdrop del renderer. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN backdrop-filter](https://developer.mozilla.org/docs/Web/CSS/backdrop-filter) |
| `global/css/skew_slide` | CSS v2 / normal | loop | 1600 | transform | Deslizamiento oscilante con translateX, skewX y scale; skew queda como estado y translate/scale se pintan. | Clip global schema 2: se reproduce con `play_css`, `Motion.hpp` o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN CSS transforms](https://developer.mozilla.org/docs/Web/CSS/transform) |

| `shiny_text/loop/shine` | CSS v2 / normal | loop | 2400 | background-image | Barrido de brillo sobre texto con gradiente lineal de 4 paradas; relleno de glifos con `Style::text_gradient`. | Rol `loop` del componente `shiny_text` (wiring automático) o `play_css`. | [React Bits ShinyText](https://reactbits.dev/text-animations/shiny-text) — MIT + Commons Clause |

Evidencia visual de la fase 2 en `examples/anim_gallery/screenshots/`:
`23_css_phase2_filters_gradients_layout.png` (gradientes radial/lineal, filtros y layout flex/font/gap), `24_css_phase2_layout_auto_clip.png` (auto height/width, backdrop-filter, clip-path inset/polygon), `25_css_phase2_3d_views.png` (scroll/view timelines, skew, 3D flip/tilt) y `26_css_phase2_layout_width.png` (width animado con relayout incremental).

## Ver también

- [Animaciones](animations.md) — formato, runtime, easings, canales y hot reload.
- [Animaciones y transiciones CSS](css-animations.md) — paridad CSS, timing functions, esquema v2, composición, transiciones y convertidor.
- [Referencia de manifiestos](../reference/manifests.md) — cada campo del clip y del componente.
- [Componentes](../components/README.md) — páginas por componente con sus roles enlazados.

### Fase 2: layout, timelines, 3D, filtros, clip-path y gradientes

Los 20 clips nuevos de fase 2 demuestran los canales de layout con relayout incremental, height/width auto con interpolate_size, timelines de scroll/view, transform 3D con perspectiva, cadenas de filtros, backdrop-filter, clip-path y gradientes animados.

| Id | Tipo | Trigger | ms | Propiedades CSS | Qué hace | Cómo se reproduce | Inspiración |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `global/css/layout_width_expand` | CSS v2 / alternate | loop | 1600 | width | Ancho animado de 64px a 148px con easing suave: demuestra el canal de layout width con relayout incremental. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN width](https://developer.mozilla.org/docs/Web/CSS/width) |
| `global/css/layout_height_tall` | CSS v2 / alternate | loop | 1400 | height | Altura animada de 24px a 76px: el nodo crece y sus hijos se recolocan sin re-medir hermanos. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN height](https://developer.mozilla.org/docs/Web/CSS/height) |
| `global/css/layout_pad_grow` | CSS v2 / alternate | loop | 1500 | padding | Padding animado de 4px a 18px: el contenido se desplaza dentro de la caja sin cambiar el tamaño exterior. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN padding](https://developer.mozilla.org/docs/Web/CSS/padding) |
| `global/css/layout_gap_spread` | CSS v2 / alternate | loop | 1500 | gap | Gap animado de 2px a 20px entre elementos flex: la separación se recalcula por frame. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN gap](https://developer.mozilla.org/docs/Web/CSS/gap) |
| `global/css/layout_inset_slide` | CSS v2 / alternate | loop | 1300 | left | Inset left de 0px a 26px sobre posición relativa: desplazamiento de layout real, no transform. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN inset](https://developer.mozilla.org/docs/Web/CSS/inset) |
| `global/css/layout_flex_basis` | CSS v2 / alternate | loop | 1600 | flex-basis | Flex-basis animado de 24px a 100px en una fila fija: el reparto flex se recalcula en el padre. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN flex-basis](https://developer.mozilla.org/docs/Web/CSS/flex-basis) |
| `global/css/layout_font_bump` | CSS v2 / alternate | loop | 1400 | font-size | Font-size animado de 10px a 20px: el texto se re-mide y la altura intrínseca cambia. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN font-size](https://developer.mozilla.org/docs/Web/CSS/font-size) |
| `global/css/auto_height_card` | CSS v2 / alternate | loop | 1500 | height | Altura auto a 132px con interpolate-size allow-keywords: mide el intrínseco y interpola px a px. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [CSS interpolate-size](https://developer.mozilla.org/docs/Web/CSS/interpolate-size) |
| `global/css/auto_width_chip` | CSS v2 / alternate | loop | 1500 | width | Ancho auto a 164px con interpolate-size: el chip crece desde su tamaño intrínseco. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [CSS interpolate-size](https://developer.mozilla.org/docs/Web/CSS/interpolate-size) |
| `global/css/scroll_progress_fade` | CSS v2 / normal | manual | 1000 | opacity, transform | Timeline scroll(nearest block): la opacidad y el desplazamiento siguen el offset de scroll con animation-range entry/exit. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [CSS scroll-driven animations](https://developer.mozilla.org/docs/Web/CSS/CSS_scroll-driven_animations) |
| `global/css/view_reveal_rise` | CSS v2 / normal | manual | 1000 | opacity, transform | Timeline view(block): el elemento aparece al entrar en el viewport de scroll y se desvanece al salir. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [CSS view timeline](https://developer.mozilla.org/docs/Web/CSS/animation-timeline/view) |
| `global/css/transform_3d_flip` | CSS v2 / normal | loop | 2400 | transform | Giro 3D con perspective(700px) y rotateY: el renderer proyecta las esquinas del quad en perspectiva. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN transform perspective](https://developer.mozilla.org/docs/Web/CSS/transform-function/perspective) |
| `global/css/transform_3d_tilt` | CSS v2 / alternate | loop | 2000 | transform | Inclinación 3D con rotateX, rotateY, translateZ y scale3d; el padre aplica perspective. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN rotateY](https://developer.mozilla.org/docs/Web/CSS/transform-function/rotateY) |
| `global/css/filter_grade_cycle` | CSS v2 / alternate | loop | 2200 | filter | Cadena de filtros de color animada: brightness, contrast, saturate y hue-rotate sobre el contenido. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN filter](https://developer.mozilla.org/docs/Web/CSS/filter) |
| `global/css/filter_content_blur` | CSS v2 / alternate | loop | 1800 | filter, opacity | Blur de contenido y grayscale animables: blur(0px) a blur(4px) con grayscale(0.8). | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN filter blur](https://developer.mozilla.org/docs/Web/CSS/filter-function/blur) |
| `global/css/backdrop_filter_panel` | CSS v2 / alternate | loop | 1800 | backdrop-filter, transform | Backdrop-filter animable con cadena blur, brightness y saturate sobre un panel translúcido. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN backdrop-filter](https://developer.mozilla.org/docs/Web/CSS/backdrop-filter) |
| `global/css/clip_circle_reveal` | CSS v2 / alternate | loop | 1600 | clip-path | Clip-path inset interpolable: revela la tarjeta desde un inset hasta el rectángulo redondeado. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN clip-path](https://developer.mozilla.org/docs/Web/CSS/clip-path) |
| `global/css/clip_polygon_morph` | CSS v2 / alternate | loop | 1800 | clip-path | Clip-path polygon animable entre dos triángulos: máscara SDF evaluada en el shader de rects. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN clip-path polygon](https://developer.mozilla.org/docs/Web/CSS/basic-shape/polygon) |
| `global/css/gradient_rotate_flow` | CSS v2 / alternate | loop | 2000 | background-image | Gradiente lineal animado: ángulo y colores de paradas interpolan por frame en el shader de rects. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN linear-gradient](https://developer.mozilla.org/docs/Web/CSS/gradient/linear-gradient) |
| `global/css/gradient_radial_pulse` | CSS v2 / alternate | loop | 2000 | background-image | Gradiente radial básico con paradas de color animadas. | Clip global schema 2: se reproduce con play_css, Motion.hpp o desde la galería; enlazable por manifiesto como cualquier clip. | [MDN radial-gradient](https://developer.mozilla.org/docs/Web/CSS/gradient/radial-gradient) |
