---
title: "Animation catalog"
group: guides
order: 105
summary: "Complete catalog of the 116 BamboUI clips (13 historical, 66 new, and 37 schema 2 CSS clips): id, scope, trigger, properties, what it does, how it plays, and inspiration with links."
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

> 🌐 [Leer en español](../../es/guides/animations-catalog.md)

# Animation catalog

This catalog is generated from the JSON files in `animations/` and the links in
`components/*/data/component.json`. Each clip is pure data: the runtime does not
know any by name. The [`examples/anim_gallery/`](../../../examples/anim_gallery/)
app shows every clip (id, description, trigger, duration, channels, and
inspiration come from the JSON itself) **on the real component of its scope**:
`button`, `checkbox`, `switch`, `slider`, `input`, `multilineinput`, `text`,
`select`, `contextmenu`, `overlay`, `tooltip`, `code_editor`, `terminal`,
`scroll`, `markdown`, `effects`, `containers`, `colorpicker`, `dragdrop`,
`dynamicimage`, `gifviewer`, `imagecontainer`, `icon`, `shapes`, `resize`,
`titlebar`, and `base` are instantiated with the registry or its typed API and
sample props; for `global`, representative real components are used (button,
containers, shapes, text). The JSON clip animates that real component
(wrapper with `Motion.hpp` for hover/press/click/loop/entrance, real state in
checkbox/switch/slider, real caret in code_editor, or directed geometry for
`exit`) with "Play", auto-play, and scope tabs in a scrollable
row; the gallery dresses everything in a local monochrome theme (black and
grays) and uniform-height cards. The test `tests/anim_test.cpp`
checks that each clip exists, parses, is referenced by its
component, and plays deterministically.

```bash
cmake --build build -j2 --target bamboo_anim_gallery_example bamboo_anim_tests
./build/bamboo_anim_gallery_example   # galería interactiva
ctest --test-dir build --output-on-failure -R anim
```

- **Total:** 116 clips (13 historical + 66 new + 37 schema 2 CSS clips under `global/css/`). The `shiny_text` sweep no longer uses a CSS clip: its 14-stop gradient is animated in JS/C++ like the original component.
- **Triggers:** hover, press, click, toggle, loop, enter, exit, state, and manual.
- **v1 playback modes:** *progress* (default: `t` is the curve and
  `offset_x/offset_y/scale` are final values multiplied by progress) and
  *direct* (`"direct": true`: channels are published absolute over phase,
  for entrances, exits, loops, and click pulses).
