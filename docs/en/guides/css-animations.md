---
title: "CSS animations and transitions"
group: guides
order: 101
summary: "Parity with CSS Animations Level 1 and CSS Transitions Level 1 on BamboUI's data runtime: timing functions, v2 schema, composition, transitions, CSS to JSON converter, and renderer limits."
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

> 🌐 [Leer en español](../../es/guides/css-animations.md)

# CSS animations and transitions

BamboUI reproduces the CSS Animations Level 1 and CSS Transitions Level 1 model
as **data**: a schema 2 clip is a JSON with CSS keyframes and a timing
specification, and the runtime does not know any clip by name. The 79 v1 clips
(`keys`/`channels`) keep loading and playing unchanged; v2 clips
coexist with them in the same library and the same manifest roles.

| Module | Files | Responsibility |
| --- | --- | --- |
| Timing functions | `include/bamboo/anim/Timing.hpp`, `src/anim/timing.cpp` | CSS keywords, `cubic-bezier()`, `steps()`, `linear()` with stops, legacy v1 easings, and springs; evaluate and validate. |
| Animatable properties | `include/bamboo/anim/CssProperties.hpp`, `src/anim/css_properties.cpp` | Name → type → `Style` field registry; parser for colors, lengths, `transform`, shadows, and blur; per-value interpolation and composition. |
| CSS / v2 model | `include/bamboo/anim/CssAnimation.hpp`, `src/anim/css_animation.cpp` | `Keyframe`, `AnimationSpec`, `CssAnimationData`, and `animation` shorthand parser. |
| Effect and timeline | `include/bamboo/anim/CssEffect.hpp`, `src/anim/css_effect.cpp` | Local phase (delay, active duration, iterations, direction, fill, play-state), keyframe sampling, and multiple-layer composition per node. |
| Transitions | `include/bamboo/anim/CssTransitions.hpp`, `src/anim/css_transitions.cpp`, `include/bamboo/anim/CssTransitionRuntime.hpp`, `src/anim/css_transition_runtime.cpp` | `transition` and longhand parsing; per-property blending `from` → `to` and general per-node-key runtime (hover and style changes between frames). |
| Animatable layout | `include/bamboo/anim/CssLayout.hpp`, `src/anim/css_layout.cpp` | Layout channels, `CssBaseLayout` base capture, intrinsic `auto` resolution, and separate sampling from paint-only. |
| FLIP | `include/bamboo/anim/Flip.hpp`, `src/anim/flip.cpp` | Rect capture, diffs, and paint-only transform without per-frame layout (`Element::layout_transition`). |
| Scroll timeline | `include/bamboo/anim/CssTimeline.hpp`, `src/anim/css_timeline.cpp` | `scroll()`/`view()`/`animation-range` parsing and progress resolution from `Frame`. |
| Events | `include/bamboo/anim/CssEvents.hpp`, `src/anim/css_events.cpp` | `animationstart/iteration/end/cancel` and `transitionrun/end/cancel` with timestamps and fake clock. |
| CSS renderer | `include/bamboo/ui/transform.hpp`, `filter.hpp`, `clip_path.hpp`, `shaders/rect.wgsl`, `shaders/filter.wgsl` | Projected 2D/3D transform, filter chains, SDF clip-path, animatable gradients. |
| CSS converter | `include/bamboo/anim/CssParser.hpp`, `src/anim/css_parser.cpp`, `tools/anim_css2json.cpp` | Real CSS parser (`@keyframes` + rule with `animation`) to v2 JSON, with warnings for unsupported properties. |
| Runtime | `include/bamboo/anim/AnimClip.hpp`, `src/anim/clip.cpp`, `include/bamboo/anim/anim.hpp`, `src/anim/anim.cpp` | `schema: 2` in `parse_clip`, `Clip::css`, `Anim::play_css`, paint-only CSS players with clock/override/wake. |
| Painting | `src/core/app.cpp` (`advance_motion`), `include/bamboo/ui/style.hpp`, `src/render/renderer.cpp` | Separates paint-only and layout channels; applies layout before incremental relayout and paints 2D/3D transform, filters, clip-path, and gradients. See [CSS renderer effects](css-render-effects.md). |

## CSS parity table

