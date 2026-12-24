---
title: "Styling and theme"
group: guides
order: 20
summary: "Theme and its tokens, Color (rgb/oklch), the component string color grammar, gradients, per-corner radii, borders, and opacity."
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

> 🌐 [Leer en español](../../es/guides/styling-and-theme.md)

# Styling and theme

The short rule: **components never hardcode colors; they read the theme**. `Theme` (`include/bamboo/ui/theme.hpp`, values in `src/ui/theme.cpp`) is a struct of tokens. Switching themes repaints the window without rebuilding components that only read tokens.

## The two themes shipped in the tree

`Theme::dark()` and `Theme::light()` are built in OKLCH with chroma 0 on grays (no blue/violet leak) and a single chromatic accent: bamboo green at hue 152. In dark mode, `primary` is that green; `shadow_color` is premultiplied black with alpha 110, and in light mode it drops to 45 so it does not dirty white.

```cpp
Theme theme = Theme::dark();
theme.bg = rgb(0x0B0B0B);
theme.surface_alt = rgb(0x202020);
Theme::set(theme);
const Theme& t = Theme::current();
```

In a view you receive the theme via `ui.theme()`. In helpers that do not receive `Ui` (a typed builder, a shadow system), `Theme::current()` is the correct read, not a private variable.

## Tokens

| Token | Typical use |
| --- | --- |
| `bg` / `surface` / `surface_alt` | Window background, cards/panels, elevated surfaces |
| `fg` / `fg_muted` | Primary and secondary text |
| `border` | Default stroke of panels, inputs, menus |
| `primary` / `primary_fg` | Primary action and the text on top of it |
| `danger` / `success` | Destructive and success states |
| `shadow_color` + blur/dy per preset | The shadow system (see [Shadows](shadows.md)) |
| `ime_preedit` / `ime_preedit_underline` / `ime_preedit_background` / `ime_preedit_selection` | Inline IME preedit text, underline, background, and selection (see [IME input](input-ime.md)) |
| `ime_candidate_background` / `ime_candidate_text` / `ime_candidate_selected` | Candidate list palette exposed by `ImeService` |

Theme radii: `radius_xs/sm/md/lg/xl` (4/6/10/14/20), plus two specifically named radii — `radius_panel` (layout slots) and `radius_input` (text fields and selects) — because visually they are not the same md. Base typography: `font_size = 15`, `line_height = 1.35`, and the spacing step `space = 4` (the `space(step)` helper returns step times 4 logical px).

## Color

`Color` is a plain RGBA8 struct. Core factories:

```cpp
Color a = rgb(0x2A2A2A);
Color b = rgba(0x000000, 120);
Color c = oklch(0.68f, 0.17f, 152.0f);
Color d = with_alpha(a, 0.5f);
Color e = mix(a, b, 0.5f);
colors::transparent; colors::white; colors::black;
```

## Painting an element by hand

On any `Element` (including a `div()`):

```cpp
Element card = div()
    .flex_col().gap(8.0f).p(16.0f)
    .bg(t.surface)
    .rounded_md()
    .border(1.0f, t.border)
    .opacity(0.9f);

card.bg_gradient(rgb(0x68D391), colors::transparent, 90.0f);
card.clip();
```

- `bg_gradient(from, to, angle)` paints a linear gradient in the node's box: angle in degrees, 0 left-to-right and 90 top-to-bottom. Each stop keeps its alpha, so fading to transparent takes the same path as a regular gradient.
- Per-corner radii: `rounded_tl/tr/br/bl(v)`. Discord's corner (superellipse) is `superellipse(power)` with `rounded` at half the box.
- `border(width, color)` and `border_color(color)` for the stroke; the border keeps its color even when the background is a gradient.

## The string color grammar in components

Component props carry color as a string so manifests are renderer-agnostic. The shared grammar (implemented, e.g., by `shadow::detail::themed` in `ShadowProps.hpp`, declared as the same across all components) accepts:

| Form | Example |
| --- | --- |
| Hex | `"#1a1a1a"`, `"#fff"`, `"#00000080"` |
| Theme token | `"primary"`, `"surface_alt"`, `"border"`, `"fg_muted"` |
| Clear the effect | `"none"` or `"transparent"` |
| Empty string | uses this component's default (varies per prop: read it on its page) |

Recognized tokens are the theme field names: `bg`, `surface`, `surface_alt`, `fg`, `fg_muted`, `border`, `primary`, `primary_fg`, `danger`, `success`. Thus a ghost button is simply a transparent background with its hover, and a panel with per-corner radii uses the same strings as a context menu.

## Hover without fighting layout

Hover is a second paint, not a re-layout: the component stores a `hover_style` copied from its own and the host applies it to the target node (a single node: the deepest hoverable; see [Events and input](events.md)). The change is instant in `App::run`, with no time interpolation. By hand:

```cpp
Style hover = card.style();
hover.bg = t.surface_alt;
card.hover_style(hover);
```

Buttons already do this for you with `hover_background`, `hover_border_color`, and `hover_text_color` (see the `button` page). System details are in [Animations](animations.md).

The hover style also blends the **background effect** (`Style::effect`): glass can swell under the pointer by changing `magnify`, `tint`, or `light` in its `hover_style`, and blur can increase its sigma. See [Effects](../components/effects.md#hover-and-transitions).

## Limits

- An unrecognized color string falls back to the component fallback and breaks nothing: if a color does not show up, check the token name first.
- `opacity` on a node cascades to its subtree (unlike a shadow or an overlay scrim, which multiply only their own paint). To darken the background without dimming the panel, use an overlay (see [Overlays, menus, and tooltips](overlays-menus-tooltips.md)).

## Next steps

- [Shadows](shadows.md) — elevation using the node's own silhouette.
- [Text](text.md) — runs, weights, and typographic scale.
