---
title: "Color Picker (colorpicker)"
group: components
order: 50
summary: "Native BamboUI HSV colour picker with full per-part Style control: layered shadows, border gradients, beams and per-corner radii."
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

> 🌐 [Leer en español](../../es/components/colorpicker.md)

# Color Picker — `colorpicker`

Native BamboUI HSV colour picker: saturation/value gradient field, hue ramp,
optional alpha slider, editable hex field with a real copy-to-clipboard button,
optional preview strip and customizable preset swatches. It is built entirely
from native BamboUI Elements and SDF paint primitives (no HTML, WebView or
bitmap asset), and every part exposes the BamboUI [`Style`](../guides/shadows.md)
toolbox: layered `ShadowLayer` shadows, border gradients, animated
`BorderBeam` rings, per-corner radii, background gradients, opacity,
`ClipPath` and theme-token colours. Every colour default comes from
[`Theme` tokens](../reference/cpp-api.md) (dark or light), never from a
hardcoded Discord/Tailwind blue palette.

- Manifest: `components/colorpicker/data/component.json` (id `colorpicker`, version `0.1.0`)
- Typed API: `bamboo::colorpicker::build(ui, props)`
- Types/style: `include/bamboo/components/colorpicker/ColorPickerTypes.hpp`
- Logic/theme resolution: `include/bamboo/components/colorpicker/ColorPickerLogic.hpp`
- Syntax helpers: `include/bamboo/components/colorpicker/ColorPickerSyntax.hpp`

## How it is created

It needs `Ui` because the selected colour, HSV channels and alpha live in the
host under `state_key`.

Typed API:

```cpp
#include <bamboo/components/colorpicker/ColorPickerApi.hpp>

bamboo::colorpicker::ColorPickerProps props;
props.value = "#808080";        // neutral default, initial or controlled-ish
props.width = 280;
props.show_alpha = true;        // alpha slider opt-in
props.show_presets = true;
props.show_gradient = true;     // SV canvas
props.show_hue_slider = true;   // hue ramp
props.show_hex = true;          // editable hex row
props.show_copy = true;         // real copy-to-clipboard button
props.show_preview = false;     // optional preview strip
props.presets = {"#ffffff", "#e7e5e4", "#8a9a6b", "#1c1917"};
props.state_key = "accent_color";

Element el = bamboo::colorpicker::build(ui, props);
```

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("colorpicker", ui, Props{}
    .set("state_key", "accent_color")
    .set("value", "#808080")
    .set("show_alpha", true)
    .set("show_preview", true)
    .set("presets", "#ffffff, #e7e5e4, #8a9a6b, #1c1917"));
```

## Native BamboUI Element composition and styling

The picker is **not** an HTML widget, a browser view or a bitmap. It is a tree
of native BamboUI `Element` nodes:

- `div()` containers, flex/grid layout and clipped rounded SDF boxes.
- `text()` nodes for the `#` prefix and the editable hex digits (with the core
  editable/IME text pipeline).
- An inline `icon_svg()` copy glyph (`kCopySvg`).
- SDF gradients, borders, rounded rectangles, and the checkerboard painted
  from child rects.

Because every node carries a real BamboUI `Style`, the colour picker accepts
BamboUI styling directly. `build()` returns the root `Element` handle of the
actual panel node (keyed `state_key`), not a wrapper, so fluent `Element`
methods like `.rounded*()`, `.border()`, `.border_gradient()`, `.border_beam()`,
`.shadow()`, `.shadow_add()`, `.shadow_stack()`, `.no_shadow()`, `.bg_gradient()`,
`.opacity()` and `.hover_style()` can be chained on the returned value.

`Style` also has fields without a dedicated fluent helper (for example
`Style::clip_path`, `Style::filter`, `Style::backdrop_filter` and `Style::effect`).
Use `element.style()` to set those directly, or the `ColorPickerStyle` /
`PartStyle` fields documented below for inner sections. There is no
`Element::clip_path(...)` fluent method in this tree: assign
`element.style().clip_path = ...` (or `PartStyle::clip_path` for a picker part).

### BamboUI equivalents for CSS outline and related properties

BamboUI has **no CSS `outline` property** (and no `outline-offset`). Use these
real BamboUI Style features instead:

| CSS-like need | Real BamboUI API / colorpicker field | Notes |
| --- | --- | --- |
| Uniform / per-corner radius | `Element::rounded/rounded_tl/rounded_tr/rounded_br/rounded_bl`, `Style::radius` (`Radius4`), flat `*_radius` + `*_radius_tl/tr/br/bl`, `PartStyle::corners` | Shadows and borders take the node's resolved `Radius4` silhouette. |
| Solid border | `Element::border(width, Color)`, `Style::border_width/border_color`, flat `*_border_color/*_border_width`, `gradient_border_*`, `copy_border_*` | Border needs width > 0 to paint. |
| Border gradient | `Element::border_gradient(from, to, angle)` / `(from, mid, to, angle)` / `({stops}, angle)` / `(BorderGradient)`, `PartStyle::border_gradient`, manifest `*_border_gradient_*` | Linear RGBA ramp along the border ring; 2–4 stops typed, 2–3 stops manifest. |
| CSS `outline` / ring / glow | **No CSS outline.** Use a solid `border`, a `border_gradient`, or `BorderBeam` (`Element::border_beam(BorderBeam)`, `PartStyle::beam`, manifest `*_border_beam*`) | `BorderBeam` draws an animated conic ring plus optional outer glow over the node's paint. There is no separate outline layer or offset. |
| `box-shadow` | `Element::shadow(ShadowLayer)`, `.shadow_add`, `.shadow_stack({...})`, `.no_shadow()`, `.shadow_sm/md/lg()`, `PartStyle::shadow_layers` / `shadow` / `shadow_preset` | Up to `kMaxShadowLayers` (4) layers, far to near; each `ShadowLayer` has `dx, dy, blur, spread, color, spread_x, spread_y, intensity, opacity`. |
| Background gradient | `Element::bg_gradient(from, to, angle)`, `Style::gradient` (up to 4 stops, linear/radial), `PartStyle::background_gradient` | Replaces the solid background, it does not layer on top of it. |
| `clip-path` | `Style::clip_path` (`ClipPath`: inset, circle, ellipse, polygon), `PartStyle::clip_path` | Set directly on `element.style()` or through `PartStyle`; there is no fluent `Element::clip_path` method. |
| `opacity` | `Element::opacity(v)`, `Style::opacity`, `PartStyle::opacity`, manifest `*_opacity` | Panel opacity multiplies the disabled dimming (×0.55). |

Other useful `Style` features are available on the returned root element via
`el.style()`: `filter`, `backdrop_filter`, `superellipse`, `effect`,
`hover_style`, transforms, scroll options and layout fields. Inner sections
use the `ColorPickerStyle` + `PartStyle` surface below.

### Root styling vs inner styling

- **Root panel:** `build()` returns the root `Element` already styled from
  `ColorPickerStyle` (panel flat fields + `style.panel`). Chain methods on the
  return value to add or override Style on that same root node. Calls made
  after `build()` write to the same `Style` and therefore win over
  `build()`'s own assignments (see [Cascade and precedence](#cascade-and-precedence)).
- **Inner sections:** style them through `ColorPickerStyle` (flat fields) and
  its nested `PartStyle` fields, or through the equivalent flat manifest props.
  Each part maps to one stable node key so tests/tools can identify it; inner
  nodes are not returned as separate `Element` handles from `build()`.