| CSS feature | Status | Detail |
| --- | --- | --- |
| `@keyframes` with `from`/`to` and percentages | Fully supported | Multiple selectors per block (`0%, 100%`) expand to keyframes; duplicate offsets merge with the last declaration. |
| Per-keyframe `animation-timing-function` | Fully supported | Applies from that keyframe to the next; animation timing is the default value. |
| `animation-duration`, `animation-delay` | Fully supported | Numbers in ms or CSS times (`600ms`, `0.6s`); delay can be negative (evaluated as shifted active time). |
| `animation-timing-function` (keywords) | Fully supported | `linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out`, `step-start`, `step-end`. |
| `cubic-bezier(x1, y1, x2, y2)` | Fully supported | Validates `x1,x2 ∈ [0,1]`; y may go outside; Newton-Raphson with bisection fallback. |
| `steps(n, jump-start\|jump-end\|jump-none\|jump-both)` | Fully supported | Validates `n > 0` and `n ≥ 2` for `jump-none`; aliases `start`/`end`. |
| `linear()` with stops | Fully supported | `linear(0, 0.25 75%, 1)`; omitted inputs distributed uniformly; non-decreasing entries. |
| v1 easings and springs | Fully supported (extra) | `in_*`, `out_*`, `in_out_*`, `spring_soft`, `spring_snappy` remain available in v1 and are accepted in v2 timing. |
| `animation-iteration-count` | Fully supported | Number (including fractional) or `infinite`. |
| `animation-direction` | Fully supported | `normal`, `reverse`, `alternate`, `alternate-reverse`. |
| `animation-fill-mode` | Fully supported | `none`, `forwards`, `backwards`, `both`. |
| `animation-play-state` | Partial | `running`/`paused` are parsed; `paused` freezes local time at `start_ms` (0 by default). There is no dynamic pause/resume API separate from timing override. |
| `animation-timeline: scroll()/view()` and `animation-range` | Supported (basic ranges) | Progress derived from `scroll_offset/scroll_max` and rect visibility in the viewport; percentage and named ranges approximated to fractions. See [General transitions, events, and scroll timelines](css-timelines-events.md). |
| Events `animationstart/iteration/end/cancel`, `transitionrun/end/cancel` | Supported | `Anim::set_event_callback` and `Element::on_animation_event` callbacks with `timestamp_ms`, `elapsed_ms`, and `iteration`; deterministic with fake clock. |
| `animation-composition` | Partial | `replace`, `add`, and `accumulate` per property. `accumulate` uses the decomposed canonical transform form (does not merge same-named functions by index); on scalars/colors/radii/shadows it matches `add`. |
| Multiple animations per node | Fully supported | Ordered list of layers (`apply_css_layers`); each layer composes over the underlying value updated by previous ones. On nodes, slots `motion_key`, `motion_alt_key`, `motion_press_key`, `motion_click_key` apply in that order. |
| `transform`: `translate()`, `translateX/Y/Z()`, `translate3d()` | Fully supported | Accepts px and %, and z in 3D; % resolves against its own box at paint time. 3D projection uses 4×4 matrices (`include/bamboo/ui/transform.hpp`). |
| `transform`: `scale()`, `scaleX/Y()` | Fully supported | Base `anim_scale` via `anim_scale_x`/`anim_scale_y`; scaling around center (CSS origin 50% 50%). |
| `transform`: `rotate()` | Fully supported | Interpolated and painted as a projected quad on rects, glyphs, and images (local coordinates per fragment shader). Text/plane approximations in [CSS renderer effects](css-render-effects.md). |
| `transform`: `skew()`, `skewX/Y()` | Fully supported | Painted with the same 2D/3D matrix as `rotate`. |
| `transform`: `matrix()`, `matrix3d()` | Fully supported | `matrix()` is decomposed and painted; `matrix3d()` stores the exact 4×4 matrix in `Style::transform_matrix` and projects it. |
| `opacity` | Fully supported | Linear interpolation; clamped to `[0,1]` when writing style. |
| `background-color`, `color`, `border-color` | Fully supported | Hex 3/4/6/8, `rgb()`/`rgba()` (comma or modern `/` syntax), basic names (`transparent`, `black`, `white`, `red`, `green`, `blue`, `gray/grey`, `yellow`, `orange`, `purple`, `cyan`, `magenta`). Linear per-channel RGBA blend like the existing `Style` mixer. |
| `border-radius` | Fully supported | 1 to 4 corners in px; percentages approximated as px (converter warns). |
| `box-shadow` | Fully supported | Up to 4 layers (`kMaxShadowLayers` limit), offset/blur/spread/color; `inset` not supported (layer dropped with warning). |
| `backdrop-filter: blur()` | Fully supported | Maps to `Style::effect` (`EffectKind::Blur` + `blur`), the renderer's real backdrop pass. |
| `filter`, `backdrop-filter` (chains) | Fully supported (approximate painting in blur/drop-shadow) | `blur`, `brightness`, `contrast`, `saturate`, `grayscale`, `sepia`, `hue-rotate`, `invert`, `opacity`, `drop-shadow`; up to 7 functions, interpolable. `filter` acts on node content and `backdrop-filter` on what is painted behind through a modular capture pass. Approximation limits in [CSS renderer effects](css-render-effects.md). |
| `width`, `height`, `min/max-*`, `inset`/`top/right/bottom/left`, `margin`, `padding`, `gap`/`row-gap`/`column-gap`, `flex-basis/grow/shrink`, `font-size`, `border-width` | Supported | Layout channels with incremental per-subtree relayout at frame start; `auto` in width/height/min/max via `interpolate_size`. See [Layout, auto, and FLIP animations](css-layout-animations.md). |
| `clip-path`, `background-image` (gradients) | Supported (honest partial) | `inset`, `circle`, `ellipse`, `polygon` (up to 6 points in shader), and flattened `path`; basic `linear-gradient` and `radial-gradient` with animatable stops/angle/colors. `mask` not supported. Limits in [CSS renderer effects](css-render-effects.md). |
| Individual properties `translate`, `rotate`, `scale` | Not supported | Use the function inside `transform`; the legacy numeric `scale` channel still exists for v1/v2 clips. |
| 3D (`perspective`, `rotateX/Y/Z`, `translateZ`, `scale3d`, `matrix3d`) and parent `perspective` | Supported (2D projection) | 4×4 matrix per node, center origin 50% 50%, corner projection with homogeneous `w`; no real plane intersection or `preserve-3d`. |
| CSS transitions (shorthand, longhands, lists) | Fully supported | `parse_transition_css`, `blend_transition_style`, and `CssTransitionRuntime`: any animatable property changes between frames (hover keeps its path), per-property delay/timing, interruption from current value, and `transitionrun/end/cancel` events. |

