---
title: "Button (button)"
group: components
order: 20
summary: "Clickable single-line label with theme paint, configurable border and hover."
---

> 🌐 [Leer en español](../../es/components/button.md)

# Button — `button`

Clickable single-line label with theme paint, configurable border and hover.

- Manifest: `components/button/data/component.json` (id `button`, version `0.1.0`)
- Typed API: `bamboo::button::build(ButtonProps)`
- Header: `include/bamboo/components/button/ButtonApi.hpp`

## How it is created

button::build(props) returns an Element ready for on_click(fn). An empty color in string props means a theme token.

### Width: explicit `fit_content` and legacy `width`

- `fit_content = true` is the new, explicit path: the button measures its
  label + padding with `Length::Fit` (`Element::fit_width()`) and does not stretch
  on the cross axis.
- `width > 0` sets a width in logical pixels.
- **Deprecated:** `width <= 0` (manifest default `0`) still leaves
  width at `Auto` for compatibility, but it is no longer the recommended path;
  if you migrate code, replace `width = 0` / conditionals with
  `fit_content = true`.

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("button", ui, Props{});
```

## Manifest props

Table generated from `components/button/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `value` | string | `"Button"` |
| `size` | number | `15` |
| `weight` | string | `"semibold"` |
| `width` | number | `0` |
| `fit_content` | boolean | `false` |
| `height` | number | `40` |
| `padding_x` | number | `16` |
| `compact` | boolean | `false` |
| `radius` | number | `-1` |
| `border` | boolean | `true` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `text_color` | string | `""` |
| `align` | string | `"center"` |
| `text_x` | number | `0` |
| `text_y` | number | `0` |
| `hover` | boolean | `true` |
| `hover_background` | string | `""` |
| `hover_border_color` | string | `""` |
| `hover_text_color` | string | `""` |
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
| `leading` | number | `1.2` |
| `padding_left` | number | `-1` |
| `padding_right` | number | `-1` |

## Bound animations

- Role `hover_transition` → clip `global/transition/hover_soft` (automatic wiring by the registry).
- Role `hover` → clip `button/feedback/hover_nudge` (automatic wiring by the registry).
- Role `press` → clip `button/feedback/press_compress` (automatic wiring by the registry).
- Role `click` → clip `button/click/tap_pop` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