| Section | Typed style | Manifest prop prefix | Stable keys (`state_key` + …) |
| --- | --- | --- | --- |
| Panel / root | `panel_*`, `PartStyle panel` | `panel_*` | `""` (the key is `state_key` itself) |
| Preview strip | `preview_*`, `PartStyle preview` | `preview_*` | `.preview`, `.preview_checker`, `.preview_tint` |
| SV field container | `gradient_height/radius/border_*`, `PartStyle gradient_field` | `gradient_*` | `.field`, `.field_surface`, `.field_hue`, `.field_white` |
| SV field thumb | `gradient_thumb_*`, `PartStyle gradient_thumb` | `gradient_thumb_*` | `.field_thumb` |
| Hue lane / track / thumb | `hue_*`, `PartStyle hue_track`, `PartStyle hue_thumb` | `hue_*`, `hue_track_*`, `hue_thumb_*` | `.hue`, `.hue_track`, `.hue_segment.0` … `.hue_segment.5`, `.hue_thumb` |
| Alpha lane / track / thumb | `alpha_*`, `PartStyle alpha_track`, `PartStyle alpha_thumb` | `alpha_*`, `alpha_track_*`, `alpha_thumb_*` | `.alpha`, `.alpha_track`, `.alpha_checker`, `.alpha_tint`, `.alpha_thumb` |
| Hex row / prefix / editable | `input_*`, `PartStyle input` | `input_*` | `.hex_row`, `.hex_prefix`, `.hex` |
| Copy button / icon | `copy_*`, `PartStyle copy` | `copy_*` | `.copy`, `.copy_icon` |
| Preset grid / swatches | `preset_*`, `PartStyle preset`, `preset_hover`, `preset_active` | `preset_*`, `preset_hover_*`, `preset_active_*` | `.presets`, `.preset.0` … `.preset.N` (0-based) |

The 16 small checkerboard cells inside `.preview_checker` / `.alpha_checker`
are decorative unkeyed children (they opt out of hit testing with
`ignore_pointer()`). The same state key drives layout and keys, so two pickers
with different `state_key` values are fully independent.

### Cascade and precedence

Styling is resolved in this order (later wins for the same property):

1. **Theme + compact defaults** (`logic::resolve_style`): theme tokens for
   colours, compact-derived sizes/radii/widths, legacy shadow presets.
2. **Flat `ColorPickerStyle` fields** (and equivalent flat manifest props):
   `panel_background`, `input_radius`, `gradient_thumb_shadow`, etc.
3. **Nested `PartStyle` fields** (equivalent manifest `*_shadow_*`,
   `*_border_gradient_*`, `*_border_beam*`, `*_radius_tl/tr/br/bl`, `*_opacity`,
   `*_bg_gradient_*`):
   - `corners.tl/tr/br/bl >= 0` overrides the part's uniform radius; negative
     (`-1` default) inherits it.
   - Shadow precedence per part: `shadow_layers` (engaged `std::optional`,
     empty vector = explicitly no shadow) → `shadow` (single `ShadowLayer`) →
     `shadow_preset` (when not `Inherit`) → legacy boolean
     (`panel_shadow`, `gradient_thumb_shadow`, `hue_thumb_shadow`,
     `alpha_thumb_shadow`); parts without a legacy boolean default to no
     shadow.
   - Border gradient, when valid (at least 2 valid stops), paints instead of
     the flat solid border colour. Solid border width still controls the ring
     width; `gradient_border_width` / `copy_border_width` default to `0` but
     auto-resolve to `1` when their part has a valid border gradient (and
     remain `0` if you explicitly set them to `0`).
   - `beam` (engaged `std::optional<BorderBeam>`) sets
     `Style::effect.kind = EffectKind::BorderBeam` with those parameters.
     `BorderBeam` is a `Style::effect` slot, so it is mutually exclusive with
     other general effects (`blur`, `liquid_glass`, `grain`, `vibrancy`) if you
     later replace the effect yourself. The picker itself uses no other effect.
   - `background_gradient` replaces the solid background when valid.
   - `opacity` applies to the part; panel opacity is multiplied by `0.55` when
     `disabled` is true.
   - `clip_path` assigns `Style::clip_path`.
   - For `preset_hover` / `preset_active`, resolved fields only layer when
     explicitly set; the base `preset` style is applied first, so hover/active
     inherit base corners/shadows/gradients/beams unless overridden.
4. **Caller chaining after `build()`** on the returned root `Element` mutates
   that same node and wins for root properties:
   `auto el = colorpicker::build(ui, props); el.rounded(16.0f).border_gradient(t.primary, t.success, 90.0f).shadow_stack({...}).border_beam(beam);`
   (`Element` mutators take `Color` values, not token strings—resolve tokens with `Theme::current()`).
   `shadow_stack`/`shadow`/`no_shadow` replace the resolved panel stack;
   `shadow_add` appends to it (up to 4 layers; extras ignored by the engine).
   `border_gradient(...)` replaces the panel border gradient;
   `clear_border_gradient()` removes it. `border_beam(...)` replaces the panel
   beam; `effect(Effect{})` clears it. `rounded(...)` overwrites all corners;
   `rounded_tl/tr/br/bl(...)` override individual corners. If you chain
   `.border(width, color)` while a border gradient is enabled, the gradient
   still paints the ring—call `.clear_border_gradient()` if you want solid
   border paint.

Caller chaining applies to the **root only**; inner sections keep using the
typed `ColorPickerStyle`/`PartStyle` or manifest props.

### Shadows (`ShadowLayer` stacks, single layer, presets)

`PartStyle` gives every section the same shadow controls:

```cpp
using namespace bamboo::colorpicker;

ShadowLayer ambient;
ambient.dx = 0.0f; ambient.dy = 8.0f; ambient.blur = 24.0f;
ambient.spread = -2.0f;             // negative spread tightens the halo
ambient.color = colors::transparent; // transparent -> Theme::shadow_color
ambient.intensity = 0.9f;
ambient.opacity = 0.85f;

ShadowLayer key;
key.dx = 0.0f; key.dy = 2.0f; key.blur = 4.0f;
key.spread = 0.0f;
key.color = rgb(0x000000);

props.style.panel.shadow_layers = std::vector<ShadowLayer>{ambient, key};

// Single-layer convenience:
props.style.gradient_thumb.shadow = key;       // overrides gradient_thumb_shadow
// Preset fallback:
props.style.hue_track.shadow_preset = ShadowPreset::Md;
// Explicitly no shadow:
props.style.preview.shadow_layers = std::vector<ShadowLayer>{};
props.style.input.shadow_preset = ShadowPreset::Off;
```

`ShadowLayer` fields (from `include/bamboo/ui/shadow.hpp`): `dx`, `dy`,
`blur` (0 = hard one-pixel AA edge), `spread`, `color` (transparent keeps
`Theme::shadow_color`), `spread_x`, `spread_y`, `intensity`, `opacity`.
Stacks paint far to near and clamp at `kMaxShadowLayers = 4`; blur is bounded
by `kMaxShadowBlur = 128`. Shadows derive their silhouette from the node's
box and resolved `Radius4`, so per-corner radii apply automatically.

Manifest props represent **one** custom layer per part
(`<prefix>_shadow_preset`, `_shadow_dx/_dy/_blur/_spread/_color`) or a theme
preset (`sm`/`md`/`lg`); multi-layer stacks, `spread_x/y`, `intensity` and
per-layer opacity are typed-C++ only. Details are in the manifest notes below.

### Border gradients (`GradientStyle` + `make_gradient`)

`PartStyle::border_gradient` (and `background_gradient`) use `GradientStyle`:
a list of up to 4 `GradientStopStyle{color, position}` stops plus an angle.
`color` accepts hex (`#rgb`, `#rrggbb`, `#rrggbbaa`), `transparent`/`none`, or
theme tokens; empty/invalid stops are skipped, and fewer than 2 valid stops
disables the gradient (falling back to the solid border/background).