## v2 schema (CSS-like JSON)

A v2 clip uses `"schema": 2`, a `keyframes` object with CSS selectors as
keys, and an `animation` object or shorthand string. Metadata (`id`,
`scope`, `target`, `role`, `trigger`, `description`, `inspiration`,
`paint_hz`, `loop`) are the same as in v1 and validated the same in
`cmake/BambooAnims.cmake` and `parse_clip`.

```json
{
  "schema": 2,
  "id": "global/css/fade_in_up",
  "scope": "global",
  "target": "*",
  "role": "css",
  "trigger": "enter",
  "description": "Entrada CSS con cubic-bezier personalizada, retardo y fill both.",
  "inspiration": "MDN CSS animations — https://developer.mozilla.org/docs/Web/CSS/CSS_animations",
  "keyframes": {
    "from": { "opacity": 0, "transform": "translateY(18px) scale(0.98)" },
    "60%": { "opacity": 1, "transform": "translateY(-3px) scale(1.005)" },
    "to": { "opacity": 1, "transform": "translateY(0px) scale(1)" }
  },
  "animation": {
    "duration_ms": 560,
    "delay_ms": 80,
    "timing_function": "cubic-bezier(0.22, 1, 0.36, 1)",
    "iteration_count": 1,
    "direction": "normal",
    "fill_mode": "both",
    "play_state": "running",
    "composition": "replace"
  }
}
```

Defaults per CSS Animations Level 1: duration `0`, delay `0`,
timing `ease`, `iteration_count` `1`, direction `normal`, fill `none`,
play-state `running`, composition `replace`. If `animation` is a string, it is
parsed as CSS shorthand in any order:
`"600ms cubic-bezier(0.2, 0.8, 0.2, 1) 120ms 2 alternate both paused add"`.
A keyframe also accepts `"animation-timing-function"` as a declaration.

