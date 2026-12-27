---
title: "Animations"
group: guides
order: 100
summary: "Animations are JSON data, not code: clips declared in animations/, what each form consumes (state clips and hover transitions), the Anim runtime, and generic lift."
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

> 🌐 [Leer en español](../../es/guides/animations.md)

# Animations

System principle: **no time, curve, or value lives in C++**. Every clip is a JSON in `animations/<scope>/<name>.json`, validated at configure time (`cmake/BambooAnims.cmake`) and embedded in the library. Tweaking an animation is editing a file and rebuilding (or not even that: see "Clip hot reload").

## Clip format

```json
{
  "schema": 1,
  "id": "switch/state/thumb",
  "scope": "switch",
  "target": "switch",
  "role": "state",
  "description": "Thumb travel.",
  "tick_rate": 120,
  "keys": [
    { "at": 0,   "values": { "t": 0 } },
    { "at": 170, "values": { "t": 1 }, "ease": "out_cubic" }
  ]
}
```

- `id` follows the scope/role/name convention, and `scope` must match its prefix; `target` is who may play it (asterisk for anyone, or the id of a single component).
- `trigger` (optional in the parser, mandatory in the tree's clips) declares the trigger: `hover`, `press`, `click`, `toggle`, `loop`, `enter`, `exit`, `state`, or `manual`. Manifest bindings are data only: creating a component never starts a clip by itself. Call the component or animation API explicitly when motion is wanted.
- `description` and `inspiration` are data metadata: the gallery and catalog read them from JSON (no name lists in C++). `inspiration` stores label and link of the real source that inspired the clip.
- `at` is in milliseconds. Without `duration_ms`, the last key sets duration; with it, the whole timeline rescales preserving shape and easings.
- **Closed easing vocabulary** (`src/anim/clip.cpp`): `linear`; families `in_quad`, `out_quad`, `in_out_quad`, `in_cubic`, `out_cubic`, `in_out_cubic`, `in_quart`, `out_quart`, `in_out_quart`, `in_quint`, `out_quint`, `in_out_quint`, `in_sine`, `out_sine`, `in_out_sine`, `in_expo`, `out_expo`, `in_out_expo`, `in_circ`, `out_circ`, `in_out_circ`, `in_back`, `out_back`, `in_out_back`, `in_elastic`, `out_elastic`, `in_out_elastic`, `in_bounce`, `out_bounce`, `in_out_bounce`; and two normalized damped springs `spring_soft` and `spring_snappy` (0 at u=0, exactly 1 at u=1, with intermediate overshoot). Any unknown name falls back to identity. The `t` channel is the progress curve; `linear` is already an explicit name.
- `direct` (boolean, default `false`): *progress* clips (hover, press, toggle, state) treat `offset_x`/`offset_y`/`scale` as final values multiplied by `t` and sample `opacity` over progress; *direct* clips (`"direct": true`) publish all channels absolutely over phase, which is what entrances, exits, loops, and click pulses starting and/or ending at rest need.
- A clip can also come baked as dense per-channel `channels` (what a tool exports); both authoring forms land in the same frame table already eased at `tick_rate`.
- `loop` declares that the clip may repeat; it never repeats by itself. Whoever plays it must ask too, and requesting loop on a clip that does not declare it warns once and plays it a single time.
- `paint_hz` (optional, number, default `0`) sets the sampling cadence of a **paint-only looping clip**: `0` samples every frame; a positive value like `30` caps the animation at 30 Hz so as not to spend GPU/CPU on backgrounds or decorations that do not need 60 Hz. Only applies to `ui.anim().motion(...)` players with `loop=true`; state/hover clips do not use it. The parser rejects negative values.

The complete field-by-field format is in the [manifest reference](../reference/manifests.md).

### CSS clips v2 (schema 2)

Besides the v1 format (`keys`/`channels`), a clip can be declared as CSS
with `"schema": 2`: `keyframes` with `from`/`to`/percentage selectors and
`animation` (object or CSS shorthand) with duration, delay, timing function,
iterations, direction, fill, play-state, and composition. Both formats coexist in the same library, same runtime, and same manifest roles. Full detail (parity table, timing functions,
properties, composition, transitions, CSS → JSON converter, and renderer limits) is in
[CSS animations and transitions](css-animations.md). Phase 2
adds animatable layout, `auto`/`interpolate-size`, FLIP, general transitions,
events, scroll timelines, 3D transform, filter chains, clip-path, and
animatable gradients: see [Layout, auto, and FLIP animations](css-layout-animations.md),
[General transitions, events, and scroll timelines](css-timelines-events.md),
and [CSS renderer effects](css-render-effects.md).

## What plays what: two forms, one runtime

1. **State clips.** The component manifest links them by role (e.g., switch links state to switch/state/thumb in its `component.json`). Every time the component asks, the clip travels toward a 0..1 target: a toggle mid-way redirects in place, without restarting. Eased progress and the other channels are sampled at the same instant (checkbox uses opacity and scale of the same gesture).
2. **Hover paint.** The core stores hover style as the target node's alternate style and applies it on enter/leave. By default the change is an instant snap to target 0/1 (no lag, as before). A node can **opt into interpolation** with `Element::hover_transition(clip_id)`: then `begin_hover_transition` starts `hover_from`/`hover_to`/`hover_start` and `advance_hover` blends `style` and `hover_style` frame by frame with the clip curve via `Anim::mix` (paint only, without rebuild or layout). In manifests it is declared with role `hover_transition` or with a `hover` role whose clip only has a `t` channel; the button uses `global/transition/hover_soft` (140 ms, `out_cubic`). The renderer already knew how to blend via `hover_mix`; now the host actually animates it when the node asks.

Scope and target are enforced at playback: a clip with scope switch and target switch only plays inside switch. A wrong binding falls back to the final value instantly and warns once per (component, clip) pair, so a misplaced binding never paints a wrong frame.

A real use of this form: code editor links roles `caret` and
`caret_line` to `code_editor/state/caret` and `code_editor/state/caret_line`, and
passes the caret's **x** and **absolute y** as targets. The bar slides on any movement within the same line (typing, deleting,
arrows, click) and, if the host enables row animation, also when changing
line. Both clips share duration (80 ms) and curve, so a movement changing row and column travels diagonally. Each axis is an
independent clip and `snap` is used when the jump must not be animated (first
paint, document reload). It is the same runtime: there is no timer or duration in the component.

