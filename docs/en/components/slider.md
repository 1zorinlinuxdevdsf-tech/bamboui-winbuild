---
title: "Slider (slider)"
group: components
order: 200
summary: "Native BamboUI single/range slider with keyboard, wheel, ticks, formatting, state persistence and full per-part Style control."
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

> 🌐 [Leer en español](../../es/components/slider.md)

# Slider — `slider`

Native BamboUI single-value and two-thumb range slider. It is built entirely
from native `div()` / `text()` Elements (track, fill, thumb(s), focus ring,
ticks and labels), with keyboard focus, mouse drag/wheel/double-click, optional
ticks/labels/value readout/bubble, host state persistence and full per-part
BamboUI `Style` control: layered shadows, gradients, `BorderBeam`, per-corner
radii, clip paths, opacity and theme-derived light/dark defaults.

- Manifest: `components/slider/data/component.json` (id `slider`, version `0.2.0`)
- Typed API: `bamboo::slider::build(SliderProps)` and `bamboo::slider::build(SliderProps, Ui&)`
- Types/style: `include/bamboo/components/slider/SliderTypes.hpp`, `SliderStyle.hpp`
- Logic: `include/bamboo/components/slider/SliderLogic.hpp`
- Syntax helpers / state readers: `include/bamboo/components/slider/SliderSyntax.hpp`

## How it is created

The original fields (`value`, `min`, `max`, `step`, `width`, `height`,
`track_height`, `thumb_size`, `shape`, `radius`, `disabled`, `on_change`,
`orientation`) keep their names, defaults and single-slider behaviour. New
fields are additive.

### Single slider (typed)

```cpp
#include <bamboo/components/slider/SliderApi.hpp>

bamboo::slider::SliderProps props;
props.value = 40.0f;
props.min = 0.0f;
props.max = 100.0f;
props.step = 1.0f;
props.state_key = "volume";           // persists in ui.state() when Ui is passed
props.on_change = [](float next) { /* reports the next value */ };
props.on_change_start = [](float v) {};
props.on_commit = [](float v) {};
props.label = "Volume";
props.show_value = true;
props.show_value_bubble = true;
props.suffix = "%";
props.decimals = 0;

Element el = bamboo::slider::build(props, ui);
```

Without a `Ui`, `bamboo::slider::build(props)` still builds a fully styled,
draggable/keyboard-operable slider with local interaction state and typed
callbacks; it does not persist values or read focus state.

### Range slider (two thumbs)

Set `range = true`. In range mode `value` is the lower thumb and
`upper_value` is the upper thumb. Use the range callbacks (or read state).

```cpp
bamboo::slider::SliderProps band;
band.range = true;
band.value = 20.0f;
band.upper_value = 80.0f;
band.min = 0.0f;
band.max = 100.0f;
band.step = 5.0f;
band.min_separation = 10.0f;          // thumbs can never come closer than 10
band.state_key = "band";
band.on_range_change = [](float low, float high) { /* ... */ };
band.on_range_change_start = [](float low, float high) {};
band.on_range_change_end = [](float low, float high) {};
band.on_range_commit = [](float low, float high) {};
Element range = bamboo::slider::build(band, ui);
```

`value` and `upper_value` are ordered and clamped on resolve (`min > max`
swaps the bounds; `min == max` expands to `min + 1` for backwards
compatibility; `min_separation` is clamped to the range). Thumbs cannot cross:
dragging or nudging past the other thumb clamps to the configured separation
(aligned to the step grid on stepped sliders). Zero separation allows both
thumbs to meet. The fill covers the visual span between both thumbs.

Range callbacks take precedence: if `on_range_change*` is set it is called and
the corresponding single callback is not (so there are no duplicate change
events). When a range callback is absent, the single callback receives
`lower` as a fallback.

### Through the registry

The registry merges manifest defaults with your props and calls the same
builder:

```cpp
Element el = ui.components().create("slider", ui, Props{}
    .set("state_key", "volume")
    .set("value", 40.0)
    .set("label", "Volume")
    .set("show_value", true)
    .set("show_ticks", true)
    .set("ticks", "0:0,50:50,100:100")
    .set("thumb_background", "#112233")
    .set("range", true)
    .set("upper_value", 80.0));
```

Registry-created sliders integrate with `Ui::state()`, so dragging updates
state even without a typed `on_change` callback. Read it back with
`slider::slider_state_value(ui, "volume")` or
`slider::slider_state_range(ui, "band")` (or directly from `ui.state()`).
Fluent `Props` helpers are available in `SliderSyntax.hpp`:
`slider_start`, `slider_range`, `slider_state`, `slider_vertical`,
`slider_inverted`, `slider_compact`, `slider_disabled`.

## State, controlled/uncontrolled and lifecycle

### State layout

- Effective state key: `state_key`, defaulting to `"slider"` when empty.
- Single mode: `state[state_key]` is a float holding the current value.
- Range mode: `state[state_key]` is the lower value and
  `state[state_key + ".upper"]` is the upper value.
- Internal interaction keys use the root node key namespace:
  `<node_key>.prop_value`, `<node_key>.prop_upper` (last props seen for
  controlled-ish seeding), `<node_key>.active` (range active thumb 0/1),
  `<node_key>.grab` (pointer grab offset during drag) and
  `<node_key>.dragging` (press/focus visual state and gesture continuation
  across rebuilds).

State seeding follows the colour-picker pattern: on first build the prop
seeds state; when the host changes the `value` / `upper_value` prop, state
updates; while the prop stays unchanged, user edits win (uncontrolled-ish).
Changing `min` / `max` / `min_separation` clamps/orders stored values. State
lives in `Ui::state()` and survives hot reload/rebuilds. When callbacks write
their own state in response to `on_change`, the typed slider keeps working
because the unchanged prop no longer overwrites user state until the prop
itself changes.