Defaults and aliases accepted in object `animation`: `duration_ms`/`duration`
(ms number or CSS time), `delay_ms`/`delay`, `timing_function`/`easing`,
`iteration_count` (number or `"infinite"`), `direction`, `fill_mode`/`fill`,
`play_state`, `composition`. `loop` comes from the top-level field if present;
otherwise an infinite clip or one with `trigger: "loop"` is loopable. Keyframe
properties use the registry's CSS names (`transform`, `opacity`,
`background-color`, `color`, `border-color`, `border-radius`, `box-shadow`,
`filter`, `backdrop-filter`) and also legacy channels (`offset_x`,
`offset_y`, `scale`, `opacity`); an unknown property makes parsing fail with a clear message.

## Timing functions

`parse_timing_function()` accepts CSS keywords, functional notation, and v1
legacy names; `TimingFunction::valid()` rejects `cubic-bezier` with `x1/x2`
outside `[0,1]`, `steps` without a positive integer, and `linear()` with
decreasing or out-of-[0,1] entries. `cubic-bezier` evaluation solves
`x(t) = u` with Newton (8 iterations) and bisection fallback (60
iterations), and `steps` implements the four CSS Easing Functions Level 1
positions. Each keyframe's timing applies to the segment starting at
that keyframe, as in CSS; effect timing is that of segments without an override.

## Properties and how they reach Style

| CSS property | `Style` field | Paint note |
| --- | --- | --- |
| `transform` | `anim_offset_x/y`, `anim_translate_pct_x/y`, `anim_scale`, `anim_scale_x/y`, `anim_rotate_deg`, `anim_skew_x/y_deg` | Translate and scale are painted; rotate/skew are state. |
| `opacity` | `opacity` | Clamped to `[0,1]` when writing. |
| `background-color` | `bg` | Replaces flat background; gradients are not animated. |
| `color` | `text_color` | The node's own text color. |
| `border-color` | `border_color` | Flat border; `border_gradient` is not animated. |
| `border-radius` | `radius` (`Radius4`) | Four corners. |
| `box-shadow` | `shadows` (`ShadowStack`) | Up to 4 layers. |
| `filter` / `backdrop-filter` | `effect` (`EffectKind::Blur`, `blur`) | Backdrop pass. |

The renderer applies `anim_translate_pct_x/y` against the node box size
and scales the box around its center with `anim_scale * anim_scale_x/y`;
offset propagates to children like `anim_offset`. Base capture
(`CssBasePaint` in `include/bamboo/core/frame.hpp`) restores paintable fields before
each sample, so `fill: none`, composition, and clips that end return exactly to the built
style.

## Composition

Each layer produces *replace*-level values; `apply_css_layers` composes them in
order against the underlying map:

- `replace`: the animated value replaces the underlying one.
- `add`: numbers add (`opacity` clamped to `[0,1]`); colors add
  RGBA channels and clamp; radii add per corner with minimum 0; shadows
  add layers; blur adds; transform adds translation, multiplies scale, and adds
  rotation/skew in canonical form.
- `accumulate`: same canonical rule as `add` for transform; for other
  properties it matches `add`.

`sample_css_keyframes()` uses the underlying value for implicit
0%/100% keyframes when a property is not declared at the ends.

## Transitions

```cpp
#include <bamboo/anim/CssTransitions.hpp>

// Parseo de shorthand o longhands (listas separadas por comas con ciclado CSS):
auto list = anim::parse_transition_css(
    "transition-property: opacity, transform;"
    "transition-duration: 200ms, 300ms;"
    "transition-timing-function: ease, cubic-bezier(0.2, 0, 0, 1);"
    "transition-delay: 0ms, 50ms;");

// Mezcla determinista por propiedad a un tiempo dado:
bool done = false;
Style current = anim::blend_transition_style(from, to, *list, 150.0, &done);
```

On a node it is enabled opt-in and data-driven with
`Element::transition("opacity 200ms ease, transform 300ms cubic-bezier(...) 50ms")`
on a node that already has `hover_style` (for example a component's hover
style). On hover enter or leave, `advance_hover` computes the per-property blend with the
same timing engine and paints it without rebuild; interrupting a
transition starts from the current blended style. Without `transition()` hover
still snaps instantly by default and `hover_transition(clip)` keeps its previous
behavior. Unspecified properties jump to the target value as in CSS.

## CSS → JSON converter