## The runtime: Anim

`ui.anim()` is the object. In a window opened via `App` it is live; in headless builds it is inert and everything lands on its final value, which is what makes tests deterministic.

```cpp
AnimStep s = ui.anim().step("switch", "state", checked ? 1.0f : 0.0f);
AnimStep p = ui.anim().play("button", "feedback", "global/feedback/lift", lifted ? 1.0f : 0.0f);
AnimStep h = ui.anim().hold("button", "feedback", "global/feedback/lift");
ui.anim().set_target(h.key(), 1.0f);
ui.anim().toggle_target(h.key());
ui.anim().snap(h.key(), 0.0f); // salta al valor sin easing
AnimStep m = ui.anim().motion("button", "feedback", "global/feedback/lift");
// Clip CSS schema 2 por nombre, con seek, timing override y loop opcionales:
AnimStep c = ui.anim().play_css("button", "css", "global/css/fade_in_up");
```

Who drives frames is not magic either: a state clip is sampled while the component is built, so to see it move the tree must rebuild on every frame of the trip. The host knows: `ui.anim().active()` is true while anything travels, and `App` marks the frame dirty while so, rebuilding one last time on arrival to land exactly on the target. A component built without `Ui` stays where its props say, which is what tests want.

By default hover does not advance per frame: enter/leave snaps the blend instantly and requests repaint, without rebuild (paint never pays layout for a hover). If the node declares `hover_transition(clip)`, `advance_hover` does interpolate `hover_mix` per frame with the clip curve, also paint-only. Motion/lift is likewise evaluated per frame and walks ancestors; see the next section and [Events and input](events.md).