```cpp
using namespace bamboo::colorpicker;

// Convenience factories for 2, 3 or 4 stops (automatic positions 0/1,
// 0/0.5/1 or 0/1/3/2/3/1):
props.style.panel.border_gradient =
    make_gradient("primary", "#ffaa00", "success", 135.0f);
props.style.panel.border_gradient =
    make_gradient("primary", "#aa00ff", 90.0f);

// Explicit stop positions:
GradientStyle custom;
custom.angle = 45.0f;
custom.stops = {gradient_stop("primary", 0.0f),
                gradient_stop("transparent", 0.35f),
                gradient_stop("danger", 0.7f),
                gradient_stop("success", 1.0f)};
props.style.input.border_gradient = custom;

// Background gradient (replaces solid fill; typed up to 4 stops):
props.style.preview.background_gradient =
    make_gradient("#101010", "#303030", 90.0f);
```

Angles follow BamboUI `Style`: `0` = left→right, `90` = top→bottom. Stops are
sorted by position and pinned to 0/1 at the endpoints. Border gradients paint
using the node's border width: existing borders already have a width; for the
SV field and copy button, set `gradient_border_width` / `copy_border_width`
(or leave the `-1` sentinel to auto-resolve to `1` when a gradient is set).
`preset_active.border_gradient` / `preset_hover.border_gradient` layer over
`preset.border_gradient`.

### Border beams (`BorderBeam`)

`PartStyle::beam` is `std::optional<BorderBeam>`; assign a real `BorderBeam`
(from `include/bamboo/ui/style.hpp`) to enable it:

```cpp
BorderBeam ring;
ring.width = 2.0f;           // ring thickness in px
ring.glow = 10.0f;           // outer glow falloff px (0 = no glow)
ring.glow_strength = 0.6f;   // glow alpha multiplier
ring.speed = 0.5f;           // turns/s (0 = still)
ring.angle = 30.0f;          // base rotation degrees
ring.softness = 0.4f;        // bright arc width radians
ring.beam = 0.8f;            // arc intensity 0..1
ring.from = Theme::current().primary;
ring.to = colors::transparent; // transparent = automatic theme colours

props.style.panel.beam = ring;
props.style.hue_thumb.beam = ring;
```

With transparent `from`/`to`, the paint walk resolves automatic theme beam
colours. `BorderBeam` is drawn as a post-content pass over the node's own
pixels and respects the node's rounded corners and clip. It is the BamboUI
equivalent of an animated outline/glow ring—there is no CSS `outline` or
`outline-offset`. On the manifest, `<prefix>_border_beam=true` enables a
default beam, and any non-default `<prefix>_border_beam_*` parameter also
enables it; `width`/`glow` etc. use `-1` sentinels to keep `BorderBeam`
defaults (`1.5`, `8`, `0.5`, `0.35`, `0`, `0.35`, `0.8`).

### Opacity, clip path and other Style extras

- `PartStyle::opacity` (`std::optional<float>`) applies a clamped 0..1
  opacity to that part. On the panel it multiplies the `disabled` dimming, so
  `disabled` + `opacity = 0.8` renders at `0.8 * 0.55`. Manifest:
  `<prefix>_opacity` (`-1` = unset).
- `PartStyle::clip_path` (`std::optional<ClipPath>`) assigns `Style::clip_path`
  (inset/circle/ellipse/polygon from `include/bamboo/ui/clip_path.hpp`) to
  that part. Root callers can set `el.style().clip_path = clip;` directly.
  There is no manifest `clip_path` prop because `ClipPath` is structured data;
  it is typed-C++/root-`Style` only.
- Prefer `Element::opacity(v)`, `.bg_gradient(from, to, angle)`,
  `.hover_style(Style)`, `.transition(css)` and `el.style()` for root-only
  extras beyond the `PartStyle` surface.

## Behaviour and interaction

- **Click anywhere jumps immediately.** Pressing anywhere on the saturation/value
  field, hue lane or alpha lane (including directly on the thumb or decorative
  gradient/checker children) dispatches the drag handler on press, so the value
  changes without waiting for a drag. Dragging tracks the pointer continuously
  and clamps outside the control; the thumb centre matches the pointer/value
  position. Rebuilds triggered by state writes keep the drag surface alive via
  its stable node key.
- **State owns the colour.** The base `state_key` stores canonical lowercase
  `#rrggbb`; `state_key.h`, `.s`, `.v` store HSV so a hue survives a trip
  through grey/black/white; `.a` stores alpha (independent of RGB); and
  `.prop_value` remembers the last observed `value` prop. Changing `value`
  updates state and HSV; leaving `value` unchanged lets user edits win.
  Different `state_key` values are fully independent.
- **Hue slider:** clicking at 25% sets 90°, at 50% sets 180°, and the right
  edge is the 360° end stop (red) without wrapping the thumb back to 0°.
  Turning hue while the current colour is grey/black keeps the hex unchanged
  but stores the picked hue for later saturation/value edits.
- **Alpha slider:** visible only when `show_alpha` is true; drag sets
  `state_key.a` in 0..1. The gradient and checkerboard use the current RGB;
  dragging alpha does not alter the hex.
- **Hex field:** displays six digits without `#`; typing/pasting six valid
  hex digits (optionally prefixed with `#`) commits. Partial, cleared, or
  invalid text does not modify the colour and reverts to the last valid value
  on blur. The edit key is stable while typing so focus is kept; external
  changes (presets, sliders, value prop) mirror into the field when unfocused.
  Clicking the row background focuses the field.
- **Copy button:** copies the current `#rrggbb` via
  `Ui::set_clipboard_text`, with a hand cursor and hover background. It is a
  plain copy action (no eyedropper/pipette sampling).
- **Presets:** clicking a swatch commits its colour and rebuilds the active
  border. Invalid tokens are skipped, order is preserved, and an empty/fully
  invalid custom list falls back to the built-in neutral palette
  (`#ffffff`, `#e7e5e4`, `#a8a29e`, `#57534e`, `#1c1917`, `#000000`,
  `#f5ebe0`, `#d4b499`, `#8c6a4f`, `#d9c9a3`, `#8a9a6b`, `#4f5d3a`).
- **Keyboard/focus:** the hex field is a normal editable text node (core
  editing/IME/select-all/copy/paste shortcuts apply); dragging a slider blurs
  editing so it never hijacks typing. File/row/slider keyboard arrows and
  screen-reader semantics are not implemented.

## Syntax helpers

```cpp
#include <bamboo/components/colorpicker/ColorPickerSyntax.hpp>

Props p = colorpicker_start();            // value "#808080" (neutral)
p = colorpicker_alpha(p, true);          // real boolean prop
p = colorpicker_presets(p, true);
p = colorpicker_gradient(p, true);
p = colorpicker_hue_slider(p, true);
p = colorpicker_hex(p, true);
p = colorpicker_copy(p, true);
p = colorpicker_preview(p, false);
p = colorpicker_preset_list(p, "#fff,#000,#8a9a6b");

Element el = ui.components().create("colorpicker", ui, p);

// After building/editing, read the live state key (works with const Ui).
std::string selected = colorpicker_selected(ui, p);
```

`colorpicker_selected` reads `Ui::state()` at `state_key` (default
`"colorpicker"`) and normalises it; if missing/invalid it falls back to the
normalised `value` prop, then `"#808080"`. Legacy string booleans
`"true"`/`"false"` passed in raw Props are still parsed for compatibility.
The helpers cover visibility/behaviour toggles; styling uses typed
`ColorPickerStyle`/`PartStyle` or the manifest props below.

## Manifest props

