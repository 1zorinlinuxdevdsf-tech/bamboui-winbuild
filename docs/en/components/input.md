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

> 🌐 [Leer en español](../../es/components/input.md)

# Input — `input`

Single-line text field with a theme-default surface, per-component style overrides and real horizontal/vertical scroll.

- Manifest: `components/input/data/component.json` (id `input`, version `0.1.0`)
- Typed API: `bamboo::field::build(InputProps)`
- Header: `include/bamboo/components/input/InputApi.hpp`

## How it is created

Careful: the C++ namespace is field, not input. Attach on_text_change to the returned `Element` to read the fresh buffer before the next build (the event bubbles up from the internal editor to the field wrapper).

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("input", ui, Props{});
```

## Scroll and editing

The field mounts a real viewport of the `scroll` component (`bamboo::scroll::ScrollProps scroll` in `InputProps`) around the editable text:

- **Automatic horizontal by default:** if text does not fit the width, the field pans horizontally following the caret (like any input) without drawing a horizontal bar (`scrollbar_x` = `"hidden"`). The offset persists per `name` through the field's scroll key.
- **Visible vertical:** if content exceeds the field height (for example a small `height` or a `value` with line breaks), the real BamboUI vertical bar appears with the style and geometry of the scroll API (`scrollbar` = `"auto"` by default, `scrollbar_width`, colors, gradients, liquid glass, etc.).
- **Disableable:** `scroll: false` in the manifest (or `props.scroll.enabled = false` in the typed API) turns scroll off and clips content without moving the viewport.
- **Axis and appearance:** `scroll_axis` (`"both"`, `"horizontal"`, `"vertical"`), `scroll_horizontal: true`, `scrollbar_x` (`"hidden"`, `"auto"`, `"always"`, `"hover"`, `"inherit"`), and the rest of scrollbar props share exactly the [scroll](scroll.md) API. `scrollbar_x: "inherit"` makes the horizontal bar use the same mode as `scrollbar`. The default `scrollbar_reserve` in input is `false` so bars are overlays and text keeps the full width; vertical fields reserve their gutter.

Typed example:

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

Through the registry:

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

## Manifest props

Table generated from `components/input/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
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

## Limits

- The horizontal bar is hidden by default to replicate native input behavior; enable it with `scrollbar_x="auto"` / `scrollbar_x="always"` or `scroll.mode_x`.
- The vertical bar is only drawn when content actually overflows (`auto` mode). If `scroll` is off, there is no caret panning or bars.
- The internal viewport does not use the field's padding for panning: horizontal padding lives in the editable text and the caret keeps that margin when scrolling.

## Bound animations

- Role `hover` → clip `input/feedback/hover_lift` (automatic wiring by the registry).
- Role `enter` → clip `input/enter/slide_in` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
- [Scroll](../guides/scroll.md)