```cpp
#include <bamboo/anim/CssParser.hpp>

anim::CssParseOptions options;
options.id = "global/css/fade_in_up";
options.trigger = "enter";
auto result = anim::css_to_clip_json(css_text, options);
// result.ok, result.json (schema 2), result.warnings, result.error
```

The parser accepts CSS comments, one or more `@keyframes` blocks with
`from`/`to`/percentage selectors and comma-separated lists, an `animation`
shorthand or longhands (`animation-name`, `-duration`, `-delay`,
`-timing-function`, `-iteration-count`, `-direction`, `-fill-mode`,
`-play-state`, `-composition`). Unsupported properties are skipped and
reported in `warnings` with the property name; unknown transform functions or
filters also generate a warning. The result can be passed directly to
`parse_clip()`.

Example CLI (`bamboo_anim_css2json`):

```bash
./build/bamboo_anim_css2json --id global/css/fade_in_up --trigger enter input.css > clip.json
./build/bamboo_anim_css2json --animation "pulse 1.4s ease-in-out infinite alternate" input.css
```

## Runtime: play_css and nodes

```cpp
AnimStep step = ui.anim().play_css("button", "css", "global/css/fade_in_up");
ui.anim().play_css("button", "css", "global/css/pulse_soft",
                   /*start_ms=*/200.0, &timing_override, /*loop=*/true);
```

`play_css(component, role, clip_id, start_ms, timing_override, loop, paint_only)`
creates a CSS player with real or fake clock (`set_clock`), initial seek, and optional
`AnimationSpec` override (duration, delay, timing, direction, fill, etc.).
The returned `AnimStep` exposes `css_local_ms()`, `css_apply()`, `css_active()`,
`css_loop()`, and `css_spec()`; attaching it with `Element::motion(step)` (or the
`Motion.hpp` helpers), `advance_motion` in `src/core/app.cpp` samples the
CSS layer every frame and paints it without layout. With `paint_only = true` (by
default) the host wakes via `next_wake()`/`tick()` respecting `paint_hz`;
with `paint_only = false` `active()` reports while the animation is active.
v2 clips linked by manifest use the same canonical roles as v1:
`hover`, `press`, `click`, `toggle`, `loop`, `enter`. On a node, motion
slots combine as layers in order; `paused` state freezes local time
at `start_ms` (0 if no seek given).

## Performance and visibility

Paint-only animations are not sampled when their node is outside the
visible viewport or covered by an ancestor clip/scroll
(`include/bamboo/ui/paint_visibility.hpp`, `node_paint_visible`): `advance_motion`
skips those nodes without touching them, so they do not keep `m_needs_render` or
wake the host, and they resume on entering the screen. A node's CSS layers
are stored in a fixed 4-slot buffer (primary/alt/press/click), with no
`std::vector` per node and without copying full `Style` every frame.

### Scheduling, frame budget, and cost

- **Only paints when something changes or a deadline is due.** `Anim::tick()`
  computes `due()` from the combined next `next_wake()` (the minimum of
  all players and external hover/transition/FLIP clocks).
  `advance_motion` compares a compact hash of the animated style before/after
  sampling instead of copying `ShadowStack`/`FilterList`/`ClipPath`/`Mat4` per
  node: if style did not change it does not request a frame. The host loop sleeps until the
  deadline (`glfwWaitEventsTimeout`), so a light loop does not run at
  hundreds of fps nor burn CPU at rest.
- **`paint_hz` is respected in scheduling and sampling.** A paint-only
  clip with `paint_hz: 30` quantizes the clock and wakes only at its
  1/30 s boundaries; deadlines from several loops combine by taking the
  minimum (a 30 Hz clip adds no timers of its own if there is already a 60 Hz one).
  Clips without `paint_hz` keep a base 60 Hz cadence.
- **`advance_hover`, `advance_transitions`, and `advance_flip` share that
  clock:** they advance only on `due()` frames and schedule the next deadline
  while a transition remains alive; when done they leave no timers.
- **CSS runtime without steady-state allocs.** `apply_css_layers_paint_only_into()`
  and the `apply_css_layers_paint_only()` variant write paintable channels
  into `Style`/result with fixed buffers (no `std::map<CssProperty,CssValue>`
  per node) and 2D transform interpolation without `std::vector<TransformOp>`.
  `AnimStep` keys are `std::string_view` over the player's stable key, so
  `Anim::sample()`/`tick()` allocate no memory per frame.
  `apply_css_layers()` (the layout variant) keeps its value map
  for debugging/compatibility.