Table generated from `components/colorpicker/data/component.json`: exact types
and defaults for every prop. `""` colour strings mean "use the theme token
documented in Notes"; numeric `-1` is the compact/theme-derived sentinel (or
unset) and `0` is literal except `preset_columns` where `0` means auto-fill.
The flat style props map 1:1 to `ColorPickerStyle` flat fields, and the
`<prefix>_radius_tl/...`, `_shadow_*`, `_border_gradient_*`,
`_bg_gradient_*`, `_opacity`, `_border_beam*` groups map onto the matching
`PartStyle` fields (`gradient_*` extended props map to `gradient_field`;
`preset_swatch_radius_tl/...` belongs to `PartStyle preset`, while
`preset_hover_radius_tl/...` / `preset_active_radius_tl/...` belong to the
hover/active overlays). Manifest supports **one** custom shadow layer per part
(`dx/dy/blur/spread/color`) or a theme preset; full `std::vector<ShadowLayer>`
stacks and `spread_x/y`, `intensity`, `opacity` per layer are typed C++ only.
Manifest gradients support 2–3 stops (`from`, optional `mid`, `to`, `angle`);
typed `GradientStyle` supports 4 stops and explicit stop positions. `clip_path`
is typed/root-`Style` only.

### Visibility and behaviour props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `value` | string | `"#808080"` | Initial/controlled hex colour (#rgb or #rrggbb). A changed prop updates state; unchanged yields to user edits. Neutral default #808080. |
| `width` | number | `280` | Control width in logical px (minimum 240, or 220 when compact). |
| `show_alpha` | boolean | `false` | Shows the alpha channel slider (disabled by default). |
| `show_presets` | boolean | `true` | Shows preset colour swatches. Raw Props alias: show_swatches. |
| `compact` | boolean | `false` | Scales sentinel (-1) spacing/control defaults; explicit style fields still win. |
| `alpha` | number | `1` | Initial alpha 0..1 used only when state_key.a is not stored yet. |
| `state_key` | string | `"colorpicker"` | Host state key; empty maps to colorpicker. Keys written: state_key, .h, .s, .v, .a, .prop_value. |
| `show_gradient` | boolean | `true` | Shows the saturation/value gradient canvas. Raw Props alias: show_canvas. |
| `show_hue_slider` | boolean | `true` | Shows the hue ramp slider. Raw Props alias: show_hue. |
| `show_hex` | boolean | `true` | Shows the editable hex input row. Raw Props alias: show_input. |
| `show_copy` | boolean | `true` | Shows the copy-to-clipboard button. Raw Props alias: show_dropper. |
| `show_preview` | boolean | `false` | Optional current-colour preview strip over a checkerboard with alpha. |
| `disabled` | boolean | `false` | Disables drag/click/typing/copy and dims the panel (x0.55 opacity). |
| `presets` | string | `""` | Comma-separated custom swatches (#rgb/#rrggbb); empty = built-in neutral palette. Invalid tokens skipped. |

### Panel style props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `panel_background` | string | `""` | Colour/theme token; empty -> surface. |
| `panel_border_color` | string | `""` | Colour/theme token; empty -> border. |
| `panel_border_width` | number | `-1` | Border width; -1 -> 1; 0 removes the border. |
| `panel_radius` | number | `-1` | Uniform corner radius; -1 -> radius_sm compact / radius_md normal. Per-corner overrides: panel_radius_tl/tr/br/bl. |
| `panel_padding` | number | `-1` | Inner padding; -1 -> 8 compact / 14 normal. |
| `panel_gap` | number | `-1` | Gap between sections; -1 -> 5 compact / 11 normal. |
| `panel_shadow` | boolean | `true` | Legacy panel shadow toggle: true uses Theme shadow_sm compact / shadow_md normal; false disables. Overridden by panel_shadow_preset / custom stack. |

#### Panel extended styling (PartStyle panel)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `panel_radius_tl` | number | `-1` | Panel TL corner radius override; -1 inherits panel_radius; 0 = square. |
| `panel_radius_tr` | number | `-1` | Panel TR corner radius override; -1 inherits panel_radius; 0 = square. |
| `panel_radius_br` | number | `-1` | Panel BR corner radius override; -1 inherits panel_radius; 0 = square. |
| `panel_radius_bl` | number | `-1` | Panel BL corner radius override; -1 inherits panel_radius; 0 = square. |
| `panel_shadow_preset` | string | `""` | "" inherits legacy panel_shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `panel_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `panel_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `panel_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `panel_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `panel_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `panel_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `panel_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `panel_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `panel_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `panel_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `panel_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `panel_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `panel_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `panel_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `panel_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `panel_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `panel_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `panel_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `panel_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `panel_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `panel_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `panel_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `panel_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `panel_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

### Saturation/value gradient field style props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `gradient_height` | number | `-1` | SV field height; -1 -> 64 compact / 150 normal. |
| `gradient_radius` | number | `-1` | Uniform SV field corner radius; -1 -> 6 compact / 10 normal. Per-corner: gradient_radius_tl/tr/br/bl. |
| `gradient_thumb_color` | string | `""` | Thumb fill colour/theme token; empty -> fg. |
| `gradient_thumb_border_color` | string | `""` | Thumb border colour/theme token; empty -> surface. |
| `gradient_thumb_size` | number | `-1` | Thumb diameter; -1 -> 11 compact / 13 normal. |
| `gradient_thumb_border_width` | number | `-1` | Thumb border width; -1 -> 2. |
| `gradient_thumb_radius` | number | `-1` | Uniform thumb radius; -1 -> thumb_size / 2. Per-corner: gradient_thumb_radius_tl/tr/br/bl. |
| `gradient_thumb_shadow` | boolean | `true` | Legacy thumb shadow toggle: true uses Theme shadow_sm; false disables. Overridden by gradient_thumb_shadow_preset / custom layer/stack. |
| `gradient_border_color` | string | `""` | SV field solid border colour; empty -> border. |
| `gradient_border_width` | number | `-1` | SV field border width; -1 -> 0 (auto 1 when a field border_gradient is set); 0 removes the border. |

#### SV field extended styling (PartStyle gradient_field)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `gradient_radius_tl` | number | `-1` | SV field TL corner radius override; -1 inherits gradient_radius; 0 = square. |
| `gradient_radius_tr` | number | `-1` | SV field TR corner radius override; -1 inherits gradient_radius; 0 = square. |
| `gradient_radius_br` | number | `-1` | SV field BR corner radius override; -1 inherits gradient_radius; 0 = square. |
| `gradient_radius_bl` | number | `-1` | SV field BL corner radius override; -1 inherits gradient_radius; 0 = square. |
| `gradient_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `gradient_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `gradient_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `gradient_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `gradient_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `gradient_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `gradient_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `gradient_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `gradient_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `gradient_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `gradient_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `gradient_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `gradient_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `gradient_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `gradient_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `gradient_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `gradient_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `gradient_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `gradient_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `gradient_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `gradient_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `gradient_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `gradient_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `gradient_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `gradient_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

#### SV field thumb extended styling (PartStyle gradient_thumb)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `gradient_thumb_radius_tl` | number | `-1` | SV field thumb TL corner radius override; -1 inherits gradient_thumb_radius; 0 = square. |
| `gradient_thumb_radius_tr` | number | `-1` | SV field thumb TR corner radius override; -1 inherits gradient_thumb_radius; 0 = square. |
| `gradient_thumb_radius_br` | number | `-1` | SV field thumb BR corner radius override; -1 inherits gradient_thumb_radius; 0 = square. |
| `gradient_thumb_radius_bl` | number | `-1` | SV field thumb BL corner radius override; -1 inherits gradient_thumb_radius; 0 = square. |
| `gradient_thumb_shadow_preset` | string | `""` | "" inherits legacy gradient_thumb_shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `gradient_thumb_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `gradient_thumb_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `gradient_thumb_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `gradient_thumb_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `gradient_thumb_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `gradient_thumb_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `gradient_thumb_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `gradient_thumb_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `gradient_thumb_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `gradient_thumb_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `gradient_thumb_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `gradient_thumb_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `gradient_thumb_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `gradient_thumb_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `gradient_thumb_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `gradient_thumb_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `gradient_thumb_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `gradient_thumb_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `gradient_thumb_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `gradient_thumb_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `gradient_thumb_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `gradient_thumb_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `gradient_thumb_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `gradient_thumb_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

### Hue slider style props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `hue_height` | number | `-1` | Whole hue lane height (track + thumb room); -1 -> 14 compact / 20 normal. |
| `hue_track_height` | number | `-1` | Track height; -1 -> 10 compact / 14 normal. |
| `hue_track_radius` | number | `-1` | Uniform track radius; -1 -> hue_track_height / 2. Per-corner: hue_track_radius_tl/tr/br/bl. |
| `hue_track_background` | string | `""` | Track background painted under the hue ramp; empty -> surface_alt. |
| `hue_track_border_color` | string | `""` | Colour/theme token; empty -> border. |
| `hue_track_border_width` | number | `-1` | Track border width; -1 -> 1; 0 removes the border. |
| `hue_thumb_width` | number | `-1` | Thumb width; -1 -> 6 compact / 8 normal. |
| `hue_thumb_height` | number | `-1` | Thumb height; -1 -> resolved hue_height. |
| `hue_thumb_color` | string | `""` | Thumb fill colour/theme token; empty -> fg. |
| `hue_thumb_border_color` | string | `""` | Thumb border colour/theme token; empty -> surface. |
| `hue_thumb_border_width` | number | `-1` | Thumb border width; -1 -> 1. |
| `hue_thumb_radius` | number | `-1` | Uniform thumb radius; -1 -> min(width, height) / 2. Per-corner: hue_thumb_radius_tl/tr/br/bl. |
| `hue_thumb_shadow` | boolean | `true` | Legacy thumb shadow toggle: true uses Theme shadow_sm; false disables. Overridden by hue_thumb_shadow_preset / custom layer/stack. |

#### Hue track extended styling (PartStyle hue_track)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `hue_track_radius_tl` | number | `-1` | Hue track TL corner radius override; -1 inherits hue_track_radius; 0 = square. |
| `hue_track_radius_tr` | number | `-1` | Hue track TR corner radius override; -1 inherits hue_track_radius; 0 = square. |
| `hue_track_radius_br` | number | `-1` | Hue track BR corner radius override; -1 inherits hue_track_radius; 0 = square. |
| `hue_track_radius_bl` | number | `-1` | Hue track BL corner radius override; -1 inherits hue_track_radius; 0 = square. |
| `hue_track_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `hue_track_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `hue_track_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `hue_track_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `hue_track_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `hue_track_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `hue_track_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `hue_track_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `hue_track_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `hue_track_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `hue_track_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `hue_track_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `hue_track_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `hue_track_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `hue_track_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `hue_track_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `hue_track_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `hue_track_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `hue_track_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `hue_track_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `hue_track_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `hue_track_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `hue_track_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `hue_track_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `hue_track_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

#### Hue thumb extended styling (PartStyle hue_thumb)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `hue_thumb_radius_tl` | number | `-1` | Hue thumb TL corner radius override; -1 inherits hue_thumb_radius; 0 = square. |
| `hue_thumb_radius_tr` | number | `-1` | Hue thumb TR corner radius override; -1 inherits hue_thumb_radius; 0 = square. |
| `hue_thumb_radius_br` | number | `-1` | Hue thumb BR corner radius override; -1 inherits hue_thumb_radius; 0 = square. |
| `hue_thumb_radius_bl` | number | `-1` | Hue thumb BL corner radius override; -1 inherits hue_thumb_radius; 0 = square. |
| `hue_thumb_shadow_preset` | string | `""` | "" inherits legacy hue_thumb_shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `hue_thumb_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `hue_thumb_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `hue_thumb_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `hue_thumb_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `hue_thumb_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `hue_thumb_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `hue_thumb_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `hue_thumb_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `hue_thumb_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `hue_thumb_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `hue_thumb_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `hue_thumb_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `hue_thumb_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `hue_thumb_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `hue_thumb_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `hue_thumb_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `hue_thumb_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `hue_thumb_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `hue_thumb_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `hue_thumb_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `hue_thumb_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `hue_thumb_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `hue_thumb_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `hue_thumb_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

### Alpha slider style props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `alpha_height` | number | `-1` | Whole alpha lane height; -1 -> 14 compact / 20 normal. |
| `alpha_track_height` | number | `-1` | Track height; -1 -> 10 compact / 14 normal. |
| `alpha_track_radius` | number | `-1` | Uniform track radius; -1 -> alpha_track_height / 2. Per-corner: alpha_track_radius_tl/tr/br/bl. |
| `alpha_track_background` | string | `""` | Track background; empty -> surface_alt. |
| `alpha_track_border_color` | string | `""` | Colour/theme token; empty -> border. |
| `alpha_track_border_width` | number | `-1` | Track border width; -1 -> 1; 0 removes the border. |
| `alpha_checker_color_a` | string | `""` | Checkerboard colour A (also used by preview); empty -> surface. |
| `alpha_checker_color_b` | string | `""` | Checkerboard colour B (also used by preview); empty -> surface_alt. |
| `alpha_thumb_width` | number | `-1` | Thumb width; -1 -> 6 compact / 8 normal. |
| `alpha_thumb_height` | number | `-1` | Thumb height; -1 -> resolved alpha_height. |
| `alpha_thumb_color` | string | `""` | Thumb fill colour/theme token; empty -> fg. |
| `alpha_thumb_border_color` | string | `""` | Thumb border colour/theme token; empty -> surface. |
| `alpha_thumb_border_width` | number | `-1` | Thumb border width; -1 -> 1. |
| `alpha_thumb_radius` | number | `-1` | Uniform thumb radius; -1 -> min(width, height) / 2. Per-corner: alpha_thumb_radius_tl/tr/br/bl. |
| `alpha_thumb_shadow` | boolean | `true` | Legacy thumb shadow toggle: true uses Theme shadow_sm; false disables. Overridden by alpha_thumb_shadow_preset / custom layer/stack. |

#### Alpha track extended styling (PartStyle alpha_track)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `alpha_track_radius_tl` | number | `-1` | Alpha track TL corner radius override; -1 inherits alpha_track_radius; 0 = square. |
| `alpha_track_radius_tr` | number | `-1` | Alpha track TR corner radius override; -1 inherits alpha_track_radius; 0 = square. |
| `alpha_track_radius_br` | number | `-1` | Alpha track BR corner radius override; -1 inherits alpha_track_radius; 0 = square. |
| `alpha_track_radius_bl` | number | `-1` | Alpha track BL corner radius override; -1 inherits alpha_track_radius; 0 = square. |
| `alpha_track_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `alpha_track_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `alpha_track_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `alpha_track_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `alpha_track_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `alpha_track_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `alpha_track_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `alpha_track_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `alpha_track_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `alpha_track_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `alpha_track_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `alpha_track_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `alpha_track_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `alpha_track_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `alpha_track_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `alpha_track_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `alpha_track_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `alpha_track_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `alpha_track_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `alpha_track_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `alpha_track_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `alpha_track_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `alpha_track_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `alpha_track_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `alpha_track_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

#### Alpha thumb extended styling (PartStyle alpha_thumb)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `alpha_thumb_radius_tl` | number | `-1` | Alpha thumb TL corner radius override; -1 inherits alpha_thumb_radius; 0 = square. |
| `alpha_thumb_radius_tr` | number | `-1` | Alpha thumb TR corner radius override; -1 inherits alpha_thumb_radius; 0 = square. |
| `alpha_thumb_radius_br` | number | `-1` | Alpha thumb BR corner radius override; -1 inherits alpha_thumb_radius; 0 = square. |
| `alpha_thumb_radius_bl` | number | `-1` | Alpha thumb BL corner radius override; -1 inherits alpha_thumb_radius; 0 = square. |
| `alpha_thumb_shadow_preset` | string | `""` | "" inherits legacy alpha_thumb_shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `alpha_thumb_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `alpha_thumb_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `alpha_thumb_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `alpha_thumb_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `alpha_thumb_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `alpha_thumb_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `alpha_thumb_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `alpha_thumb_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `alpha_thumb_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `alpha_thumb_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `alpha_thumb_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `alpha_thumb_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `alpha_thumb_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `alpha_thumb_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `alpha_thumb_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `alpha_thumb_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `alpha_thumb_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `alpha_thumb_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `alpha_thumb_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `alpha_thumb_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `alpha_thumb_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `alpha_thumb_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `alpha_thumb_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `alpha_thumb_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

### Hex input row style props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `input_height` | number | `-1` | Hex row height; -1 -> 26 compact / 40 normal. |
| `input_padding_x` | number | `-1` | Horizontal padding of the hex row; -1 -> 8 compact / 10 normal. |
| `input_gap` | number | `-1` | Gap between #, editable digits and copy; -1 -> 6 compact / 8 normal. |
| `input_radius` | number | `-1` | Uniform hex row radius; -1 -> 6 compact / 9 normal. Per-corner: input_radius_tl/tr/br/bl. |
| `input_border_width` | number | `-1` | Hex row border width; -1 -> 1 compact / 1.5 normal; 0 removes the border. |
| `input_background` | string | `""` | Hex row background; empty -> surface_alt. |
| `input_border_color` | string | `""` | Hex row border colour; empty -> border. |
| `input_text_color` | string | `""` | Editable hex digits colour; empty -> fg. |
| `input_prefix_color` | string | `""` | Muted # prefix / muted text colour; empty -> fg_muted. |
| `input_font_size` | number | `-1` | Hex font size; -1 -> 11 compact / 13 normal. |

#### Hex input row extended styling (PartStyle input)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `input_radius_tl` | number | `-1` | Hex input row TL corner radius override; -1 inherits input_radius; 0 = square. |
| `input_radius_tr` | number | `-1` | Hex input row TR corner radius override; -1 inherits input_radius; 0 = square. |
| `input_radius_br` | number | `-1` | Hex input row BR corner radius override; -1 inherits input_radius; 0 = square. |
| `input_radius_bl` | number | `-1` | Hex input row BL corner radius override; -1 inherits input_radius; 0 = square. |
| `input_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `input_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `input_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `input_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `input_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `input_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `input_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `input_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `input_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `input_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `input_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `input_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `input_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `input_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `input_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `input_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `input_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `input_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `input_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `input_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `input_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `input_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `input_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `input_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `input_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

### Copy button style props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `copy_icon_color` | string | `""` | SVG copy icon tint; empty -> fg_muted. |
| `copy_icon_size` | number | `-1` | Copy icon size; -1 -> 14 compact / 18 normal. |
| `copy_background` | string | `""` | Copy button background; empty -> transparent. |
| `copy_hover_background` | string | `""` | Copy button hover background; empty -> surface_alt. |
| `copy_radius` | number | `-1` | Uniform copy button radius; -1 -> theme.radius_xs. Per-corner: copy_radius_tl/tr/br/bl. |
| `copy_border_color` | string | `""` | Copy button solid border colour; empty -> border. |
| `copy_border_width` | number | `-1` | Copy button border width; -1 -> 0 (auto 1 when a copy border_gradient is set); 0 removes the border. |
| `copy_button_size` | number | `-1` | Square click target; -1 -> 24 compact / 28 normal. |

#### Copy button extended styling (PartStyle copy)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `copy_radius_tl` | number | `-1` | Copy button TL corner radius override; -1 inherits copy_radius; 0 = square. |
| `copy_radius_tr` | number | `-1` | Copy button TR corner radius override; -1 inherits copy_radius; 0 = square. |
| `copy_radius_br` | number | `-1` | Copy button BR corner radius override; -1 inherits copy_radius; 0 = square. |
| `copy_radius_bl` | number | `-1` | Copy button BL corner radius override; -1 inherits copy_radius; 0 = square. |
| `copy_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `copy_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `copy_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `copy_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `copy_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `copy_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `copy_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `copy_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `copy_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `copy_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `copy_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `copy_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `copy_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `copy_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `copy_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `copy_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `copy_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `copy_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `copy_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `copy_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `copy_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `copy_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `copy_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `copy_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `copy_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

### Preset swatch style props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `preset_swatch_size` | number | `-1` | Swatch height and auto-fill minimum width; -1 -> 20 compact / 26 normal. |
| `preset_swatch_radius` | number | `-1` | Uniform swatch radius; -1 -> 5 compact / 8 normal. Per-corner: preset_swatch_radius_tl/tr/br/bl. |
| `preset_gap` | number | `-1` | Grid gap; -1 -> 5 compact / 8 normal. |
| `preset_border_color` | string | `""` | Inactive swatch border colour; empty -> border. |
| `preset_border_width` | number | `-1` | Inactive swatch border width; -1 -> 1. |
| `preset_active_border_color` | string | `""` | Active swatch border colour; empty -> primary. |
| `preset_active_border_width` | number | `-1` | Active swatch border width; -1 -> 2. |
| `preset_hover_border_color` | string | `""` | Hover border colour for inactive swatches; empty -> fg_muted. |
| `preset_columns` | number | `0` | 0 = auto-fill grid; positive = explicit column count. |

#### Preset swatch base extended styling (PartStyle preset)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `preset_swatch_radius_tl` | number | `-1` | Preset swatch base TL corner radius override; -1 inherits preset_swatch_radius; 0 = square. |
| `preset_swatch_radius_tr` | number | `-1` | Preset swatch base TR corner radius override; -1 inherits preset_swatch_radius; 0 = square. |
| `preset_swatch_radius_br` | number | `-1` | Preset swatch base BR corner radius override; -1 inherits preset_swatch_radius; 0 = square. |
| `preset_swatch_radius_bl` | number | `-1` | Preset swatch base BL corner radius override; -1 inherits preset_swatch_radius; 0 = square. |
| `preset_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `preset_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `preset_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `preset_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `preset_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `preset_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `preset_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `preset_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `preset_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `preset_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `preset_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `preset_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `preset_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `preset_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `preset_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `preset_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `preset_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `preset_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `preset_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `preset_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `preset_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `preset_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `preset_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `preset_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `preset_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

#### Preset swatch hover extended overrides (PartStyle preset_hover)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `preset_hover_radius_tl` | number | `-1` | Corner override for hovered preset swatch; -1 inherits the base swatch radius/corner; 0 = square. |
| `preset_hover_radius_tr` | number | `-1` | Corner override for hovered preset swatch; -1 inherits the base swatch radius/corner; 0 = square. |
| `preset_hover_radius_br` | number | `-1` | Corner override for hovered preset swatch; -1 inherits the base swatch radius/corner; 0 = square. |
| `preset_hover_radius_bl` | number | `-1` | Corner override for hovered preset swatch; -1 inherits the base swatch radius/corner; 0 = square. |
| `preset_hover_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `preset_hover_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `preset_hover_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `preset_hover_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `preset_hover_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `preset_hover_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `preset_hover_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `preset_hover_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `preset_hover_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `preset_hover_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `preset_hover_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `preset_hover_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `preset_hover_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `preset_hover_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `preset_hover_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `preset_hover_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `preset_hover_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `preset_hover_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `preset_hover_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `preset_hover_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `preset_hover_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `preset_hover_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `preset_hover_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `preset_hover_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `preset_hover_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

#### Preset swatch active extended overrides (PartStyle preset_active)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `preset_active_radius_tl` | number | `-1` | Corner override for the active preset swatch; -1 inherits the base swatch radius/corner; 0 = square. |
| `preset_active_radius_tr` | number | `-1` | Corner override for the active preset swatch; -1 inherits the base swatch radius/corner; 0 = square. |
| `preset_active_radius_br` | number | `-1` | Corner override for the active preset swatch; -1 inherits the base swatch radius/corner; 0 = square. |
| `preset_active_radius_bl` | number | `-1` | Corner override for the active preset swatch; -1 inherits the base swatch radius/corner; 0 = square. |
| `preset_active_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `preset_active_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `preset_active_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `preset_active_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `preset_active_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `preset_active_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `preset_active_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `preset_active_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `preset_active_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `preset_active_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `preset_active_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `preset_active_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `preset_active_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `preset_active_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `preset_active_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `preset_active_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `preset_active_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `preset_active_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `preset_active_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `preset_active_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `preset_active_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `preset_active_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `preset_active_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `preset_active_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `preset_active_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |

### Preview strip style props

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `preview_height` | number | `-1` | Preview strip height; -1 -> 24 compact / 36 normal. |
| `preview_radius` | number | `-1` | Uniform preview radius; -1 -> 6 compact / 9 normal. Per-corner: preview_radius_tl/tr/br/bl. |
| `preview_border_color` | string | `""` | Preview border colour; empty -> border. |
| `preview_border_width` | number | `-1` | Preview border width; -1 -> 1; 0 removes the border. |

#### Preview strip extended styling (PartStyle preview)

| Prop | Type | Default | Notes |
| --- | --- | --- | --- |
| `preview_radius_tl` | number | `-1` | Preview strip TL corner radius override; -1 inherits preview_radius; 0 = square. |
| `preview_radius_tr` | number | `-1` | Preview strip TR corner radius override; -1 inherits preview_radius; 0 = square. |
| `preview_radius_br` | number | `-1` | Preview strip BR corner radius override; -1 inherits preview_radius; 0 = square. |
| `preview_radius_bl` | number | `-1` | Preview strip BL corner radius override; -1 inherits preview_radius; 0 = square. |
| `preview_shadow_preset` | string | `""` | "" = no shadow; none/off = off; sm/md/lg = Theme shadow preset; custom = use the single custom layer props below. |
| `preview_shadow_dx` | number | `0` | Single custom shadow layer X offset in px. Used when shadow_preset is empty or custom and a custom prop is non-default; typed PartStyle::shadow_layers supports full stacks. |
| `preview_shadow_dy` | number | `6` | Single custom shadow layer Y offset in px (layer default 6). |
| `preview_shadow_blur` | number | `14` | Single custom shadow layer blur in px (layer default 14). |
| `preview_shadow_spread` | number | `0` | Single custom shadow layer spread in px (layer default 0). |
| `preview_shadow_color` | string | `""` | Single custom layer colour (hex/theme token); empty/invalid -> transparent = Theme::shadow_color. |
| `preview_border_gradient_from` | string | `""` | Border gradient start colour (hex/theme token). from+to = 2 stops; optional mid = 3 stops; empty disables. Invalid stops skipped; fewer than 2 valid stops fall back to solid border. |
| `preview_border_gradient_mid` | string | `""` | Optional border gradient middle stop; empty = two-stop gradient. |
| `preview_border_gradient_to` | string | `""` | Border gradient end colour (hex/theme token). Empty disables. |
| `preview_border_gradient_angle` | number | `0` | Border gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `preview_bg_gradient_from` | string | `""` | Background gradient start colour; replaces solid background when enabled with to. Empty disables; manifest supports 2 or 3 stops (typed API up to 4). |
| `preview_bg_gradient_mid` | string | `""` | Optional background gradient middle stop; empty = two-stop gradient. |
| `preview_bg_gradient_to` | string | `""` | Background gradient end colour; empty disables. |
| `preview_bg_gradient_angle` | number | `0` | Background gradient angle in degrees: 0 = left to right, 90 = top to bottom. |
| `preview_opacity` | number | `-1` | Part opacity 0..1; -1 = unset (1). On the panel this multiplies disabled dimming (x0.55). |
| `preview_border_beam` | boolean | `false` | true enables the default BorderBeam; any non-default beam param also enables it; false with default params = off. |
| `preview_border_beam_width` | number | `-1` | Beam ring thickness in px; -1 = BorderBeam default 1.5; 0 with glow 0 disables. |
| `preview_border_beam_glow` | number | `-1` | Outer glow falloff radius in px; -1 = default 8; 0 = no glow. |
| `preview_border_beam_glow_strength` | number | `-1` | Glow alpha multiplier; -1 = default 0.5. |
| `preview_border_beam_speed` | number | `-1` | Beam travel in turns/s; -1 = default 0.35; 0 = still. |
| `preview_border_beam_angle` | number | `0` | Base rotation in degrees; default 0. |
| `preview_border_beam_softness` | number | `-1` | Bright arc width in radians; -1 = default 0.35. |
| `preview_border_beam_beam` | number | `-1` | Arc intensity 0..1; -1 = default 0.8 (0 = smooth conic only). |
| `preview_border_beam_from` | string | `""` | Beam gradient start colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |
| `preview_border_beam_to` | string | `""` | Beam gradient end colour (hex/theme token); empty/invalid -> transparent = automatic theme beam colours. |


## Style example (typed C++)

```cpp
using namespace bamboo::colorpicker;

ColorPickerProps props;
props.width = 320;
props.compact = false;
props.show_alpha = true;
props.show_preview = true;
props.presets = {"#ffffff", "#e7e5e4", "#d4b499", "#8a9a6b", "#1c1917"};

ColorPickerStyle& s = props.style;

// ── Panel: per-corner radii, layered shadows, border gradient, beam ────
s.panel_background = "surface";
s.panel_border_width = 1.0f;
s.panel_radius = 12.0f;
s.panel.corners.tl = 18.0f;             // other corners inherit 12
s.panel.corners.br = 6.0f;

ShadowLayer ambient;
ambient.dx = 0.0f; ambient.dy = 10.0f; ambient.blur = 28.0f;
ambient.spread = -2.0f; ambient.intensity = 0.9f;
ShadowLayer contact;
contact.dx = 0.0f; contact.dy = 2.0f; contact.blur = 4.0f;
s.panel.shadow_layers = std::vector<ShadowLayer>{ambient, contact};

s.panel.border_gradient = make_gradient("primary", "#8a9a6b", 135.0f);
BorderBeam beam;
beam.width = 1.5f; beam.glow = 8.0f; beam.speed = 0.35f;
s.panel.beam = beam;

// ── SV field + thumb ────────────────────────────────────────────────────
s.gradient_height = 160.0f;
s.gradient_radius = 10.0f;
s.gradient_field.border_gradient = make_gradient("#ffffff", "#000000", 45.0f);
s.gradient_thumb_size = 14.0f;
s.gradient_thumb.shadow = contact;      // single ShadowLayer convenience
s.gradient_thumb.corners.tr = 3.0f;     // square-ish top-right corner

// ── Hue / alpha tracks and thumbs ───────────────────────────────────────
s.hue_track_height = 12.0f;
s.hue_track.shadow_preset = ShadowPreset::Sm;
s.hue_thumb.beam = beam;
s.alpha_track_background = "surface_alt";
s.alpha_thumb.border_gradient = make_gradient("surface", "primary", 90.0f);

// ── Hex row + copy button ───────────────────────────────────────────────
s.input_background = "surface_alt";
s.input_radius = 9.0f;
s.input.corners.tl = 14.0f;
s.input.border_gradient = make_gradient("border", "primary", 0.0f);
s.copy_hover_background = "surface_alt";
s.copy.border_gradient = make_gradient("primary", "#8a9a6b", 90.0f);

// ── Presets (base + hover + active overlays) ────────────────────────────
s.preset_swatch_size = 24.0f;
s.preset_swatch_radius = 7.0f;
s.preset.shadow_preset = ShadowPreset::Sm;
s.preset_hover.border_gradient = make_gradient("fg_muted", "primary", 90.0f);
s.preset_active.border_gradient = make_gradient("primary", "success", 90.0f);
s.preset_active.corners.br = 1.0f;

// ── Preview strip ───────────────────────────────────────────────────────
s.preview.shadow_preset = ShadowPreset::Lg;
s.preview.border_gradient = make_gradient("border", "primary", 0.0f);
s.preview.opacity = 0.95f;

Element el = build(ui, props);
```

### Root chaining after build

The returned `Element` is the actual root panel node, so chain Style mutators
on it. `Element` methods take `Color` values, not theme-token strings
(resolve tokens through `Theme::current()`):

```cpp
using namespace bamboo;

Element el = build(ui, props);
const Theme& t = Theme::current();

ShadowLayer soft;
soft.dy = 8.0f; soft.blur = 20.0f;
ShadowLayer tight;
tight.dy = 2.0f; tight.blur = 4.0f;

el.rounded(14.0f)
  .no_shadow()
  .shadow_stack({soft, tight})
  .border_gradient(t.primary, t.success, 90.0f)
  .border_beam(BorderBeam{2.0f, 10.0f, 0.5f, 0.35f, 0.0f, 0.35f, 0.8f, t.primary,
                          colors::transparent});
```

Since these calls happen after `build()`, they win over `style.panel` values
for the root node. Use `.clear_border_gradient()`, `.no_shadow()` and
`.effect(Effect{})` to clear build-time gradient/shadow/beam if needed.

### Registry example with flat props

```cpp
using namespace bamboo;

Element el = ui.components().create("colorpicker", ui, Props{}
    .set("state_key", "brand")
    .set("value", "#808080")
    .set("show_alpha", true)
    .set("show_preview", true)
    .set("presets", "#ffffff, #8a9a6b, #1c1917")
    .set("panel_radius_tl", 18.0)
    .set("panel_radius_br", 6.0)
    .set("panel_shadow_dy", 10.0)
    .set("panel_shadow_blur", 28.0)
    .set("panel_shadow_color", "#000000")
    .set("panel_border_gradient_from", "primary")
    .set("panel_border_gradient_to", "#8a9a6b")
    .set("panel_border_gradient_angle", 135.0)
    .set("panel_border_beam", true)
    .set("panel_border_beam_width", 1.5)
    .set("panel_border_beam_glow", 8.0)
    .set("gradient_thumb_shadow_preset", "md")
    .set("preset_active_border_gradient_from", "primary")
    .set("preset_active_border_gradient_to", "success")
    .set("preview_shadow_preset", "lg"));
```

The same fields are available through the registry as flat manifest props
(`panel_radius`, `hue_track_height`, `preset_columns`, `copy_icon_color`,
`panel_radius_tl`, `panel_border_gradient_from`, `panel_border_beam_width`, …).
`compact` only scales the sentinel defaults; any explicit style value wins.

## Theme-driven defaults

Every colour default is resolved from `Theme::current()` through
`logic::resolve_style`, so the picker adapts to dark and light themes
automatically. Empty colour strings and invalid values fall back as follows:

| Style props | Theme fallback |
| --- | --- |
| `panel_background` | `surface` |
| `panel_border_color`, `hue_track_border_color`, `alpha_track_border_color`, `input_border_color`, `preset_border_color`, `preview_border_color`, `gradient_border_color`, `copy_border_color` | `border` |
| `gradient_thumb_color`, `hue_thumb_color`, `alpha_thumb_color`, `input_text_color` | `fg` |
| `gradient_thumb_border_color`, `hue_thumb_border_color`, `alpha_thumb_border_color` | `surface` |
| `hue_track_background`, `alpha_track_background`, `input_background`, `copy_hover_background` | `surface_alt` |
| `alpha_checker_color_a` | `surface` |
| `alpha_checker_color_b` | `surface_alt` |
| `input_prefix_color`, `copy_icon_color`, `preset_hover_border_color` | `fg_muted` |
| `preset_active_border_color` | `primary` |
| `copy_background` | `transparent` |
| `copy_radius` | `radius_xs` |
| ShadowLayer/preset shadow colour (transparent) | `Theme::shadow_color` |
| Shadow preset `sm`/`md`/`lg` blur+dy | `Theme::shadow_blur_*` / `Theme::shadow_dy_*` |
| BorderBeam transparent `from`/`to` | automatic theme beam colours (primary -> lighter primary) |
| Panel legacy shadow | `shadow_sm` compact / `shadow_md` normal |
| Thumb legacy shadows | `shadow_sm` |

Accepted style colour formats: `#rgb`, `#rrggbb`, `#rrggbbaa`,
`transparent`/`none`, or theme tokens `bg`, `surface`, `surface_alt`, `fg`,
`fg_muted`, `border`, `primary`, `primary_fg`, `danger`, `success`. Invalid
colours fall back to the field's theme default; for gradient stops invalid
entries are skipped (fewer than 2 valid stops disables the gradient); for
shadows/beam colours empty or invalid resolves to transparent (theme shadow
colour / automatic beam colours).

## Honest limits

- The copy button copies the plain six-digit hex; alpha is stored separately in
  `state_key.a` and is not included in the string returned by
  `colorpicker_selected` or copied.
- There is no eyedropper/pipette screen sampler; the button is copy-only.
- Preset swatches store RGB colours only (no per-preset alpha).
- BamboUI has **no CSS `outline`** or `outline-offset`. Border rings are regular
  borders, border gradients, or `BorderBeam` (a `Style::effect` pass), not a
  separate outline layer. `BorderBeam` occupies the single `Style::effect`
  slot; using another effect on the same node replaces it.
- There is no fluent `Element::clip_path` method; use `PartStyle::clip_path`
  (typed picker parts) or `element.style().clip_path` (root or arbitrary
  Style access).
- Manifest props represent at most **one** custom shadow layer per part and
  at most 3 gradient stops (from/mid/to); full multi-layer `ShadowLayer`
  stacks, `spread_x/y`, `intensity`, per-layer `opacity`, 4-stop gradients,
  explicit stop positions and `clip_path` are typed-C++/root-`Style` only.
- `background_gradient` replaces the solid background rather than layering on
  top; for the SV field it paints behind the fixed saturation/value canvas
  surface.
- `preset_hover` overrides apply to inactive swatches only (the active swatch
  keeps `preset_active`); hover uses the core `hover_style` snapshot (animated
  smooth hover needs the host's normal transition support).
- Border gradients paint only when the part's border width is > 0. The SV
  field and copy button auto-resolve width to `1` from the `-1` sentinel when
  their border gradient is set; explicitly setting `0` removes the ring.
- The hex field has no per-picker focus-border style override: focus is shown
  by the core editable caret/selection, not a themeable ring (the core exposes
  no focus pseudo-style hook for arbitrary nodes). The `#` prefix and editable
  digits are text nodes with text colour/size fields only; they are not
  wrapped in the `PartStyle` surface.
- Sliders are pointer-driven; there is no arrow-key stepping or ARIA/screen
  reader layer.
- `value` prop change detection compares against the last observed prop value;
  re-sending the same string cannot distinguish "controlled reset" from
  "unchanged initial value", so state remains authoritative in that case.
- Decorative gradient/checker/thumb nodes are pointer-transparent to keep the
  drag surface reachable; custom child overlays built by apps should do the
  same with `ignore_pointer()`.
- The 16 checker cells inside `.preview_checker` / `.alpha_checker` are
  unkeyed internal rects; all meaningful part nodes listed above have stable
  keys.

## Bound animations

- Role `enter` → clip `colorpicker/enter/palette_pop` (automatic wiring by the registry).
- Role `click` → clip `colorpicker/click/swatch_pop` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full
catalog and inspiration in [Animation catalog](../guides/animations-catalog.md)
and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
- [Shadows](../guides/shadows.md)