For declarative value animations (counters, progress bars, pills
changing text) the recommended path is to update a `Signal` and let
the node's retained bindings reflect it without rebuild or layout when
automatic classification allows it; see [Retained updates and bindings](retained-updates.md). The `random_bench` and `deep_tree_bench` benchmarks already use
that default path. Manual paint-only (`set_paint_update`/`request_paint`)
remains an advanced escape hatch for already profiled static hot paths, not a
requirement; see the [decision guide](paint-only-guide.md). State clips
sampled in `build()` (switch/checkbox) keep requesting rebuild while
active: it is a known limit of this branch.

## Manifest roles and explicit opt-in

`component.json` only maps roles to clip ids; it does not start anything.
Creating a component through `ComponentRegistry::create()` (or any typed
builder) never attaches `enter`, `loop`, `hover`, `press`, `click` or `toggle`
clips on its own. Text does not fade-rise or breathe, inputs do not slide in,
and buttons keep their static hover style unless the app asks for motion
through the animation API.

To play a manifest role explicitly, resolve the clip with
`ui.components().animation(component, role)` and call the public helpers from
`<bamboo/anim/Motion.hpp>` (or `ui.anim()` directly):

```cpp
const std::string enter_clip(ui.components().animation("input", "enter"));
anim::motion_enter(ui, field, "input", "enter", enter_clip);

const std::string hover_clip(ui.components().animation("input", "hover"));
anim::motion_hover(ui, field, "input", "hover", hover_clip);
```

- `motion_hover` → primary paint slot; follows the pointer over the node.
- `motion_press` → press slot (active while the pointer is pressed over the
  node or an ancestor/descendant, or while dragging a splitter).
- `motion_click` → one-shot click pulse (pass `toggle = true` for alternate
  targets).
- `motion_loop` / `motion_enter` → looping or one-pass 0→1 paint motion; a
  node can carry both a general clip and a hover/press/click slot.
- `anim().step` / `anim().play` → state or custom clips sampled by the
  component on rebuild.
- `anim().play_css` / `motion_manual` → CSS v2 clips or host-driven playback.

Some components use that same API internally for their own functional state:
slider moves its thumb with `slider/state/thumb_glide`, checkbox and switch
travel their state clips through `anim().step`, code editor moves the caret
with `code_editor/state/caret` and pulses it with
`code_editor/loop/caret_pulse`, select unfolds its panel with
`select/enter/menu_drop`, resize interpolates its dots with
`resize/feedback/hover`, and titlebar applies `titlebar/feedback/btn_hover` to
its window buttons. These run because the component code requested them, not
because a manifest declared them. Global clips without a manifest role
(`global/enter/fade_up`, `global/feedback/shake`, `global/loop/breathe`…)
are played from code or from the gallery.

The complete catalog of the 116 clips (13 historical + 66 new + 37 CSS v2 clips),
with trigger, channels or CSS properties, component that plays them, and
linked inspiration, is in [Animation catalog](animations-catalog.md).

## Lift: generic elevation

`animations/global/lift.json` lifts any element with a paint-only transform. The clip stores final offset_y (and optional scale or offset_x); `t` is the curve, so the same clip rises on enter and lowers on exit:

```cpp
Element button = ui.components().create("button", ui, props);
lift(ui, button, {.component = "button", .trigger = LiftTrigger::Hover});
lift(ui, chip, {.component = "button", .trigger = LiftTrigger::Click});
LiftHandle handle = lift(ui, manual, {.trigger = LiftTrigger::Manual});
handle.set(true); handle.toggle(); bool up = handle.lifted();
```

- `Hover` follows the pointer over the node (the core re-evaluates it against the laid-out tree, so a rebuild does not swallow the leave). It is also the only hover surface that **walks ancestors**: a lift on an ancestor activates over a descendant, and vice versa (see the full semantics in [Events and input](events.md)).
- `Click` toggles on press and keeps the component's own click.
- `Manual` attaches nothing: the returned `LiftHandle` is used from any callback.