- **Selective base capture.** Each node with CSS stores its `CssBasePaint` in
  a host side map (outside `Node`) and restores only properties the active
  layers may touch; an opacity or transform animation does not copy
  filters/shadows/clip-path.
- **Heavy loops bounded in the gallery.** "Play" on a
  `filter`/`backdrop-filter`/layout loop runs one pass of the clip duration
  and turns off by itself; light loops restart without rebuilding the tree.

### Filters, clip-path, gradients, and shadows

A static or offscreen `DynamicTexture` does not disable partial/retained repaint:
only a generation/size change of a **visible** dynamic texture (or its visible
appearance/disappearance) forces a full frame
(`src/render/dynamic_tracker.hpp`).

In the renderer, the damage snapshot and retained hasher only walk
extended structures (gradient stops, radial radii, filter list,
clip-path points, shadow layers, 3D matrices) when the corresponding cheap flag
is active (`gradient.enabled`, `count > 0`, `kind != None`,
`transform_matrix_valid`, etc.). The damage map keeps `string_view`s over
arenas and reuses a memory pool, and unchanged subtrees are indexed
with generation-stamped vectors (no `unordered_map` per node and frame).
A frame with effects no longer forces repainting the whole viewport: damage
calculation propagates each effect's output rect only if a previously damaged rect
intersects its capture, and the scroll-translation fast path stays active
when effects exist outside or inside scrolled content (effect overlays
are added as partial damage instead of aborting to full repaint).

In the gallery, `loop` clips activate lazily on entering the viewport
(pre-roll margin for light ones); heavy ones (filters,
backdrop-filter, or layout) stay idle until hover or "Play" and declare
`paint_hz: 30`; light ones declare `paint_hz: 60`. At rest with no visible
loops no frame is forced. Gallery auto-play and style hovers are paint-only:
they do not rebuild the tree per tick.

### Honest performance limits (phase 2)

- `Style` and `Node` remain POD structs with directly accessible public fields;
  CSS base capture (`CssBasePaint`) moved out of `Node` to a side map,
  but extended fields (`filter`, `backdrop_filter`, `clip_path`,
  `transform_matrix`, extended `gradient`, and `effect`) remain embedded in `Style`
  so as not to break components/apps. Measured on this branch:
  `sizeof(Style)=2392 B` (versus 1328 B base), `sizeof(Node)=7160 B`
  (versus 4928 B); the goal of returning to ~1.3–1.6 KB / ~5–5.5 KB was not
  reached without breaking that direct API.
- The renderer keeps the full 28-`vec4` instance per rect (including
  clip-path/extended gradient fields); no separate compact pipeline was
  added for common nodes in this phase.
- `frame_has_any_effect` and `update_visible_dynamic` still walk the tree
  to decide whether effects/dynamic textures exist; cost is linear and
  small, but not zero when the tree has thousands of nodes.

## Honest limits

- The renderer paints 2D/3D transform as projected quads, but there is no
  configurable `transform-origin` (always 50% 50%), no real plane
  intersection, no `preserve-3d`, and no transformed hit-testing. Text is painted as
  projected quads (approximation in [CSS renderer effects](css-render-effects.md)).
- `filter` and `backdrop-filter` support chains up to 7 functions; content
  blur and `drop-shadow` are bounded approximations and `clip-path` only
  clips the node's own rect geometry (not glyphs/images/children).
- `mask`, `conic-gradient`, `repeating-*`, and `background-size/position` are
  not supported.
- Animated layout uses incremental subtree relayout; flow changes
  that should move siblings outside that subtree do not reflow them.
- Scroll timelines resolve progress from `Frame` state and
  named ranges are approximated to fractions; there is no CSS scroll-timeline
  tied to ancestor layout animations without relayout.
- `steps()` follows the CSS Easing Functions Level 1 definition, but does not distinguish the
  *before-flag* at the exact edge `t = 0` of a *before* phase with reverse
  direction; at that point there may be a one-step jump compared to the browser.
- `play-state: paused` does not yet have a dynamic hot pause/resume
  control; it is respected when creating the player or via timing override.
- The converter produces one clip per call (one animation); multiple
  simultaneous animations are expressed as multiple clips/layers.