### Callback lifecycle

Single callbacks: `on_change_start(float)`, `on_change(float)`,
`on_change_end(float)`, `on_commit(float)`. Range callbacks:
`on_range_change_start(low, high)`, `on_range_change(low, high)`,
`on_range_change_end(low, high)`, `on_range_commit(low, high)`.

- Pointer press calls `dispatch_drag_begin` → `on_change_start` (with the
  pre-change value), then each distinct value change calls `on_change` once.
  Repeating the same pointer coordinate never duplicates a change callback.
  Release calls `dispatch_drag_end` → `on_change_end` then `on_commit` once
  with the final value.
- If the press lands on a thumb, the grab offset is preserved (the value does
  not jump); clicking anywhere else on the track jumps to the clicked value.
  In range mode the nearest thumb is selected (stored as active).
- Keyboard, wheel and double-click reset are single-step gestures: if the
  value changes they fire `start` (pre-change) → `change` → `end` → `commit`
  synchronously. No callbacks fire when a key/wheel/reset produces no change.
- Standalone `input::dispatch_drag(...)` (legacy/tests) behaves as a complete
  one-shot interaction (begin + change + end + commit).
- A rebuild in the middle of a pointer drag preserves the gesture by stable
  node key: the fresh tree's callbacks finish the drag without a second
  `start` and with one `end`/`commit`.

## Interaction matrix

| Input | Enabled | Disabled |
| --- | --- | --- |
| Pointer press/drag on track/fill/thumb/overlays | Focuses root, starts a drag, selects range thumb / preserves thumb grab offset, updates value, fires lifecycle | No handlers, no focus, not draggable; cursor is arrow |
| Click on child labels/ticks/bubble/ring | Routed to root (decorative text/ticks ignore pointer; hit-testing walks to root) | Ignored |
| Keyboard while focused | Left/Down −1 step, Right/Up +1 step, Shift+Arrow = 10× coarse step, PageUp/Down = `page_step` (default 10% range rounded to step), Home/End = min/max, Tab = switch active thumb in range mode; Press and Repeat work | No `on_key` / not focusable |
| Mouse wheel over slider | `on_wheel` consumes when `wheel_enabled`; dy (fallback dx), positive increases; `wheel_step` or step (or 1% range if continuous) | No handler; wheel falls through |
| Double-click | If `reset_on_double_click`: single → `reset_value` (default midpoint snapped); range → `reset_value`/`reset_upper_value` (defaults min/max); fires lifecycle if changed | No handler |
| Hover | Per-part `hover_style` (BamboUI hover chain) plus manifest motion clips on thumb | Disabled styles, no hover style |
| Press visual | `PartStyle::press` applied while the drag gesture is active (Ui state rebuild) | `PartStyle::disabled` and `disabled_opacity` |
| Focus visual | Focus ring child visible on the focused/active thumb; `PartStyle::focus` applied when `Ui::surface_focused(key)` (root key or thumb key) | Hidden |

Notes:

- Touch has no dedicated slider gesture API; hosts that translate touch to
  pointer events use the same press/drag/release path. There is no pinch or
  multi-touch range editing.
- The slider consumes wheel events over itself when enabled to avoid scrolling
  the page while adjusting.
- The focus ring is a real child node of the active thumb (so the root keeps
  its legacy two children in single mode); it tracks the thumb when it moves.

## Geometry and behaviour

- **Thumb-centre alignment**: the track is inset by half the thumb on both
  ends. At `min` the thumb is flush with the control start and its centre
  equals the track start; at `max` its centre equals the track end. Fill edges
  align with thumb centres (single: from the min side to the value; range:
  between lower and upper thumbs).
- **Orientation**: horizontal travel is `width`; vertical travel is `height`
  (`width` is the control thickness, `track_height` the track thickness).
- **Direction**: `inverted` flips the value direction (horizontal min→right,
  vertical min→top). `rtl` mirrors horizontal sliders only (ignored for
  vertical). For horizontal, `inverted` and `rtl` together cancel back to LTR.
  Pointer mapping and keyboard increments account for the resolved direction.
- **Step**: `step > 0` snaps pointer/keyboard/wheel values to the step grid
  from `min`; `step == 0` is continuous and values stay unquantised. Gesture
  endpoints reach `min`/`max` even when `max` is not an exact step multiple.
  Explicit `reset_value` is clamped but not snapped; the default reset midpoint
  is snapped to step.
- **Thumb endpoints**: `logic::visual_fraction` returns the full-axis fraction
  of the thumb centre (including the half-thumb inset) and
  `logic::pointer_fraction` maps the core's normalized pointer coordinate
  (horizontal left→right, vertical bottom→top) to a value fraction, taking
  inset and inverted/rtl into account.
- **Labels and extras**: non-empty `label` or `show_value` reserve a top row;
  `show_value_bubble` reserves bubble space above the thumb; ticks reserve a
  bottom area (horizontal) or right area (vertical); `description` sits below.
  Root height/width grows accordingly, while the control travel stays
  `width × height`. Vertical pointer mapping compensates for the control
  offset inside the taller root.
- **Compact**: `compact = true` scales the legacy default geometry only when
  the corresponding field still equals its default (240×28 control, track 4,
  thumb 16 → 180×22, track 3, thumb 12) and scales text/tick/bubble/focus
  defaults; explicit non-default values still win.
- **Degenerate configs**: `min > max` swaps; `min == max` expands by 1 (legacy
  compatibility); negative ranges work; non-finite/invalid dimensions are
  sanitised; tiny controls clamp thumb/track sizes safely.
- **Custom shapes**: `SliderShape::Oval` uses pill radii derived from track and
  thumb size; `SliderShape::Cube` uses `radius` (or `Theme::radius_xs` when
  `radius < 0`). Per-part `PartStyle::radius/corners` and flat
  `track_radius/fill_radius/thumb_radius` override the shape radius.