Only paint changes: layout and hit-testing stay where the element is. `LiftOptions::component` is optional; leave it empty only for global clips.

For any other paint-only gesture (for example the "Thinking" indicator pulse), `ui.anim().motion(...)` returns an `AnimStep` hooked to the node with `Element::motion(step)` (or with `Motion.hpp` helpers). The core samples the clip every frame — `offset_x`, `offset_y`, `scale`, and `opacity` — without marking the tree dirty or rebuilding it. In *progress* mode offsets add and scales multiply by `t`, and `opacity` is sampled over `t`; in *direct* mode each channel is read at raw phase. Slots `motion_key` (primary), `motion_alt_key` (second general), `motion_press_key`, and `motion_click_key` combine on the same node. A looping clip can start with a phase offset (`phase_offset`, 0..1) so several nodes with the same clip form a staggered wave; clips with no node referencing them stop waking the host automatically.

`ui.anim().clips()` returns all loaded clips (sorted by id) for
galleries and tests; `ui.anim().set_clock(fn)` injects a fake clock and
advances all players deterministically without sleeping. `global/enter/stagger_up`
is meant for lists: each item uses `motion_enter`/`motion_loop` with
increasing `phase_offset` (0, 0.08, 0.16…) or the `global/enter/stagger_up` clip
for a 320 ms cascade.

```json
{
  "schema": 1,
  "id": "global/lab/drift",
  "scope": "global",
  "target": "*",
  "role": "loop",
  "loop": true,
  "paint_hz": 30,
  "duration_ms": 6000,
  "channels": { "t": { "frames": [0.0, 0.5, 1.0] } }
}
```

With `paint_hz: 30` an animated looping background updates its paint-only transform
at 30 Hz while the rest of the UI keeps display cadence: that is what
`animations/global/lab_drift.json` and `lab_drift_small.json` use in
`examples/effects_lab`. The runtime's `Anim::next_wake()` respects that
cadence, so the loop does not wake extra frames.

## Own gradient text clip

`shiny_text`'s shine no longer uses a CSS clip: it replicates the original React Bits component by animating a 14-stop gradient in C++/JS (`TextGradientStops`, up to 16 in `shaders/text.wgsl`) with a 60 Hz timer and `bind_style` without rebuild or layout. Text gradients remain available for paint-only CSS clips with `background-image`.

## Clip hot reload

`ui.anim().poll_assets()` runs from `App`'s loop at most every 1 s (poll interval in Anim::poll_assets): rescans, compares a content hash per file, and rebuilds the library only if something changed. Reload is transactional — a broken JSON keeps the last good version of that clip, and deleting a file reverts to its embedded copy — and resets all players so nothing samples from a table that no longer exists.

## Adding a new clip

1. Create `animations/<scope>/<name>.json` (a single file) with `id`, `schema`, `scope`, `target`, `role`, `trigger`, `description`, `inspiration`, `tick_rate`, and `keys`/`channels` (v1), or `"schema": 2` with `keyframes` + `animation` (v2, see [css-animations.md](css-animations.md); you can also generate the JSON with `bamboo_anim_css2json`). If it is a loop, mark `"loop": true` (and optionally `paint_hz`); if it is entrance/exit/pulse/loop direct in v1, `"direct": true`.
2. Link it where needed: the `animations` block of the component's `component.json`. Nothing plays automatically; read the role with `ui.components().animation()` and trigger it from the component or app through `<bamboo/anim/Motion.hpp>` or `ui.anim()`.
3. Rebuild: the table regenerates and the clip takes effect. `cmake/BambooAnims.cmake` validates unique id, scope prefix, known trigger, non-empty description, and presence of `keys`/`channels` in schema 1 or `keyframes` (non-empty object) + `animation` (object or string) in schema 2; `tests/anim_test.cpp` validates parsing, manifests, catalog, and playback, and `tests/anim_css_test.cpp` covers timing functions, keyframes, composition, transitions, converter, embedded clips, and CSS runtime.

