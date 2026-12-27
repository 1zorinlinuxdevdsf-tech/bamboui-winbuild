---
title: "Manifest reference"
group: reference
order: 30
summary: "Every field of component.json and of an animation clip: what the build validates, what the parser reads, and what happens when something is wrong."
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

> 🌐 [Leer en español](../../es/reference/manifests.md)

# Manifest reference

There are two manifests in BamboUI and both are data, not code:
`components/<id>/data/component.json` (a component's identity and props)
and `animations/<scope>/<name>.json` (a clip). This page is
their complete schema; the folder contract is in
[Creating a component](../components/creating-a-component.md).

## component.json

| Field | Type | Required | What the system validates / reads |
| --- | --- | --- | --- |
| `id` | string | Yes | Must match the folder name and the lowercase_underscore pattern (leading letter followed by [a-z0-9_]). Without a valid id, parse_manifest returns empty and CMake aborts configuration with the file path. |
| `name` | string | No | Human-readable name for logs. Default: the id. |
| `version` | string | No | Manifest version. Default: 0.0.0. Informational for the registry. |
| `entry` | string | No | Suffix of the entry point's C symbol. Must match the id (the symbol derives from it). Default: the id. |
| `description` | string | No | Informational. It is the sentence that the component pages of this doc reproduce. |
| `props` | object | Yes in practice | Prop schema: key → specification (below). |
| `animations` | object | No | Role → clip id map (e.g., state → switch/state/thumb). The registry exposes it via animation(id, role). Nothing is played automatically when a component is created. Components and hosts read any role with `ui.components().animation(id, role)` and play it explicitly through `<bamboo/anim/Motion.hpp>` (`motion_hover`, `motion_press`, `motion_click`, `motion_loop`, `motion_enter`, `motion_manual`) or `ui.anim()` (`step`, `play`, `play_css`). Roles such as `state`, `caret`, `caret_loop`, `menu_drop`, `hover_thumb`, `press_thumb`, `hover_dots`, `press_dot`, `press_capsule`, and `btn_hover` are consumed by the component itself through that same API. |

Each `props` entry:

| Field | Values | Meaning |
| --- | --- | --- |
| `type` | string, number, boolean | Value type in the `Props` bag. |
| `default` | of the declared type | Value the registry applies when the caller does not pass the key. |
| `required` | boolean | If missing and there is no default, the registry warns on creation. |

Behaviors verified in the system:

- **Defaults + override**: the registry fills in the manifest defaults and
  then overlays the caller's props (merge lets the caller win). The core
  never interprets the meaning of a key.
- **Hot reload**: with the window open, editing animation defaults or bindings
  is applied on the next build without recompiling (the manifest watcher keeps the last good manifest when an edit is broken or
  an id no longer matches its folder). Adding or removing a component does
  require a rebuild: identity is not data.
- **CMake validation**: a folder missing any of data/api/syntax/logic/ui,
  an id different from the folder name, or an invalid format abort
  configuration pointing at the component.

Editable components (`input`, `multilineinput`, `code_editor`,
`terminal`) also declare the boolean prop `ime_enabled` (default `true`),
read in their `api/ui` and applied with `Element::ime_enabled()`; turning it off leaves the
field without an IME client without changing normal typing. It is the only
IME-related manifest field; service configuration (backend,
timeouts, preedit) lives in `ImeConfig` (JSON/env, see
[IME input](../guides/input-ime.md)), not in `component.json`.

## Animation clips

| Field | Type | Meaning |
| --- | --- | --- |
| `schema` | number | Clip format version: `1` (`keys`/`channels` clips, historical form) or `2` (CSS form: `keyframes` + `animation`). Required: without schema configuration fails with the path; any value other than 1 or 2 also fails. |
| `id` | string | scope/role/name (e.g., switch/state/thumb). Required and unique across the whole clip tree: a duplicate id aborts configuration. |
| `scope` | string | Clip owner: global or the component id. It must match the id prefix. |
| `target` | string | Who may play it: asterisk for anyone, or the id of a single component. |
| `role` | string | state, feedback, enter, exit, transition, or loop (system vocabulary). |
| `trigger` | string | Optional in the parser; present in all 116 clips in the tree (79 v1 + 37 CSS v2). Closed vocabulary: `hover`, `press`, `click`, `toggle`, `loop`, `enter`, `exit`, `state`, `manual`. An unknown value is rejected by the parser and CMake. |
| `description` | string | Mandatory in the tree's clips (validated by CMake). The gallery and catalog read it as visible text. |
| `inspiration` | string | Optional, recommended: source label and link separated by ` — `. Shown by the gallery and catalog. |
| `tick_rate` | number | Frames per second in the stored table (clips in the tree use 120, or 60 in loops). |
| `duration_ms` | number | Optional explicit duration. Positive: rescales the timeline preserving shape and easings, also in dense clips. |
| `loop` | boolean | Repeat capability. Never repeats by itself: whoever plays it must request that too. Clips with `trigger: loop` declare it. |
| `paint_hz` | number | Optional, default 0. Sampling rate (Hz) for paint-only looping clips (`Element::motion`); 0 = every frame, e.g., 30 for backgrounds. Must be >= 0. |
| `direct` | boolean | Optional, default `false`. `false` = progress mode (`t` multiplies `offset_x/offset_y/scale` and `opacity` is sampled over `t`); `true` = absolute channels over the phase, for entrances, exits, loops, and click pulses. |
| `channels` | object | Baked dense form: channel → { frames: [...] } uniformly spaced and already eased. |
| `keys` | array | Sparse v1 authoring form: at (ms) → values per channel, with optional ease per key. Baked into frames on load. |
| `keyframes` | object | Schema 2 only. CSS selector keys (`from`, `to`, `50%`, or list `0%, 100%`) → object of CSS property declarations as string or number; accepts `animation-timing-function` per keyframe. Properties: paint (`transform` 2D/3D, `opacity`, `background-color`/`background`, `background-image` with gradients, `color`, `border-color`, `border-radius`, `box-shadow`, `filter`, `backdrop-filter`, `clip-path`), layout (`width`, `height`, `min/max-*`, `padding`/sides, `margin`/sides, `inset`/`top/right/bottom/left`, `gap`/`row-gap`/`column-gap`, `flex-basis`, `flex-grow`, `flex-shrink`, `font-size`, `border-width`), and legacy channels. `width/height/min/max` accept `"auto"`. Shorthands `padding/margin/inset/gap` are expanded. Must be a non-empty object; an unknown property or invalid value makes parsing fail with the keyframe path. |
| `animation` | object or string | Schema 2 only. Object with `duration_ms`/`duration`, `delay_ms`/`delay`, `timing_function`/`easing`, `iteration_count` (number or `"infinite"`), `direction` (`normal\|reverse\|alternate\|alternate-reverse`), `fill_mode`/`fill` (`none\|forwards\|backwards\|both`), `play_state` (`running\|paused`), `composition` (`replace\|add\|accumulate`), `timeline`/`animation_timeline` (`"scroll(nearest block)"`, `"view()"` or `{"type":"scroll","scroller":"nearest","axis":"block"}`), `range`/`animation_range` (`"entry 0% exit 100%"` or percentages), and `interpolate_size` (bool, `allow-keywords` for `auto` in width/height), or CSS shorthand string in any order (`"600ms ease-in 100ms 2 alternate both"`). CSS defaults: duration 0, delay 0, `ease`, 1 iteration, `normal`, `none`, `running`, `replace`, timeline time, range 0..1. |

Known easings (the only closed vocabulary in code, together with the channels):
`linear`; `in_quad`, `out_quad`, `in_out_quad`; `in_cubic`, `out_cubic`,
`in_out_cubic`; `in_quart`, `out_quart`, `in_out_quart`; `in_quint`,
`out_quint`, `in_out_quint`; `in_sine`, `out_sine`, `in_out_sine`;
`in_expo`, `out_expo`, `in_out_expo`; `in_circ`, `out_circ`,
`in_out_circ`; `in_back`, `out_back`, `in_out_back`; `in_elastic`,
`out_elastic`, `in_out_elastic`; `in_bounce`, `out_bounce`,
`in_out_bounce`; `spring_soft`, and `spring_snappy` (normalized damped
oscillator, with overshoot, baked at `tick_rate` density). Any
unknown name falls back to the identity. The `t` channel is the curve every
component consumes as progress. Paint channels the core understands:
`offset_x`, `offset_y`, `scale`, `opacity`, and `t`; state clips
may add their own channels that their component reads (e.g., `scale` in
`checkbox/state/check`).

Without `duration_ms`, the duration of a dense clip is derived as
(frames minus 1) divided by tick_rate, and that of a keys clip is the last key.
In schema 2 the duration comes from `animation`; `timing_function`/`easing`
accepts CSS keywords (`linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out`,
`step-start`, `step-end`), `cubic-bezier(x1,y1,x2,y2)`,
`steps(n, jump-start|jump-end|jump-none|jump-both)`, `linear()` with stops,
besides the v1 easings and `spring_soft`/`spring_snappy`. `loop` on a v2 clip
takes the top-level field or, if absent, `true` when `iteration_count` is
`infinite` or the trigger is `loop`. Full parity and limits are in
[CSS animations and transitions](../guides/css-animations.md).

## Data-driven GPU manifests

`cmake/BambooShaders.cmake` validates and embeds these formats at configure time (paths and clear errors); `ShaderSurfaceLibrary`, `PostEffectLibrary`, `SceneLibrary`, and `CanvasPresetLibrary` parse them at runtime with the same rules and reload disk changes via `poll_assets()`.

### Shader surface — `shaders/surfaces/<id>.json` + `<id>.wgsl`

| Field | Type | Required | Validation / use |
| --- | --- | --- | --- |
| `id` | string | Yes | Same as the file name, `[a-z][a-z0-9_]*`, unique. |
| `schema` | number | Yes | `1`. |
| `name`, `description`, `attribution`, `license` | string | Yes | Non-empty (attribution and license mandatory). |
| `shader` | string | No | Sibling WGSL file (default `<id>.wgsl`). |
| `entry` | object | Yes | `{"vertex":"vs_main","fragment":"fs_main"}`; both functions must exist in the WGSL. |
| `resolution_scale` | number | No | `[0.125, 4]` (default 1). |
| `alpha_mode` | string | No | `straight` (default) or `premultiplied`; React Bits shaders emit premultiplied RGB and the compositor does not multiply it twice. |
| `pointer` | object | No | `{interactive: bool, mode?: "ease"|"spring", ease?: s, enter_ease?: s, leave_ease?: s, stiffness?: number, damping?: number, substeps?: int}`. `ease`/`enter_ease`/`leave_ease` >= 0; in `spring` mode `stiffness > 0`, `damping >= 0`, `substeps` integer 1..16 (default 4). Enables pointer repaint and generic `pointer_smooth`/`pointer_vel` state. |
| `time` | object | No | `{speed?: [0,16], offset?: number, intro_ms?: [0,600000]}`. Local clock since mount; `u.time = clock * time.speed * time_speed + offset + time_offset`, `timing.z` is intro progress. |
| `state` | object | No | `{textures: [ {name, format?: "rgba16float"|"rgba8", filter?: "nearest"|"linear", wrap?: "clamp"|"repeat"|"mirror", width?/height? (1..2048) XOR width_scale?/height_scale? ((0,4]), init?: "zero"|"one"} ]}`; 1..4 unique textures. |
| `passes` | array | No | Maximum 8; requires `state`. Each pass `{unique id, target (declared texture), blend?: "none"|"alpha"|"premultiplied"|"additive", clear?: bool, entry: {vertex?, fragment}}`; the WGSL must define the entry functions. They run before the final pass (`entry`). |
| `paint_hz` | number | No | `>= 0` (default 0 = static; >0 frame rate). |
| `uniforms` | object | Yes | Key → `{type: number\|color, default, min?, max?, slot 0..15, component 0..3}`; no slot/component overlaps; hex colors with component 0; `min<=max`. Numbers are clamped to `[min,max]`; colors accept hex or theme token when overriding. The standard WGSL block (`@group(0) @binding(0)`, 448 bytes/112 floats; backwards-compatible 368/92 prefix) has `resolution/rect_size/time/scale/pointer/colors[4]/params[16]/pointer_smooth` plus `pointer_vel`, `event`, `event_state`, `drag`, and `timing`. `surface_tex`/`surface_sampler` are at bindings 1/2 and the state textures at `3..3+N-1` in `state.textures` order. See [Shader Surfaces](../guides/shader-surfaces.md). |

### Post effect — `shaders/effects/<id>/effect.json` + WGSL passes

Same common fields (`id` = folder, `schema=1`, `name/description/attribution/license`, `resolution_scale`), plus:

| Field | Type | Validation / use |
| --- | --- | --- |
| `passes` | array | Non-empty, maximum 12; each element `{shader, vertex?, fragment?}` with the existing sibling `.wgsl` and the `fn <entry>(` functions present. |
| `uniforms` | object | Same as shader surfaces (slots 0..7 in post effects, components 0..3, no overlaps, mandatory defaults). |

Each pass receives `EffectUniforms` (160 bytes: resolution, texel_size, time, scale, pads, params[8]) and bindings 1 `src_tex`, 2 sampler, 3 `input_tex`; the ping-pong executor is in `src/render/effects/custom_effect.cpp`. Override parameters are passed to `effects::make_post_effect`/`effects::post_process` or via the `effects` component (`kind: "custom"`, `custom_effect`, `custom_params` JSON).

### Scene — `scenes/<id>.json`

| Field | Type | Validation / use |
| --- | --- | --- |
| `id` | string | Same as the file name, unique. |
| `schema` | number | `1`. |
| `name`, `description` | string | Mandatory, non-empty. |
| `resolution_scale`, `paint_hz` | number | Optional; `[0.125,4]` and `>=0`. |
| `background`, `ambient {color,intensity}` | hex/object | Hex colors `#rgb/#rrggbb/#rrggbbaa`. |
| `camera` | object | `projection` `perspective\|ortho`, `fov`, `ortho_height`, `position/target/up` (3 numbers), `near`, `far`. |
| `lights` | array | `type` `directional\|point`, `direction`/`position`, `color`, `intensity`, `range`; maximum 8 are used in the shader. |
| `objects` | non-empty array | `mesh` in `quad\|cube\|plane\|sphere\|grid`, `name?`, `position/rotation/spin/scale` (3 numbers), `params[4]`, `material {kind unlit\|lit\|custom, color, metallic, roughness, emissive, fragment_wgsl?}` (custom requires `fn fs_main(`), `instances?` array of `{position,rotation,scale}`. |

### Canvas preset — `canvas/<id>.json`

| Field | Type | Validation / use |
| --- | --- | --- |
| `id`, `schema`, `name`, `description` | string/number | Same as above (`schema=1`). |
| `width`, `height`, `radius`, `paint_hz` | number | Preset size/radius/rate; `paint_hz` >= 0. |
| `commands` | non-empty array | Each command `{op, ...}`: `fill_rect`, `round_rect`, `stroke_rect`, `fill_circle`, `circle`, `fill_ellipse`, `ellipse`, `line`, `polygon`, `polyline`, `text`; optional `clip:[x,y,w,h]`, `alpha`, `fill`/`stroke` (color string or gradient `{kind:"linear",from:[x,y],to:[x,y],stops:[{offset,color}]}` / `{kind:"radial",cx,cy,radius,stops}`), `line_width`, `radius`, `closed`, `size`, `bold`, `align` (`left\|center\|right`). An unknown `op` fails with an error. |

### Attribution in components

`components/<id>/data/component.json` manifests may include the informational fields `attribution`, `license`, and `source` (used by the React Bits ported components: MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz). The central parser ignores unknown keys; tests and documentation verify that those fields exist in the five ported components.

## App identity — `app.bamboo.json`

Each application declares its identity in `assets/app.bamboo.json` (path
configurable in CMake through `bamboo_app_metadata(... MANIFEST ...)`). It is
the single source for `.desktop`, icons, metainfo, `.ico`, `.icns`, `.rc`,
`Info.plist`, and embedded identity. The C++ parser (`AppManifest.hpp`) and
CMake validation reject unknown keys and type errors; the full guide is in
[App identity and window icon](../guides/app-icon-identity.md).

| Field | Type | Required | Validation / use |
| --- | --- | --- | --- |
| `id` | string | Yes | Reverse-DNS without `.desktop`; derives `app_id`, `<id>.desktop`, `Icon=`, `WM_CLASS`, `StartupWMClass`, and AppUserModelID. |
| `name` | string | Yes | Visible name (`Name=`). |
| `comment` | string | Yes | `Comment=` and AppStream `summary`. |
| `generic_name` | string | No | `.desktop` `GenericName=`. |
| `categories` | array | No | freedesktop categories `[A-Za-z0-9-]+`. |
| `mime_types` | array | No | Unique `type/subtype` entries (`MimeType=` and `<mediatype>`). |
| `keywords` | array | No | Words without `;` (`Keywords=` and `<keyword>`). |
| `exec`, `exec_args` | string, array | No | `Exec=` command (defaults to `name`; CMake `EXEC` override) and arguments with `%F`/`%U` codes; literal `%` escapes as `%%`. |
| `actions` | object array | No | Unique `{id, name, args}`; emits `Actions=` and `[Desktop Action <id>]` groups. |
| `startup_notify`, `terminal`, `install_user_desktop` | bool | No | Named defaults `false`. |
| `version`, `license`, `homepage`, `developer_name` | string | No | Metadata for AppStream, `Info.plist`, `.rc`, and metainfo. |
| `wm_class` | string | No | Discouraged override; defaults to the last segment of `id`. |
| `icon` | object | Yes | `master` relative PNG, square, power-of-two side; optional `svg`/`symbolic` SVGs; `sizes` (default `16,24,32,48,64,128,256`); optional `name` override. |

## Next steps

- [Creating a component](../components/creating-a-component.md) — the folder contract.
- [Animations](../guides/animations.md) — how they play.
- [Animation catalog](../guides/animations-catalog.md) — the 116 clips in the tree with links and inspiration.
- [CSS animations and transitions](../guides/css-animations.md) — schema 2, timing functions, composition, transitions, and converter.
- [Layout, auto, and FLIP animations](../guides/css-layout-animations.md) — layout channels, `auto`, and paint-only layout transitions.
- [General transitions, events, and scroll timelines](../guides/css-timelines-events.md) — general runtime, callbacks, and `scroll()/view()`.
- [CSS renderer effects](../guides/css-render-effects.md) — 3D transform, filters, clip-path, and gradients.


### Instanced shader with analytic AA — `shaders/instanced_shapes.wgsl`

Shader embedded by `cmake/BambooShaders.cmake` (`assets::builtin_instanced_shapes_wgsl()`) for `bamboo::gpu::InstancedShapes` and the renderer's AA batch (`m_aa_instances`). The instance layout (`AaGpuInstance`, 240 bytes = 60 floats) and coverage contract are in `include/bamboo/gpu/InstancedShapes.hpp`; bindings: `0` resolution uniform (16 bytes), `1` read storage `array<AaInstance>`. See [Instancing with analytic AA](../guides/instanced-aa.md).