## Native composition, stable keys and chaining

The slider is a native Element tree, not a bitmap or web view:

- Root node (container) sized to the resolved total box.
- Track node with a fill child.
- Thumb node(s); each thumb contains a focus inlay/ring child.
- Optional ticks container (with one mark node per tick and optional label
  nodes), label, description, value readout and value bubble nodes.

`build()` returns the actual root `Element`, so fluent methods can be chained
on it (`rounded*`, `border()`, `border_gradient()`, `border_beam()`,
`shadow()`, `shadow_add()`, `shadow_stack()`, `no_shadow()`, `bg_gradient()`,
`opacity()`, `style().clip_path`, etc.). Chaining mutates the same root node
after build and wins over root style defaults; inner parts are styled through
`SliderStyle` / manifest props.

### Stable keys

Root key: `key` if set, otherwise `state_key` (default `"slider"`). If the
derived key already exists in the current frame, a numeric suffix
(`slider.1`, `slider.2`…) is added so multiple sliders never collide in node
key space (focus/pointer capture/theming). Use distinct `state_key` values
when you also want independent persisted state.

| Part | Key (relative to root key `K`) |
| --- | --- |
| Root / control | `K` |
| Track | `K.track` |
| Fill (child of track) | `K.fill` |
| Single / lower thumb | `K.thumb` |
| Upper range thumb | `K.thumb_upper` |
| Focus ring (single/lower) | `K.thumb.focus_ring` |
| Focus ring (upper) | `K.thumb_upper.focus_ring` |
| Ticks container | `K.ticks` |
| Tick mark `i` | `K.tick.<i>` |
| Tick label `i` | `K.tick_label.<i>` |
| Label | `K.label` |
| Description | `K.description` |
| Value readout | `K.value` |
| Value bubble | `K.bubble` |
| Bubble text | `K.bubble.text` |

## Styling API

Two layers combine: flat `SliderStyle` fields (also exposed as flat manifest
props) and extended per-part `PartStyle` overrides (typed C++, plus a manifest
surface for the common extended props). Flat fields resolve first; nested
`PartStyle` fields layer on top and win. Everything defaults from
`Theme::current()`, so light and dark themes adapt without hardcoded palettes.

### Theme tokens and colours

Colour strings accept hex (`#rgb`, `#rrggbb`, `#rrggbbaa`),
`transparent`/`none`, or theme tokens: `bg`, `surface`, `surface_alt`, `fg`,
`fg_muted`, `border`, `primary`, `primary_fg`, `danger`, `success`,
`editor_bg`, `indent_guide`. Empty or invalid strings fall back to the
theme-derived default for that part. `Theme::current()` is read at build; call
`logic::resolve_style(style, theme, compact, track_height, thumb_size, shape,
radius)` directly to test theme resolution.

### Parts and defaults

| Part | Typed style | Manifest flat fields | Default (theme-derived) |
| --- | --- | --- | --- |
| Root | `style.root` | `root_*` extended | transparent, no border, radius 0 |
| Track | `style.track` | `track_background/border_color/border_width/radius` + `track_*` extended | `surface_alt` bg, `border` border, width 0, shape radius |
| Fill | `style.fill` | `fill_background/border_color/border_width/radius` + `fill_*` extended | `primary` bg, transparent border, width 0, track radius |
| Thumb (single + range lower) | `style.thumb` | `thumb_background/border_color/border_width/radius` + `thumb_*` extended | `fg` bg, `border` 1px border, shape radius; hover border `primary`; press bg/border `primary` |
| Upper range thumb | `style.thumb_upper` | `thumb_upper_*` extended | inherits thumb base + states, explicit fields override |
| Focus ring | `style.focus_ring` | `focus_ring_border_color/width/offset/radius` + `focus_ring_*` extended | `primary` border, width 2 (compact 1.5), offset 3 (compact 2), radius thumb radius + offset |
| Ticks | `style.ticks` | `tick_color/thickness/length/gap` + `ticks_*` extended | `fg_muted`, thickness 2 (compact 1.5), length 6 (compact 4), gap 3 (compact 2) |
| Tick labels | `style.tick_labels` | `tick_label_color/font_size/gap` + `tick_labels_*` extended | `fg_muted`, font 11 (compact 9), gap 3 (compact 2) |
| Label | `style.label` | `label_color/font_size/gap` + `label_*` extended | `fg`, font 13 (compact 11), gap 4 (compact 3) |
| Description | `style.description` | `description_color/font_size/gap` + `description_*` extended | `fg_muted`, font 11 (compact 10), gap 3 (compact 2) |
| Value readout | `style.value` | `value_color/font_size/gap` + `value_*` extended | `fg`, font 12 (compact 11), gap 8 (compact 6) |
| Value bubble | `style.bubble` | `bubble_background/border_color/text_color/border_width/radius/padding_x/padding_y/font_size/gap` + `bubble_*` extended | `surface` bg, `border` border 1px, `fg` text, radius `Theme::radius_xs`, padding 8×4 (compact 6×3), font 12 (compact 10), gap 6 (compact 4) |
| Disabled | `style.disabled_opacity` + each part's `disabled` state | `disabled_opacity`, `thumb_*` etc. | root opacity multiplied by 0.55 |

### `PartStyle` / `PartPaint` fields

Each `PartStyle` has base fields plus `hover`, `press`, `disabled` and `focus`
state paints. State paints only override explicitly set fields:

- Colours: `background`, `border_color`, `text_color` (empty = inherit/theme).
- `border_width`, `radius` (uniform sentinel `-1`) and `corners`
  (`CornerRadii{tl,tr,br,bl}`, negative inherits the materialised radius).