The `examples/anim_gallery/` gallery (`bamboo_anim_gallery_example`) walks
`ui.anim().clips()` and shows each clip on **the real component of its
scope**: `build_real_component()` in `examples/anim_gallery/view.cpp`
instances the registry component or the typed API it requires
(select/contextmenu with real rows, dynamicimage with live texture, etc.)
with sample props and content (checkbox/switch/slider with controlled state,
editable input/multiline, code_editor with caret/caret_line,
terminal with a real command, imagecontainer/gifviewer with repo assets,
real icon/shapes/titlebar/scroll/markdown/effects/containers/overlay/tooltip).
A new clip in `animations/<scope>/` automatically uses the real
component of its scope without touching C++; for `global`, a representative real
component is chosen by `role`/`trigger`/channels.

The gallery uses a **local monochrome theme** (`anim_gallery::theme()`, with
black and gray palette in named constants from `view.hpp`) without touching BamboUI's
global theme, and a three-column grid with fixed-height
cards (156 px stage, four-line description, inspiration, and footer
with metadata + "Play"). Each card applies the JSON clip with `Motion.hpp`
helpers over a wrapper layer, or consumes it internally when the component already wires it
(checkbox/switch/slider state, editor caret, resize dots/capsule, titlebar buttons, select panel).
Exit clips, style hover, and internal demos go back and forth so
"Play" and auto-play do not leave stuck poses; auto-play uses a
single chain of ticks with generation. Scope tabs sit in a single
scrollable row with arrows and horizontal bar, and the compact top panel
shows real interactive components (button, checkbox, switch,
slider, input, and code_editor). Evidence captures live in
`examples/anim_gallery/screenshots/` (including `19_css_global_top.png`,
`20_css_global_phases.png`, and `21_css_global_alt_phase.png` for schema 2 CSS
clips at different phases).

Rules for clip editors: a clip with scope switch/target switch can only play inside switch (everything else carries target asterisk); in v1 without `duration_ms` duration comes from frames ((frames minus 1) divided by tick_rate); in v2 duration comes from `animation.duration_ms`/`duration`; and ids are global — if they collide, rename, do not duplicate.

## Gallery performance

The `examples/anim_gallery` gallery activates visible `loop` clips lazily:
on scroll they enter and leave the viewport and their players pause/resume
(`paint_visibility.hpp` + `on_layout`/`on_scroll` callbacks).
Heavy CSS clips (detected by their properties: `filter`,
`backdrop-filter`, or layout channels) only run on hover or when pressing
"Play", and declare `paint_hz: 30`; light ones declare `paint_hz: 60`.
At rest on "All" no visible loop remains and no frames are forced.

- "Play" on a heavy loop plays **a single pass** of the clip duration
  and turns the target off by itself (`schedule_after`), without leaving the
  backdrop-filter on until switching tabs.
- Style hovers (`hover_transition`/`hover_soft`) and motion hovers use the paint-only path:
  `advance_hover` advances `hover_mix` by deadline without rebuilding the gallery. Previously a non-paint-only `play()` left
  the tree rebuilding on every hover frame.
- Auto-play only triggers per-card paint-only playback (hover,
  press, click, toggle, enter, and style hovers). Real state cards
  (checkbox/switch/slider/editor/select/timeline) are not toggled on every automatic tick;
  if the user activates them, their rebuild stays bounded to their own
  animation and not to a global tick.
- Light loops restart with `Anim::restart()` (keeps `looping` and
  needs no rebuild or incrementing a state nonce).
- At rest on "All", with the pointer inside the window and no input:
  0 rendered frames / 3 s and ~2% CPU; a visible light loop stays at
  ~60 fps (previously 323 fps / 90% CPU); a `paint_hz: 30` clip produces ~30
  updates/s; hovering a heavy card stays at 30 fps.

## Next steps

- [Animation catalog](animations-catalog.md) — the 116 clips with trigger, channels or CSS properties, component, and inspiration.
- [CSS animations and transitions](css-animations.md) — schema 2, timing functions, composition, transitions, converter, and honest parity.
- [Manifest reference](../reference/manifests.md) — every clip field.
- [State](state.md) — the round trip a state clip needs.