- **CSS v2 clips (`"schema": 2`):** keyframes with CSS selectors (`from`, `to`,
  percentages, and multiple lists), `animation` object or shorthand, CSS timing
  functions (`cubic-bezier()`, `steps()`, `linear()`, keywords), delay,
  fill, direction, infinite iterations, pause, composition, and
  `transform`/`opacity`/color/radius/shadow/blur properties. See
  [CSS animations and transitions](css-animations.md) and the
  [CSS clips v2](#css-clips-v2-schema-2) section at the end.
- **v1 easing vocabulary:** `linear`, `in/out/in_out_quad`, `in/out/in_out_cubic`,
  `in/out/in_out_quart`, `in/out/in_out_quint`, `in/out/in_out_sine`,
  `in/out/in_out_expo`, `in/out/in_out_circ`, `in/out/in_out_back`,
  `in/out/in_out_elastic`, `in/out/in_out_bounce`, `spring_soft`, `spring_snappy`.
  v2 CSS clips also accept CSS Easing Functions Level 1 functions.

## Inspiration sources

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

## Summary by scope

| Scope | Clips | New | Triggers |
| --- | --- | --- | --- |
| `global` | 30 | 24 | click, enter, hover, loop |
| `base` | 1 | 1 | enter |
| `button` | 3 | 3 | click, hover, press |
| `checkbox` | 3 | 2 | state, hover, press |
| `code_editor` | 4 | 2 | enter, state, loop |
| `colorpicker` | 2 | 2 | click, enter |
| `containers` | 2 | 2 | enter, hover |
| `contextmenu` | 3 | 3 | enter, hover, press |
| `dragdrop` | 3 | 3 | click, hover, loop |
| `dynamicimage` | 2 | 2 | enter, loop |
| `effects` | 2 | 2 | enter, loop |
| `gifviewer` | 2 | 2 | enter, hover |
| `icon` | 2 | 2 | hover, press |
| `imagecontainer` | 2 | 2 | hover, loop |
| `input` | 2 | 2 | enter, hover |
| `markdown` | 2 | 2 | enter, hover |
| `multilineinput` | 2 | 2 | enter, hover |
| `overlay` | 3 | 3 | enter, hover, exit |
| `resize` | 5 | 2 | enter, hover, loop, press |
| `scroll` | 2 | 2 | enter, hover |
| `select` | 3 | 3 | enter, hover, press |
| `shapes` | 2 | 2 | enter, hover |
| `slider` | 3 | 3 | state, hover, press |
| `switch` | 3 | 2 | state, hover, press |
| `terminal` | 2 | 2 | enter, loop |
| `text` | 2 | 2 | enter, loop |
| `titlebar` | 2 | 2 | enter, hover |
| `tooltip` | 2 | 2 | enter, exit |

## Complete catalog by scope

### global (13)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `global/click/tap_pop` | new / direct | click | 210 | t, scale, opacity | Touch emphasis pop on click (scale 1.08 and back); immediate feedback for buttons and icons. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life) |
| `global/enter/fade_up` | new / direct | enter | 260 | t, opacity, offset_y, scale | Generic entrance: fade with 10 px vertical slide; meant for overlays and panels. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `global/enter/pop_in` | new / direct | enter | 280 | t, opacity, scale, offset_y | Entrance with elastic bounce (spring/out_back) from 86% scale; for popovers and dialogs. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `global/enter/stagger_up` | new / direct | enter | 320 | t, opacity, offset_y, scale | Short entrance for list items; combine with phase_offset for a staggered cascade. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Chrome: stagger with sibling-index()](https://developer.chrome.com/docs/modern-web-guidance/guides/ui-behaviors/dynamic-sibling-animations) |
| `global/feedback/hover` | historical / progress | hover | 1 | t | Enter and leave of any hover style. Near-instant. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `global/feedback/lift` | historical / progress | hover | 180 | t, offset_y, scale | Paint-only lift for any element. t is the curve; offset_y and scale are the final transform, so the same clip raises on enter and lowers on leave. Trigger it from hover, click or code. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |
| `global/feedback/shake` | new / direct | click | 380 | t, offset_x, opacity | Horizontal validation shake on error: damped oscillation returning exactly to rest. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Motion and micro-interaction patterns](https://dennypratama.com/blog/motion-micro-interaction-patterns-production-ui-ux) |
| `global/lab/drift` | historical / progress | loop | 9000 | t, offset_x, offset_y | Paint-only looping orbit for the Effects Lab background blobs. Constant t=1 so motion multiplies channels directly; the core applies offset_x/offset_y without rebuilding or laying out the tree. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Vercel Web Interface Guidelines](https://vercel.com/design/guidelines) |
| `global/lab/drift_small` | historical / progress | loop | 6000 | t, offset_x, offset_y | Paint-only looping orbit for the Effects Lab small background shapes (smaller amplitude). | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Vercel Web Interface Guidelines](https://vercel.com/design/guidelines) |
| `global/loop/breathe` | new / direct | loop | 2400 | t, opacity | Slow opacity breathing for spotlights and live states; paint-only loop at 30 Hz. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |
| `global/state/thinking` | historical / progress | loop | 1800 | t, opacity | Paint-only Thinking label pulse: 1.8s ease-in-out opacity 0.55 -> 1 -> 0.55, matching Boreal's label-pulse animation. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `global/state/thinking_dots` | historical / progress | loop | — | t, opacity | Paint-only Thinking lattice wave: t is the cell pulse curve (rest 0.20 to 1.0) and opacity maps t linearly across 0.20..1.0, matching Boreal's diagonal 1.7s wave with per-cell phase offsets. | Global utility clip: plays with `ui.anim().play/hold/motion` or from the gallery. | [Moonb: UI animation 12 real examples](https://www.moonb.io/blog/ui-animation) |
| `global/transition/hover_soft` | new / progress | hover | 140 | t | Hover style interpolation (color, border, opacity) frame by frame via hover_mix; opt-in with hover_transition(). | `button` role `hover_transition` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### base (1)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `base/enter/surface_fade` | new / direct | enter | 260 | t, opacity | Gentle appearance of the app root surface when mounting the first window. | `base` role `enter` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### button (3)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `button/click/tap_pop` | new / direct | click | 210 | t, scale, offset_y, opacity | Confirmation pop after click: small scale bounce with 1 px elevation. | `button` role `click` (auto, wired by the registry) | [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life) |
| `button/feedback/hover_nudge` | new / progress | hover | 160 | t, offset_x | Hover with 3 px horizontal shift: the button follows the action direction (Stripe arrow pattern). | `button` role `hover` (auto, wired by the registry) | [Stripe hover arrow button effects](https://www.aicssanimations.com/guides/button-hover-effect-examples) |
| `button/feedback/press_compress` | new / progress | press | 110 | t, scale, offset_y | Press compression: 95% scale and 1.5 px sink, released on release. | `button` role `press` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### checkbox (3)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `checkbox/feedback/hover_pop` | new / progress | hover | 140 | t, scale | Checkbox hover: the box grows to 108% with out_back curve to invite clicking. | `checkbox` role `hover` (auto, wired by the registry) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `checkbox/feedback/press_squish` | new / progress | press | 100 | t, scale | Checkbox press: the box compresses to 88% while the finger/mouse is down. | `checkbox` role `press` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `checkbox/state/check` | historical / progress | state | 190 | t, scale | The tick lands: it fades in while growing past its size and settles back. Two channels because opacity and scale are different amounts of the same motion. | `checkbox` role `state` (consumed by the component via `anim().step`) | [Stripe payment success page patterns](https://stripe.com/resources/more/payment-successful-pages) |

### code_editor (4)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `code_editor/enter/editor_reveal` | new / direct | enter | 240 | t, opacity, scale, offset_y | Editor entrance: fade with 6 px descent and 99% -> 100% scale when opening the document. | `code_editor` role `enter` (auto, wired by the registry) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `code_editor/loop/caret_pulse` | new / direct | loop | 1200 | t, opacity | Editor caret light pulse (55% -> 100% -> 55%) attached to the cursor bar. | `code_editor` role `caret_loop` (consumed by the component/host via `components().animation`) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `code_editor/state/caret` | historical / progress | state | 80 | t | Caret travel between columns. The component feeds it an absolute x so the clip only decides how fast and with which curve the bar reaches the new column; deleting a character slides left instead of snapping. | `code_editor` role `caret` (consumed by the component/host via `components().animation`) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `code_editor/state/caret_line` | historical / progress | state | 80 | t | Caret travel between rows. The component feeds it the absolute document y of the caret; changing a line with arrows, Home/End or a click eases the bar to the destination row instead of snapping. Independent from code_editor/state/caret (the column travel). | `code_editor` role `caret_line` (consumed by the component/host via `components().animation`) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |

### colorpicker (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `colorpicker/click/swatch_pop` | new / direct | click | 240 | t, scale, opacity | Picker bounce when choosing a color: 103% scale pulse as selection confirmation. | `colorpicker` role `click` (auto, wired by the registry) | [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life) |
| `colorpicker/enter/palette_pop` | new / direct | enter | 240 | t, opacity, scale | Color picker appearance: 95% -> 100% scale pop with out_back. | `colorpicker` role `enter` (auto, wired by the registry) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |

### containers (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `containers/enter/panel_reveal` | new / direct | enter | 280 | t, opacity, offset_y | Container panel reveal: rises 10 px with fade on mount. | `containers` role `enter` (auto, wired by the registry) | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `containers/feedback/hover_lift` | new / progress | hover | 160 | t, offset_y, scale | Card/panel hover: 2 px elevation and 100.5% scale, paint-only. | `containers` role `hover` (auto, wired by the registry) | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |

### contextmenu (3)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `contextmenu/enter/panel_pop` | new / direct | enter | 220 | t, opacity, scale, offset_y | Context menu opening: pop from 94% scale anchored at its top corner. | `contextmenu` role `enter` (auto, wired by the registry) | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `contextmenu/feedback/hover_lift` | new / progress | hover | 140 | t, offset_y, scale | Menu panel hover: 1 px elevation and 100.6% scale of the whole. | `contextmenu` role `hover` (auto, wired by the registry) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |
| `contextmenu/feedback/press_soft` | new / progress | press | 100 | t, scale | Menu press: 98.5% compression when selecting an action. | `contextmenu` role `press` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### dragdrop (3)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `dragdrop/click/snap_bounce` | new / direct | click | 280 | t, scale, offset_y, opacity | Bounce when dropping an element: absorbs impact shrinking to 94%, bounces to 102%, and settles. | `dragdrop` role `click` (auto, wired by the registry) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `dragdrop/feedback/hover_target` | new / progress | hover | 150 | t, scale, offset_y | Drop zone hover: grows to 101.5% and rises 2 px to invite dropping. | `dragdrop` role `hover` (auto, wired by the registry) | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |
| `dragdrop/loop/drop_breathe` | new / direct | loop | 1400 | t, scale | Drop zone breathing (100% -> 101.5% -> 100% scale) to signal it accepts drags. | `dragdrop` role `loop` (auto, wired by the registry) | [Motion: Skeleton shimmer example](https://motion.dev/examples/react-skeleton-shimmer) |

### dynamicimage (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `dynamicimage/enter/fade_scale` | new / direct | enter | 240 | t, opacity, scale | Dynamic texture entrance: fade and 96% -> 100% scale when the frame mounts. | `dynamicimage` role `enter` (auto, wired by the registry) | [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign) |
| `dynamicimage/loop/live_breathe` | new / direct | loop | 2000 | t, scale | Live texture breathing (100% -> 101.2% -> 100% scale) that does not reflow or rebuild. | `dynamicimage` role `loop` (auto, wired by the registry) | [Motion: Skeleton shimmer example](https://motion.dev/examples/react-skeleton-shimmer) |

### effects (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `effects/enter/glass_reveal` | new / direct | enter | 300 | t, opacity, scale | Entrance of a surface with effect (glass/blur): grows from 95% to 100% with fade. | `effects` role `enter` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `effects/loop/glass_breathe` | new / direct | loop | 2400 | t, scale | Glass surface breathing (100% -> 101.5% -> 100% scale) at 30 Hz. | `effects` role `loop` (auto, wired by the registry) | [Arc UI glass tab bar](http://uiarc.dev/components/glass-tabbar) |

### gifviewer (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `gifviewer/enter/reveal` | new / direct | enter | 280 | t, opacity, scale | GIF reveal: appears from 92% scale with fade when the media loads. | `gifviewer` role `enter` (auto, wired by the registry) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `gifviewer/feedback/hover_zoom` | new / progress | hover | 180 | t, scale | GIF hover: small bounce zoom to 102.5% to invite replay/enlarge. | `gifviewer` role `hover` (auto, wired by the registry) | [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui) |

### icon (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `icon/feedback/hover_pop` | new / progress | hover | 180 | t, scale | Icon hover: grows to 116% with out_back, micro-interaction for tools and menus. | `icon` role `hover` (auto, wired by the registry) | [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui) |
| `icon/feedback/press_tap` | new / progress | press | 100 | t, scale | Icon press: shrinks to 84% like a macOS desktop button. | `icon` role `press` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### imagecontainer (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `imagecontainer/feedback/hover_zoom` | new / progress | hover | 220 | t, scale | Image hover zoom: 104% scale with out_cubic, without moving layout. | `imagecontainer` role `hover` (auto, wired by the registry) | [Vercel Web Interface Guidelines](https://vercel.com/design/guidelines) |
| `imagecontainer/loop/ken_burns` | new / direct | loop | 6000 | t, scale, offset_x | Slow looping Ken Burns: 100% -> 106% zoom and 2 px horizontal drift at 30 Hz. | `imagecontainer` role `loop` (auto, wired by the registry) | [Arc UI glass tab bar](http://uiarc.dev/components/glass-tabbar) |

### input (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `input/enter/slide_in` | new / direct | enter | 240 | t, opacity, offset_x, scale | Text field entrance sliding 10 px from the left with fade. | `input` role `enter` (auto, wired by the registry) | [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign) |
| `input/feedback/hover_lift` | new / progress | hover | 150 | t, offset_y, scale | Input hover: 1 px elevation and 100.4% scale to highlight the active field. | `input` role `hover` (auto, wired by the registry) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |

### markdown (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `markdown/enter/document_reveal` | new / direct | enter | 300 | t, opacity, offset_y | Markdown document reveal: 12 px gentle rise with fade when rendering. | `markdown` role `enter` (auto, wired by the registry) | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |
| `markdown/feedback/hover_lift` | new / progress | hover | 150 | t, offset_y, scale | Markdown block hover: 1 px elevation and very subtle 100.2% scale. | `markdown` role `hover` (auto, wired by the registry) | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |

### multilineinput (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `multilineinput/enter/grow_in` | new / direct | enter | 240 | t, opacity, scale, offset_y | Textarea entrance growing from 97% scale and 4 px below, like an expanding composer. | `multilineinput` role `enter` (auto, wired by the registry) | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |
| `multilineinput/feedback/hover_lift` | new / progress | hover | 150 | t, offset_y, scale | Multiline area hover: subtle 1 px elevation without altering the editing area. | `multilineinput` role `hover` (auto, wired by the registry) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |

### overlay (3)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `overlay/enter/scale_fade` | new / direct | enter | 240 | t, opacity, scale, offset_y | Overlay/modal appearance: 93% -> 100% scale with 8 px rise and fade. | `overlay` role `enter` (auto, wired by the registry) | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `overlay/exit/dismiss` | new / direct | exit | 180 | t, opacity, scale, offset_y | Overlay/modal exit: shrinks to 95%, drops 6 px, and fades (triggered by the host on close). | `overlay` role `exit` (consumed by the component/host via `components().animation`) | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |
| `overlay/feedback/hover_lift` | new / progress | hover | 160 | t, offset_y, scale | Overlay hover: 2 px elevation and 100.8% scale to indicate floating surface. | `overlay` role `hover` (auto, wired by the registry) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |

### resize (5)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `resize/enter/handle_in` | new / direct | enter | 180 | t, scale, opacity | Resize handle entrance: appears growing from 96% to 100% scale. | `resize` role `enter` (auto, wired by the registry) | [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown) |
| `resize/feedback/hover` | historical / progress | hover | 140 | t, scale, opacity | Hover feedback for 3-dot resize handles: dots fade in. | `resize` role `hover_dots` (consumed by the component/host via `components().animation`) | [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown) |
| `resize/feedback/press` | historical / progress | press | 140 | t, scale, opacity | Press feedback for 3-dot resize handles: dots collapse and fade out. | `resize` role `press_dot` (consumed by the component/host via `components().animation`) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `resize/feedback/press-capsule` | historical / progress | press | 140 | t, scale, opacity | Press feedback for 3-dot resize handles: capsule grows and fades in. | `resize` role `press_capsule` (consumed by the component/host via `components().animation`) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `resize/loop/handle_breathe` | new / direct | loop | 1600 | t, opacity | Resize handle opacity pulse (55% -> 100% -> 55%) to indicate it is draggable. | `resize` role `loop` (auto, wired by the registry) | [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown) |

### scroll (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `scroll/enter/viewport_reveal` | new / direct | enter | 260 | t, opacity, offset_y | Scroll viewport entrance: fade and 8 px rise keeping the saved offset. | `scroll` role `enter` (auto, wired by the registry) | [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign) |
| `scroll/feedback/hover_lift` | new / progress | hover | 150 | t, offset_y, scale | Scrollable container hover: 1 px elevation and 100.3% scale. | `scroll` role `hover` (auto, wired by the registry) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |

### select (3)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `select/enter/menu_drop` | new / direct | enter | 220 | t, opacity, offset_y, scale | Select panel unfolding: drops 8 px from the trigger and recovers its scale with out_back. | `select` role `menu_drop` (consumed by the component/host via `components().animation`) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |
| `select/feedback/hover_lift` | new / progress | hover | 160 | t, offset_y, scale | Select trigger hover: 1.5 px elevation and 100.4% scale. | `select` role `hover` (auto, wired by the registry) | [Linear mobile redesign](https://linear.app/changelog/2025-10-16-mobile-app-redesign) |
| `select/feedback/press_sink` | new / progress | press | 110 | t, scale, offset_y | Select press: minimal sink (98.8%) to confirm the click before opening. | `select` role `press` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### shapes (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `shapes/enter/grow_in` | new / direct | enter | 320 | t, opacity, scale | Geometric shape entrance: sprouts from 50% scale with bounce and fade. | `shapes` role `enter` (auto, wired by the registry) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `shapes/feedback/hover_pop` | new / progress | hover | 160 | t, scale | Decorative shape hover: 110% scale with out_back keeping the anchor point. | `shapes` role `hover` (auto, wired by the registry) | [Spotify Design: bringing the heart to life](https://spotify.design/article/bringing-the-spotify-heart-to-life) |

### slider (3)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `slider/feedback/thumb_hover` | new / progress | hover | 140 | t, scale | Slider thumb hover: grows to 116% with out_back to signal it is grabbable. | `slider` role `hover_thumb` (consumed by the component/host via `components().animation`) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `slider/feedback/thumb_press` | new / progress | press | 100 | t, scale | Thumb press: shrinks to 88% while dragging the value. | `slider` role `press_thumb` (consumed by the component/host via `components().animation`) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `slider/state/thumb_glide` | new / progress | state | 110 | t | Thumb glide between previous and new value (drag or state change), interpolating the 0..1 fraction. | `slider` role `state` (consumed by the component via `anim().step`) | [How is Linear so fast](https://performance.dev/how-is-linear-so-fast-a-technical-breakdown) |

### switch (3)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `switch/feedback/hover_halo` | new / progress | hover | 160 | t, scale | Switch hover: 103% scale halo around the track without moving the thumb. | `switch` role `hover` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `switch/feedback/press_squish` | new / progress | press | 100 | t, scale | Switch press: the track compresses to 94% before completing the toggle. | `switch` role `press` (auto, wired by the registry) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |
| `switch/state/thumb` | historical / progress | state | 170 | t | Thumb travel. The component turns this curve into a distance in its own geometry, so the same clip works at any switch size. | `switch` role `state` (consumed by the component via `anim().step`) | [Material 3 Expressive motion physics](https://m3.material.io/blog/m3-expressive-motion-theming) |

### terminal (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `terminal/enter/boot_fade` | new / direct | enter | 320 | t, opacity, offset_y | Terminal boot: fade with 6 px descent when the session mounts. | `terminal` role `enter` (auto, wired by the registry) | [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui) |
| `terminal/loop/cursor_glow` | new / direct | loop | 1600 | t, scale | Very slight terminal block pulse (100% -> 100.3% scale) echoing the active cursor. | `terminal` role `loop` (auto, wired by the registry) | [Discord FluidUI micro-interactions](https://github.com/Nightwielder23/discord-fluidui) |

### text (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `text/enter/fade_rise` | new / direct | enter | 300 | t, opacity, offset_y | Text entrance: fade with 6 px rise for titles and new messages. | `text` role `enter` (auto, wired by the registry) | [Vercel v0 iOS app](https://vercel.com/blog/how-we-built-the-v0-ios-app) |
| `text/loop/soft_breathe` | new / direct | loop | 2400 | t, offset_y | Very slight vertical text float (0 -> -2 px -> 0) looping for waiting states. | `text` role `loop` (auto, wired by the registry) | [Notion UI animation collection](https://www.ripplix.com/browse/apps/notion-ui-animations) |

### titlebar (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `titlebar/enter/bar_slide` | new / direct | enter | 280 | t, opacity, offset_y | Title bar entrance: slides 8 px from above with fade when the window opens. | `titlebar` role `enter` (auto, wired by the registry) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |
| `titlebar/feedback/btn_hover` | new / progress | hover | 120 | t, scale | Window button hover (minimize/maximize/close): 106% scale, paint-only. | `titlebar` role `btn_hover` (consumed by the component/host via `components().animation`) | [Apple HIG Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

### tooltip (2)

| Id | Type | Trigger | ms | Channels | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `tooltip/enter/rise_fade` | new / direct | enter | 170 | t, opacity, offset_y, scale | Tooltip appearance: rises 6 px from the anchor with fade and 97% -> 100% scale. | `tooltip` role `enter` (auto, wired by the registry) | [Raycast technical deep dive](https://www.raycast.com/blog/a-technical-deep-dive-into-the-new-raycast) |
| `tooltip/exit/fade_down` | new / direct | exit | 140 | t, opacity, offset_y | Tooltip exit: fades while dropping 4 px toward its anchor. | `tooltip` role `exit` (consumed by the component/host via `components().animation`) | [ui-animation-polish component recipes](https://github.com/hasanify/ui-animation-polish/blob/main/references/component-recipes.md) |

## CSS clips v2 (schema 2)

The 37 clips in `animations/global/css/` use the CSS v2 schema
(`"schema": 2`, `keyframes` + `animation`) and are shown in the gallery on
real components; they demonstrate custom `cubic-bezier()`, `steps()`,
`linear()`, delay, `fill both/backwards/forwards`, reverse/alternate `direction`,
`iteration_count: infinite`, `play_state: paused`,
`add`/`accumulate` composition, transform lists (`translate`, `scale`,
`rotate`, `skew`), colors, `border-radius`, `box-shadow`, `backdrop-filter`,
and keyframes with multiple selectors. `rotate`/`skew` remain sampled
state (`Style::anim_rotate_deg`, `anim_skew_*_deg`) because the renderer is
axis-aligned; translate/scale/opacity/color/radius/shadow/blur are painted.

Visual evidence in `examples/anim_gallery/screenshots/`: `19_css_global_top.png`
(global with the CSS cards), `20_css_global_phases.png`, and
`21_css_global_alt_phase.png` (the same `global/css/color_sweep` clip at two
opposite phases: dark background with small radius and light background with large radius).

| Id | Type | Trigger | ms | CSS properties | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `global/css/fade_in_up` | CSS v2 / normal | enter | 560 | opacity, transform | CSS entrance with custom cubic-bezier, delay, and fill both: fade with translateY and scale. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [MDN CSS animations](https://developer.mozilla.org/docs/Web/CSS/CSS_animations) |
| `global/css/bounce_in` | CSS v2 / normal | enter | 720 | opacity, transform | Entrance with elastic bounce in six percentage keyframes that scale and land. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [Animate.css](https://animate.style/) |
| `global/css/shake_x` | CSS v2 / normal | click | 520 | transform | Horizontal error shake with multiple selectors (10%/30%/50%/70%/90% and 20%/40%/60%/80%). | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [CSS Easing Functions Level 1](https://drafts.csswg.org/css-easing-1/) |
| `global/css/pulse_soft` | CSS v2 / alternate | loop | 1400 | transform | Continuous scale pulse with ease-in-out, infinite iterations, and alternate direction. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [MDN CSS animations](https://developer.mozilla.org/docs/Web/CSS/CSS_animations) |
| `global/css/spin_scale` | CSS v2 / normal | loop | 2400 | opacity, transform | Infinite linear spin with rotate() in state and painted scale/opacity; rotation is a state channel in BamboUI. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [MDN CSS transforms](https://developer.mozilla.org/docs/Web/CSS/transform) |
| `global/css/skeleton_steps` | CSS v2 / normal | loop | 1200 | background-color | Gray sweep in steps with steps(4, jump-none) for loading skeletons. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [Motion: Skeleton shimmer](https://motion.dev/examples/react-skeleton-shimmer) |
| `global/css/ripple_expand` | CSS v2 / normal | click | 620 | opacity, border-radius, box-shadow, transform | Click wave expanding radius, shadow, and scale while fading with cubic-bezier. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [Material 3 motion overview](https://m3.material.io/styles/motion/overview/how-it-works) |
| `global/css/linear_swing` | CSS v2 / normal | enter | 640 | opacity, transform | Entrance with a four-stop linear() timing and short delay; interpolates translate and scale. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [CSS Easing Functions Level 1](https://drafts.csswg.org/css-easing-1/) |
| `global/css/paused_badge` | CSS v2 / normal | hover | 800 | opacity, background-color, border-radius | Shows the first keyframe frozen: play_state paused with fill both, color, and radius. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [Web Animations](https://www.w3.org/TR/web-animations-1/) |
| `global/css/alternate_breathe` | CSS v2 / alternate | loop | 1100 | opacity, border-radius, box-shadow | Infinite alternate-direction breathing animating opacity, radius, and shadow. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [MDN CSS animations](https://developer.mozilla.org/docs/Web/CSS/CSS_animations) |
| `global/css/additive_lift` | CSS v2 / normal | hover | 240 | transform | Additive raise (composition add): sums translate and multiplies scale over the base style. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [Web Animations](https://www.w3.org/TR/web-animations-1/) |
| `global/css/accumulate_ring` | CSS v2 / normal | click | 420 | transform | Accumulative pulse (composition accumulate) composing scale and rotate over the underlying state. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [Web Animations](https://www.w3.org/TR/web-animations-1/) |
| `global/css/reverse_outro` | CSS v2 / reverse | click | 520 | opacity, transform | Inverted exit with reverse direction and fill forwards: starts visible and fades on click. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [MDN CSS animations](https://developer.mozilla.org/docs/Web/CSS/CSS_animations) |
| `global/css/delay_backwards_pop` | CSS v2 / normal | click | 360 | opacity, transform | Delay with fill backwards holding the initial keyframe, then bursting with an overshoot cubic-bezier. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [CSS Easing Functions Level 1](https://drafts.csswg.org/css-easing-1/) |
| `global/css/color_sweep` | CSS v2 / alternate | loop | 1800 | background-color, border-color, border-radius, color | Color sweep of background, border, and text with per-corner radius and alternate direction. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [MDN CSS transitions](https://developer.mozilla.org/docs/Web/CSS/CSS_transitions) |
| `global/css/blur_focus` | CSS v2 / normal | hover | 320 | opacity, backdrop-filter, transform | Focus with backdrop-filter blur(), scale, and opacity; blur uses the renderer's backdrop pass. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [MDN backdrop-filter](https://developer.mozilla.org/docs/Web/CSS/backdrop-filter) |
| `global/css/skew_slide` | CSS v2 / normal | loop | 1600 | transform | Oscillating slide with translateX, skewX, and scale; skew remains state and translate/scale are painted. | Schema 2 global clip: plays with `play_css`, `Motion.hpp`, or from the gallery; linkable by manifest like any clip. | [MDN CSS transforms](https://developer.mozilla.org/docs/Web/CSS/transform) |


Phase 2 visual evidence in `examples/anim_gallery/screenshots/`:
`23_css_phase2_filters_gradients_layout.png` (radial/linear gradients, filters, and flex/font/gap layout), `24_css_phase2_layout_auto_clip.png` (auto height/width, backdrop-filter, clip-path inset/polygon), `25_css_phase2_3d_views.png` (scroll/view timelines, skew, 3D flip/tilt), and `26_css_phase2_layout_width.png` (animated width with incremental relayout).

## See also

- [Animations](animations.md) — format, runtime, easings, channels, and hot reload.
- [CSS animations and transitions](css-animations.md) — CSS parity, timing functions, v2 schema, composition, transitions, and converter.
- [Manifest reference](../reference/manifests.md) — every clip and component field.
- [Components](../components/README.md) — per-component pages with their linked roles.

### Phase 2: layout, timelines, 3D, filters, clip-path, and gradients

The 20 new phase 2 clips demonstrate layout channels with incremental relayout, height/width auto with interpolate_size, scroll/view timelines, 3D transform with perspective, filter chains, backdrop-filter, clip-path, and animated gradients.

| Id | Type | Trigger | ms | CSS properties | What it does | How it plays | Inspiration |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `global/css/layout_width_expand` | CSS v2 / alternate | loop | 1600 | width | Animated width from 64px to 148px with smooth easing: demonstrates the width layout channel with incremental relayout. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN width](https://developer.mozilla.org/docs/Web/CSS/width) |
| `global/css/layout_height_tall` | CSS v2 / alternate | loop | 1400 | height | Animated height from 24px to 76px: the node grows and its children re-place without re-measuring siblings. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN height](https://developer.mozilla.org/docs/Web/CSS/height) |
| `global/css/layout_pad_grow` | CSS v2 / alternate | loop | 1500 | padding | Animated padding from 4px to 18px: content shifts inside the box without changing outer size. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN padding](https://developer.mozilla.org/docs/Web/CSS/padding) |
| `global/css/layout_gap_spread` | CSS v2 / alternate | loop | 1500 | gap | Animated gap from 2px to 20px between flex items: spacing is recomputed per frame. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN gap](https://developer.mozilla.org/docs/Web/CSS/gap) |
| `global/css/layout_inset_slide` | CSS v2 / alternate | loop | 1300 | left | Inset left from 0px to 26px over relative position: real layout displacement, not transform. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN inset](https://developer.mozilla.org/docs/Web/CSS/inset) |
| `global/css/layout_flex_basis` | CSS v2 / alternate | loop | 1600 | flex-basis | Animated flex-basis from 24px to 100px in a fixed row: flex distribution is recomputed in the parent. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN flex-basis](https://developer.mozilla.org/docs/Web/CSS/flex-basis) |
| `global/css/layout_font_bump` | CSS v2 / alternate | loop | 1400 | font-size | Animated font-size from 10px to 20px: text is re-measured and intrinsic height changes. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN font-size](https://developer.mozilla.org/docs/Web/CSS/font-size) |
| `global/css/auto_height_card` | CSS v2 / alternate | loop | 1500 | height | Auto height to 132px with interpolate-size allow-keywords: measures intrinsic size and interpolates px to px. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [CSS interpolate-size](https://developer.mozilla.org/docs/Web/CSS/interpolate-size) |
| `global/css/auto_width_chip` | CSS v2 / alternate | loop | 1500 | width | Auto width to 164px with interpolate-size: the chip grows from its intrinsic size. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [CSS interpolate-size](https://developer.mozilla.org/docs/Web/CSS/interpolate-size) |
| `global/css/scroll_progress_fade` | CSS v2 / normal | manual | 1000 | opacity, transform | scroll(nearest block) timeline: opacity and offset follow scroll offset with animation-range entry/exit. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [CSS scroll-driven animations](https://developer.mozilla.org/docs/Web/CSS/CSS_scroll-driven_animations) |
| `global/css/view_reveal_rise` | CSS v2 / normal | manual | 1000 | opacity, transform | view(block) timeline: the element appears on entering the scroll viewport and fades on leaving. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [CSS view timeline](https://developer.mozilla.org/docs/Web/CSS/animation-timeline/view) |
| `global/css/transform_3d_flip` | CSS v2 / normal | loop | 2400 | transform | 3D spin with perspective(700px) and rotateY: the renderer projects the quad corners in perspective. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN transform perspective](https://developer.mozilla.org/docs/Web/CSS/transform-function/perspective) |
| `global/css/transform_3d_tilt` | CSS v2 / alternate | loop | 2000 | transform | 3D tilt with rotateX, rotateY, translateZ, and scale3d; the parent applies perspective. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN rotateY](https://developer.mozilla.org/docs/Web/CSS/transform-function/rotateY) |
| `global/css/filter_grade_cycle` | CSS v2 / alternate | loop | 2200 | filter | Animated color filter chain: brightness, contrast, saturate, and hue-rotate on content. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN filter](https://developer.mozilla.org/docs/Web/CSS/filter) |
| `global/css/filter_content_blur` | CSS v2 / alternate | loop | 1800 | filter, opacity | Animatable content blur and grayscale: blur(0px) to blur(4px) with grayscale(0.8). | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN filter blur](https://developer.mozilla.org/docs/Web/CSS/filter-function/blur) |
| `global/css/backdrop_filter_panel` | CSS v2 / alternate | loop | 1800 | backdrop-filter, transform | Animatable backdrop-filter with blur, brightness, and saturate chain over a translucent panel. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN backdrop-filter](https://developer.mozilla.org/docs/Web/CSS/backdrop-filter) |
| `global/css/clip_circle_reveal` | CSS v2 / alternate | loop | 1600 | clip-path | Interpolable inset clip-path: reveals the card from an inset to the rounded rectangle. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN clip-path](https://developer.mozilla.org/docs/Web/CSS/clip-path) |
| `global/css/clip_polygon_morph` | CSS v2 / alternate | loop | 1800 | clip-path | Animatable polygon clip-path between two triangles: SDF mask evaluated in the rects shader. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN clip-path polygon](https://developer.mozilla.org/docs/Web/CSS/basic-shape/polygon) |
| `global/css/gradient_rotate_flow` | CSS v2 / alternate | loop | 2000 | background-image | Animated linear gradient: angle and stop colors interpolate per frame in the rects shader. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN linear-gradient](https://developer.mozilla.org/docs/Web/CSS/gradient/linear-gradient) |
| `global/css/gradient_radial_pulse` | CSS v2 / alternate | loop | 2000 | background-image | Basic radial gradient with animated color stops. | Schema 2 global clip: plays with play_css, Motion.hpp, or from the gallery; linkable by manifest like any clip. | [MDN radial-gradient](https://developer.mozilla.org/docs/Web/CSS/gradient/radial-gradient) |