- Shadows: `shadow_layers` (`std::optional<std::vector<ShadowLayer>>`; engaged
  empty vector = explicitly none), `shadow` (single layer), `shadow_preset`
  (`Inherit/Off/Sm/Md/Lg`). Precedence: `shadow_layers` > `shadow` >
  `shadow_preset` > default (none). Up to `kMaxShadowLayers` (4) layers;
  transparent layer colours resolve from `Theme::shadow_color`.
- Gradients: `border_gradient` and `background_gradient` are `GradientStyle`
  (2–4 `GradientStopStyle{color, position}` stops + angle; invalid stops
  skipped; fewer than 2 valid stops disables it). Typed helpers:
  `gradient_stop`, `make_gradient(2/3/4 stops, angle)`. A valid base border
  gradient auto-resolves border width to 1 when its width is still the `-1`
  sentinel; explicit `0` keeps it off.
- `beam`: engaged `std::optional<BorderBeam>` sets
  `Style::effect.kind = BorderBeam` + parameters. BamboUI has no CSS outline;
  use borders, border gradients or beams for rings/halos.
- `opacity`: `std::optional<float>` clamped 0..1 (root disabled opacity
  multiplies).
- `clip_path`: `std::optional<ClipPath>` (inset/circle/ellipse/polygon).
  BamboUI has no fluent `Element::clip_path` method; assign
  `element.style().clip_path` or use this field.

State application rules:

- `disabled`: base + `disabled` state; root opacity ×= `disabled_opacity`;
  no hover/press/focus states.
- `focus`: applied when the slider surface is focused
  (`Ui::surface_focused(node_key)`). The focus ring is opacity 0 unless focused
  on the active thumb. Without `Ui` no focus state is known at build time.
- `press`: applied while the drag gesture is active (state key
  `<node_key>.dragging`, which triggers a rebuild in a Ui host). Press layers
  over focus; hover style includes press so press stays visible while hovered.
  Without `Ui` press visuals are not rebuilt dynamically.
- `hover`: applied as BamboUI `hover_style` on each part node (per-part hover
  over that node); switch on a part via `PartStyle::hover`. Disabled skips it.
- `thumb_upper` inherits the resolved `thumb` base and states; explicit
  `thumb_upper` fields override.

### Cascade and precedence

1. Theme + compact defaults (`logic::resolve_style`).
2. Flat `SliderStyle` fields (and matching flat manifest props).
3. Nested `PartStyle` base fields, then state fields (`disabled > press >
   focus`; hover via `hover_style`).
4. Caller chaining on the returned root `Element` wins for root properties.

Typed-only features (not all exposed as individual manifest props): typed
callbacks/`format_value`, `SliderTick` vector construction, `PartStyle`
interaction states (`hover`/`press`/`disabled`/`focus`; manifest exposes flat
`thumb_hover_*`/`thumb_press_*` and `disabled_opacity`), multi-layer shadow
stacks and `ShadowLayer::spread_x/y/intensity/opacity`, `clip_path`, 4-stop
gradients with explicit stop positions, root/value/text base paint fields for
some parts beyond the flat colours listed above. Manifest extended props
support corners, one custom shadow layer or shadow preset, 2–3 stops for
border/background gradients, opacity and full `BorderBeam` parameters for every
part prefix (`root`, `track`, `fill`, `thumb`, `thumb_upper`, `ticks`,
`tick_labels`, `label`, `description`, `value`, `bubble`, `focus_ring`).

## Formatting, ticks, labels and value display

- Formatting priority: `format_value(float) -> std::string` callback >
  `value_format` printf-style (e.g. `"%.1f"`) > `decimals` (`-1` auto from
  step, `0..9` explicit). `prefix` and `suffix` wrap the formatted text.
  Auto decimals strips trailing zeros; explicit decimals preserve them.
  Formatting applies to readouts, bubbles and formatted tick labels.
- `show_ticks = true` with empty `ticks` auto-generates 5 marks (or
  `tick_count` marks) from min to max inclusive. `ticks` (or manifest CSV
  `"0,25,50"` / `"0:Min,50:Half,100:Max"`) draws custom marks even when
  `show_ticks` is false. Non-empty tick labels always render;
  `show_tick_labels` also formats unlabeled ticks.
- `label` / `description` render visible text (also used as accessible naming
  context for sighted users). `aria_label` is stored metadata for hosts; it is
  not rendered.
- `show_value` adds a static formatted readout (top row). `show_value_bubble`
  adds a bubble tracking the active thumb; in range mode readout/bubble show
  "lower - upper".

## Accessibility and limits

BamboUI has **no native screen-reader/accessibility tree** (no ARIA/UI
Automation bridge). The slider provides keyboard operation, visible focus
ring, disabled state semantics, visual label/description/readout/bubble and
`aria_label` metadata for hosts, but it does not announce itself to OS screen
readers and there is no built-in tab-order traversal between controls. A host
can call `Ui::request_focus(node_key)` to focus the slider surface; when no
focusable key has focus (the root key, or for individual thumbs `<root>.thumb`
and `<root>.thumb_upper`), key events are not delivered to the slider. In range
mode Tab/Shift+Tab while the slider is focused switches the active thumb; it
does not move focus to another widget. `aria_label` is not exposed through an
accessibility API until the host does so. Touch/multi-touch gestures are not
implemented beyond host pointer-event translation.

## Bound animations

- Role `state` → clip `slider/state/thumb_glide` (consumed with
  `ui.anim().step("slider", "state", fraction)`; headless/inert hosts land on
  the final position).
- Role `hover_thumb` → clip `slider/feedback/thumb_hover` (attached to each
  thumb via `anim::motion_hover`).
- Role `press_thumb` → clip `slider/feedback/thumb_press` (attached to each
  thumb via `anim::motion_press`).

These are manifest data: changing them hot-reloads with the window open.
Motion clips are additive to `SliderStyle` (`hover_style`/press/focus); they
do not conflict with the new interaction callbacks. Full catalog and
inspiration: [Animation catalog](../guides/animations-catalog.md) and
[animations guide](../guides/animations.md).

## Manifest props

Every prop from `components/slider/data/component.json` with its exact type
and default. Empty strings/`""` and `-1` are sentinel defaults resolved against
theme/compact; `inherit`/`""` for shadow presets means no override. Props are a
flat surface; callbacks and `format_value` are typed-only.

| Prop | Type | Default |
| --- | --- | --- |
| `value` | number | `0` |
| `min` | number | `0` |
| `max` | number | `100` |
| `step` | number | `1` |
| `width` | number | `240` |
| `height` | number | `28` |
| `track_height` | number | `4` |
| `thumb_size` | number | `16` |
| `shape` | string | `"oval"` |
| `orientation` | string | `"horizontal"` |
| `radius` | number | `-1` |
| `disabled` | boolean | `false` |
| `state_key` | string | `"slider"` |
| `key` | string | `""` |
| `range` | boolean | `false` |
| `upper_value` | number | `100` |
| `min_separation` | number | `0` |
| `inverted` | boolean | `false` |
| `rtl` | boolean | `false` |
| `compact` | boolean | `false` |
| `show_ticks` | boolean | `false` |
| `ticks` | string | `""` |
| `tick_count` | number | `0` |
| `show_tick_labels` | boolean | `false` |
| `label` | string | `""` |
| `description` | string | `""` |
| `show_value` | boolean | `false` |
| `show_value_bubble` | boolean | `false` |
| `aria_label` | string | `""` |
| `value_format` | string | `""` |
| `decimals` | number | `-1` |
| `prefix` | string | `""` |
| `suffix` | string | `""` |
| `reset_value` | string | `""` |
| `reset_upper_value` | string | `""` |
| `reset_on_double_click` | boolean | `true` |
| `wheel_enabled` | boolean | `true` |
| `wheel_step` | number | `0` |
| `page_step` | number | `0` |
| `focusable` | boolean | `true` |
| `track_background` | string | `""` |
| `track_border_color` | string | `""` |
| `track_border_width` | number | `-1` |
| `track_radius` | number | `-1` |
| `fill_background` | string | `""` |
| `fill_border_color` | string | `""` |
| `fill_border_width` | number | `-1` |
| `fill_radius` | number | `-1` |
| `thumb_background` | string | `""` |
| `thumb_border_color` | string | `""` |
| `thumb_border_width` | number | `-1` |
| `thumb_radius` | number | `-1` |
| `thumb_hover_background` | string | `""` |
| `thumb_hover_border_color` | string | `""` |
| `thumb_press_background` | string | `""` |
| `thumb_press_border_color` | string | `""` |
| `focus_ring_border_color` | string | `""` |
| `focus_ring_width` | number | `-1` |
| `focus_ring_offset` | number | `-1` |
| `focus_ring_radius` | number | `-1` |
| `tick_color` | string | `""` |
| `tick_thickness` | number | `-1` |
| `tick_length` | number | `-1` |
| `tick_gap` | number | `-1` |
| `tick_label_color` | string | `""` |
| `tick_label_font_size` | number | `-1` |
| `tick_label_gap` | number | `-1` |
| `label_color` | string | `""` |
| `label_font_size` | number | `-1` |
| `label_gap` | number | `-1` |
| `description_color` | string | `""` |
| `description_font_size` | number | `-1` |
| `description_gap` | number | `-1` |
| `value_color` | string | `""` |
| `value_font_size` | number | `-1` |
| `value_gap` | number | `-1` |
| `bubble_background` | string | `""` |
| `bubble_border_color` | string | `""` |
| `bubble_text_color` | string | `""` |
| `bubble_border_width` | number | `-1` |
| `bubble_radius` | number | `-1` |
| `bubble_padding_x` | number | `-1` |
| `bubble_padding_y` | number | `-1` |
| `bubble_font_size` | number | `-1` |
| `bubble_gap` | number | `-1` |
| `disabled_opacity` | number | `-1` |
| `root_radius_tl` | number | `-1` |
| `root_radius_tr` | number | `-1` |
| `root_radius_br` | number | `-1` |
| `root_radius_bl` | number | `-1` |
| `root_shadow_preset` | string | `""` |
| `root_shadow_dx` | number | `0` |
| `root_shadow_dy` | number | `6` |
| `root_shadow_blur` | number | `14` |
| `root_shadow_spread` | number | `0` |
| `root_shadow_color` | string | `""` |
| `root_border_gradient_from` | string | `""` |
| `root_border_gradient_mid` | string | `""` |
| `root_border_gradient_to` | string | `""` |
| `root_border_gradient_angle` | number | `0` |
| `root_bg_gradient_from` | string | `""` |
| `root_bg_gradient_mid` | string | `""` |
| `root_bg_gradient_to` | string | `""` |
| `root_bg_gradient_angle` | number | `0` |
| `root_opacity` | number | `-1` |
| `root_border_beam` | boolean | `false` |
| `root_border_beam_width` | number | `-1` |
| `root_border_beam_glow` | number | `-1` |
| `root_border_beam_glow_strength` | number | `-1` |
| `root_border_beam_speed` | number | `-1` |
| `root_border_beam_angle` | number | `0` |
| `root_border_beam_softness` | number | `-1` |
| `root_border_beam_beam` | number | `-1` |
| `root_border_beam_from` | string | `""` |
| `root_border_beam_to` | string | `""` |
| `track_radius_tl` | number | `-1` |
| `track_radius_tr` | number | `-1` |
| `track_radius_br` | number | `-1` |
| `track_radius_bl` | number | `-1` |
| `track_shadow_preset` | string | `""` |
| `track_shadow_dx` | number | `0` |
| `track_shadow_dy` | number | `6` |
| `track_shadow_blur` | number | `14` |
| `track_shadow_spread` | number | `0` |
| `track_shadow_color` | string | `""` |
| `track_border_gradient_from` | string | `""` |
| `track_border_gradient_mid` | string | `""` |
| `track_border_gradient_to` | string | `""` |
| `track_border_gradient_angle` | number | `0` |
| `track_bg_gradient_from` | string | `""` |
| `track_bg_gradient_mid` | string | `""` |
| `track_bg_gradient_to` | string | `""` |
| `track_bg_gradient_angle` | number | `0` |
| `track_opacity` | number | `-1` |
| `track_border_beam` | boolean | `false` |
| `track_border_beam_width` | number | `-1` |
| `track_border_beam_glow` | number | `-1` |
| `track_border_beam_glow_strength` | number | `-1` |
| `track_border_beam_speed` | number | `-1` |
| `track_border_beam_angle` | number | `0` |
| `track_border_beam_softness` | number | `-1` |
| `track_border_beam_beam` | number | `-1` |
| `track_border_beam_from` | string | `""` |
| `track_border_beam_to` | string | `""` |
| `fill_radius_tl` | number | `-1` |
| `fill_radius_tr` | number | `-1` |
| `fill_radius_br` | number | `-1` |
| `fill_radius_bl` | number | `-1` |
| `fill_shadow_preset` | string | `""` |
| `fill_shadow_dx` | number | `0` |
| `fill_shadow_dy` | number | `6` |
| `fill_shadow_blur` | number | `14` |
| `fill_shadow_spread` | number | `0` |
| `fill_shadow_color` | string | `""` |
| `fill_border_gradient_from` | string | `""` |
| `fill_border_gradient_mid` | string | `""` |
| `fill_border_gradient_to` | string | `""` |
| `fill_border_gradient_angle` | number | `0` |
| `fill_bg_gradient_from` | string | `""` |
| `fill_bg_gradient_mid` | string | `""` |
| `fill_bg_gradient_to` | string | `""` |
| `fill_bg_gradient_angle` | number | `0` |
| `fill_opacity` | number | `-1` |
| `fill_border_beam` | boolean | `false` |
| `fill_border_beam_width` | number | `-1` |
| `fill_border_beam_glow` | number | `-1` |
| `fill_border_beam_glow_strength` | number | `-1` |
| `fill_border_beam_speed` | number | `-1` |
| `fill_border_beam_angle` | number | `0` |
| `fill_border_beam_softness` | number | `-1` |
| `fill_border_beam_beam` | number | `-1` |
| `fill_border_beam_from` | string | `""` |
| `fill_border_beam_to` | string | `""` |
| `thumb_radius_tl` | number | `-1` |
| `thumb_radius_tr` | number | `-1` |
| `thumb_radius_br` | number | `-1` |
| `thumb_radius_bl` | number | `-1` |
| `thumb_shadow_preset` | string | `""` |
| `thumb_shadow_dx` | number | `0` |
| `thumb_shadow_dy` | number | `6` |
| `thumb_shadow_blur` | number | `14` |
| `thumb_shadow_spread` | number | `0` |
| `thumb_shadow_color` | string | `""` |
| `thumb_border_gradient_from` | string | `""` |
| `thumb_border_gradient_mid` | string | `""` |
| `thumb_border_gradient_to` | string | `""` |
| `thumb_border_gradient_angle` | number | `0` |
| `thumb_bg_gradient_from` | string | `""` |
| `thumb_bg_gradient_mid` | string | `""` |
| `thumb_bg_gradient_to` | string | `""` |
| `thumb_bg_gradient_angle` | number | `0` |
| `thumb_opacity` | number | `-1` |
| `thumb_border_beam` | boolean | `false` |
| `thumb_border_beam_width` | number | `-1` |
| `thumb_border_beam_glow` | number | `-1` |
| `thumb_border_beam_glow_strength` | number | `-1` |
| `thumb_border_beam_speed` | number | `-1` |
| `thumb_border_beam_angle` | number | `0` |
| `thumb_border_beam_softness` | number | `-1` |
| `thumb_border_beam_beam` | number | `-1` |
| `thumb_border_beam_from` | string | `""` |
| `thumb_border_beam_to` | string | `""` |
| `thumb_upper_radius_tl` | number | `-1` |
| `thumb_upper_radius_tr` | number | `-1` |
| `thumb_upper_radius_br` | number | `-1` |
| `thumb_upper_radius_bl` | number | `-1` |
| `thumb_upper_shadow_preset` | string | `""` |
| `thumb_upper_shadow_dx` | number | `0` |
| `thumb_upper_shadow_dy` | number | `6` |
| `thumb_upper_shadow_blur` | number | `14` |
| `thumb_upper_shadow_spread` | number | `0` |
| `thumb_upper_shadow_color` | string | `""` |
| `thumb_upper_border_gradient_from` | string | `""` |
| `thumb_upper_border_gradient_mid` | string | `""` |
| `thumb_upper_border_gradient_to` | string | `""` |
| `thumb_upper_border_gradient_angle` | number | `0` |
| `thumb_upper_bg_gradient_from` | string | `""` |
| `thumb_upper_bg_gradient_mid` | string | `""` |
| `thumb_upper_bg_gradient_to` | string | `""` |
| `thumb_upper_bg_gradient_angle` | number | `0` |
| `thumb_upper_opacity` | number | `-1` |
| `thumb_upper_border_beam` | boolean | `false` |
| `thumb_upper_border_beam_width` | number | `-1` |
| `thumb_upper_border_beam_glow` | number | `-1` |
| `thumb_upper_border_beam_glow_strength` | number | `-1` |
| `thumb_upper_border_beam_speed` | number | `-1` |
| `thumb_upper_border_beam_angle` | number | `0` |
| `thumb_upper_border_beam_softness` | number | `-1` |
| `thumb_upper_border_beam_beam` | number | `-1` |
| `thumb_upper_border_beam_from` | string | `""` |
| `thumb_upper_border_beam_to` | string | `""` |
| `ticks_radius_tl` | number | `-1` |
| `ticks_radius_tr` | number | `-1` |
| `ticks_radius_br` | number | `-1` |
| `ticks_radius_bl` | number | `-1` |
| `ticks_shadow_preset` | string | `""` |
| `ticks_shadow_dx` | number | `0` |
| `ticks_shadow_dy` | number | `6` |
| `ticks_shadow_blur` | number | `14` |
| `ticks_shadow_spread` | number | `0` |
| `ticks_shadow_color` | string | `""` |
| `ticks_border_gradient_from` | string | `""` |
| `ticks_border_gradient_mid` | string | `""` |
| `ticks_border_gradient_to` | string | `""` |
| `ticks_border_gradient_angle` | number | `0` |
| `ticks_bg_gradient_from` | string | `""` |
| `ticks_bg_gradient_mid` | string | `""` |
| `ticks_bg_gradient_to` | string | `""` |
| `ticks_bg_gradient_angle` | number | `0` |
| `ticks_opacity` | number | `-1` |
| `ticks_border_beam` | boolean | `false` |
| `ticks_border_beam_width` | number | `-1` |
| `ticks_border_beam_glow` | number | `-1` |
| `ticks_border_beam_glow_strength` | number | `-1` |
| `ticks_border_beam_speed` | number | `-1` |
| `ticks_border_beam_angle` | number | `0` |
| `ticks_border_beam_softness` | number | `-1` |
| `ticks_border_beam_beam` | number | `-1` |
| `ticks_border_beam_from` | string | `""` |
| `ticks_border_beam_to` | string | `""` |
| `tick_labels_radius_tl` | number | `-1` |
| `tick_labels_radius_tr` | number | `-1` |
| `tick_labels_radius_br` | number | `-1` |
| `tick_labels_radius_bl` | number | `-1` |
| `tick_labels_shadow_preset` | string | `""` |
| `tick_labels_shadow_dx` | number | `0` |
| `tick_labels_shadow_dy` | number | `6` |
| `tick_labels_shadow_blur` | number | `14` |
| `tick_labels_shadow_spread` | number | `0` |
| `tick_labels_shadow_color` | string | `""` |
| `tick_labels_border_gradient_from` | string | `""` |
| `tick_labels_border_gradient_mid` | string | `""` |
| `tick_labels_border_gradient_to` | string | `""` |
| `tick_labels_border_gradient_angle` | number | `0` |
| `tick_labels_bg_gradient_from` | string | `""` |
| `tick_labels_bg_gradient_mid` | string | `""` |
| `tick_labels_bg_gradient_to` | string | `""` |
| `tick_labels_bg_gradient_angle` | number | `0` |
| `tick_labels_opacity` | number | `-1` |
| `tick_labels_border_beam` | boolean | `false` |
| `tick_labels_border_beam_width` | number | `-1` |
| `tick_labels_border_beam_glow` | number | `-1` |
| `tick_labels_border_beam_glow_strength` | number | `-1` |
| `tick_labels_border_beam_speed` | number | `-1` |
| `tick_labels_border_beam_angle` | number | `0` |
| `tick_labels_border_beam_softness` | number | `-1` |
| `tick_labels_border_beam_beam` | number | `-1` |
| `tick_labels_border_beam_from` | string | `""` |
| `tick_labels_border_beam_to` | string | `""` |
| `label_radius_tl` | number | `-1` |
| `label_radius_tr` | number | `-1` |
| `label_radius_br` | number | `-1` |
| `label_radius_bl` | number | `-1` |
| `label_shadow_preset` | string | `""` |
| `label_shadow_dx` | number | `0` |
| `label_shadow_dy` | number | `6` |
| `label_shadow_blur` | number | `14` |
| `label_shadow_spread` | number | `0` |
| `label_shadow_color` | string | `""` |
| `label_border_gradient_from` | string | `""` |
| `label_border_gradient_mid` | string | `""` |
| `label_border_gradient_to` | string | `""` |
| `label_border_gradient_angle` | number | `0` |
| `label_bg_gradient_from` | string | `""` |
| `label_bg_gradient_mid` | string | `""` |
| `label_bg_gradient_to` | string | `""` |
| `label_bg_gradient_angle` | number | `0` |
| `label_opacity` | number | `-1` |
| `label_border_beam` | boolean | `false` |
| `label_border_beam_width` | number | `-1` |
| `label_border_beam_glow` | number | `-1` |
| `label_border_beam_glow_strength` | number | `-1` |
| `label_border_beam_speed` | number | `-1` |
| `label_border_beam_angle` | number | `0` |
| `label_border_beam_softness` | number | `-1` |
| `label_border_beam_beam` | number | `-1` |
| `label_border_beam_from` | string | `""` |
| `label_border_beam_to` | string | `""` |
| `description_radius_tl` | number | `-1` |
| `description_radius_tr` | number | `-1` |
| `description_radius_br` | number | `-1` |
| `description_radius_bl` | number | `-1` |
| `description_shadow_preset` | string | `""` |
| `description_shadow_dx` | number | `0` |
| `description_shadow_dy` | number | `6` |
| `description_shadow_blur` | number | `14` |
| `description_shadow_spread` | number | `0` |
| `description_shadow_color` | string | `""` |
| `description_border_gradient_from` | string | `""` |
| `description_border_gradient_mid` | string | `""` |
| `description_border_gradient_to` | string | `""` |
| `description_border_gradient_angle` | number | `0` |
| `description_bg_gradient_from` | string | `""` |
| `description_bg_gradient_mid` | string | `""` |
| `description_bg_gradient_to` | string | `""` |
| `description_bg_gradient_angle` | number | `0` |
| `description_opacity` | number | `-1` |
| `description_border_beam` | boolean | `false` |
| `description_border_beam_width` | number | `-1` |
| `description_border_beam_glow` | number | `-1` |
| `description_border_beam_glow_strength` | number | `-1` |
| `description_border_beam_speed` | number | `-1` |
| `description_border_beam_angle` | number | `0` |
| `description_border_beam_softness` | number | `-1` |
| `description_border_beam_beam` | number | `-1` |
| `description_border_beam_from` | string | `""` |
| `description_border_beam_to` | string | `""` |
| `value_radius_tl` | number | `-1` |
| `value_radius_tr` | number | `-1` |
| `value_radius_br` | number | `-1` |
| `value_radius_bl` | number | `-1` |
| `value_shadow_preset` | string | `""` |
| `value_shadow_dx` | number | `0` |
| `value_shadow_dy` | number | `6` |
| `value_shadow_blur` | number | `14` |
| `value_shadow_spread` | number | `0` |
| `value_shadow_color` | string | `""` |
| `value_border_gradient_from` | string | `""` |
| `value_border_gradient_mid` | string | `""` |
| `value_border_gradient_to` | string | `""` |
| `value_border_gradient_angle` | number | `0` |
| `value_bg_gradient_from` | string | `""` |
| `value_bg_gradient_mid` | string | `""` |
| `value_bg_gradient_to` | string | `""` |
| `value_bg_gradient_angle` | number | `0` |
| `value_opacity` | number | `-1` |
| `value_border_beam` | boolean | `false` |
| `value_border_beam_width` | number | `-1` |
| `value_border_beam_glow` | number | `-1` |
| `value_border_beam_glow_strength` | number | `-1` |
| `value_border_beam_speed` | number | `-1` |
| `value_border_beam_angle` | number | `0` |
| `value_border_beam_softness` | number | `-1` |
| `value_border_beam_beam` | number | `-1` |
| `value_border_beam_from` | string | `""` |
| `value_border_beam_to` | string | `""` |
| `bubble_radius_tl` | number | `-1` |
| `bubble_radius_tr` | number | `-1` |
| `bubble_radius_br` | number | `-1` |
| `bubble_radius_bl` | number | `-1` |
| `bubble_shadow_preset` | string | `""` |
| `bubble_shadow_dx` | number | `0` |
| `bubble_shadow_dy` | number | `6` |
| `bubble_shadow_blur` | number | `14` |
| `bubble_shadow_spread` | number | `0` |
| `bubble_shadow_color` | string | `""` |
| `bubble_border_gradient_from` | string | `""` |
| `bubble_border_gradient_mid` | string | `""` |
| `bubble_border_gradient_to` | string | `""` |
| `bubble_border_gradient_angle` | number | `0` |
| `bubble_bg_gradient_from` | string | `""` |
| `bubble_bg_gradient_mid` | string | `""` |
| `bubble_bg_gradient_to` | string | `""` |
| `bubble_bg_gradient_angle` | number | `0` |
| `bubble_opacity` | number | `-1` |
| `bubble_border_beam` | boolean | `false` |
| `bubble_border_beam_width` | number | `-1` |
| `bubble_border_beam_glow` | number | `-1` |
| `bubble_border_beam_glow_strength` | number | `-1` |
| `bubble_border_beam_speed` | number | `-1` |
| `bubble_border_beam_angle` | number | `0` |
| `bubble_border_beam_softness` | number | `-1` |
| `bubble_border_beam_beam` | number | `-1` |
| `bubble_border_beam_from` | string | `""` |
| `bubble_border_beam_to` | string | `""` |
| `focus_ring_radius_tl` | number | `-1` |
| `focus_ring_radius_tr` | number | `-1` |
| `focus_ring_radius_br` | number | `-1` |
| `focus_ring_radius_bl` | number | `-1` |
| `focus_ring_shadow_preset` | string | `""` |
| `focus_ring_shadow_dx` | number | `0` |
| `focus_ring_shadow_dy` | number | `6` |
| `focus_ring_shadow_blur` | number | `14` |
| `focus_ring_shadow_spread` | number | `0` |
| `focus_ring_shadow_color` | string | `""` |
| `focus_ring_border_gradient_from` | string | `""` |
| `focus_ring_border_gradient_mid` | string | `""` |
| `focus_ring_border_gradient_to` | string | `""` |
| `focus_ring_border_gradient_angle` | number | `0` |
| `focus_ring_bg_gradient_from` | string | `""` |
| `focus_ring_bg_gradient_mid` | string | `""` |
| `focus_ring_bg_gradient_to` | string | `""` |
| `focus_ring_bg_gradient_angle` | number | `0` |
| `focus_ring_opacity` | number | `-1` |
| `focus_ring_border_beam` | boolean | `false` |
| `focus_ring_border_beam_width` | number | `-1` |
| `focus_ring_border_beam_glow` | number | `-1` |
| `focus_ring_border_beam_glow_strength` | number | `-1` |
| `focus_ring_border_beam_speed` | number | `-1` |
| `focus_ring_border_beam_angle` | number | `0` |
| `focus_ring_border_beam_softness` | number | `-1` |
| `focus_ring_border_beam_beam` | number | `-1` |
| `focus_ring_border_beam_from` | string | `""` |
| `focus_ring_border_beam_to` | string | `""` |

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
- [Color Picker](colorpicker.md) (same per-part styling model)
- [Animations guide](../guides/animations.md)
