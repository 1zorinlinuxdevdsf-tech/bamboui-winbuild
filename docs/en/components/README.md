---
title: "Component index"
group: components
order: 0
summary: "The 39 components discovered by folder in components/, their typed namespace, and the link to each page with exact manifest props (includes native_surface, shader_surface, canvas, scene3d, 5 React Bits components, and 3 React Bits Canvas2D backgrounds)."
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

> 🌐 [Leer en español](../../es/components/README.md)

# Component index

BamboUI discovers components by folder: each entry below is a real `components/<id>/data/component.json` in the tree, scanned by `cmake/BambooComponents.cmake`. The core names none of them; this table does not invent any either.

There are two ways to create them: through the generic registry (`ui.components().create(id, ui, props)`, with manifest defaults) and through each one's typed API (C++ callbacks when props are not enough). Each page links its public header.

| Id | Component | Typed API | Page |
| --- | --- | --- | --- |
| `base` | Base | `bamboo::base::build(BaseProps)` | [base.md](base.md) |
| `button` | Button | `bamboo::button::build(ButtonProps)` | [button.md](button.md) |
| `checkbox` | Checkbox | `bamboo::checkbox::build(props, ui)` | [checkbox.md](checkbox.md) |
| `code_editor` | CodeEditor | `bamboo::code_editor::build(ui, props)` | [code_editor.md](code_editor.md) |
| `colorpicker` | Color Picker | `bamboo::colorpicker::build(ui, props)` | [colorpicker.md](colorpicker.md) |
| `containers` | Containers | `bamboo::containers::build(props)` | [containers.md](containers.md) |
| `contextmenu` | ContextMenu | `bamboo::menu::build(ContextMenuProps)` | [contextmenu.md](contextmenu.md) |
| `dragdrop` | Drag & Drop | `bamboo::dragdrop::build / apply` | [dragdrop.md](dragdrop.md) |
| `dynamicimage` | Dynamic Image | `bamboo::dynamicimage::build(props)` + `DynamicTexture` | [dynamicimage.md](dynamicimage.md) |
| `effects` | Effects | `bamboo::effects::blur(element, sigma)` | [effects.md](effects.md) |
| `gifviewer` | GIF Viewer | `bamboo::gifviewer::build(props)` | [gifviewer.md](gifviewer.md) |
| `icon` | Icon | `bamboo::icon::set(...).size().color()` | [icon.md](icon.md) |
| `imagecontainer` | ImageContainer | `bamboo::imagecontainer::build(props)` | [imagecontainer.md](imagecontainer.md) |
| `markdown` | Markdown | `bamboo::markdown::view(ui, ViewProps)` | [markdown.md](markdown.md) |
| `input` | Input | `bamboo::field::build(InputProps)` | [input.md](input.md) |
| `multilineinput` | Multiline Input | `bamboo::multilineinput::build(props)` | [multilineinput.md](multilineinput.md) |
| `overlay` | Overlay | `bamboo::overlay::build(props)` | [overlay.md](overlay.md) |
| `resize` | Resize | `bamboo::resize::build(props, ui)` | [resize.md](resize.md) |
| `scroll` | Scroll | `bamboo::scroll::build / apply` | [scroll.md](scroll.md) |
| `select` | Select | `bamboo::select::build(ui, props)` | [select.md](select.md) |
| `shapes` | Shapes | `bamboo::shapes::build(ShapesProps)` | [shapes.md](shapes.md) |
| `native_surface` | Native Surface | `bamboo::native_surface::build / attach(NativeSurface)` | [native_surface.md](native_surface.md) |
| `shader_surface` | Shader Surface | `bamboo::shadersurface::build(ShaderSurfaceProps)` | [shader_surface.md](shader_surface.md) |
| `canvas` | Canvas 2D | `bamboo::canvas::build(CanvasProps)` | [canvas.md](canvas.md) |
| `scene3d` | Scene 3D | `bamboo::scene3d::build(Scene3DProps)` | [scene3d.md](scene3d.md) |
| `aurora` | Aurora (React Bits) | `bamboo::aurora::build(AuroraProps)` | [aurora.md](aurora.md) |
| `tilted_card` | Tilted Card (React Bits) | `bamboo::tiltedcard::build_with_state(TiltedCardProps)` | [tilted_card.md](tilted_card.md) |
| `shiny_text` | Shiny Text (React Bits) | `bamboo::shinytext::build(ShinyTextProps, Ui*)` | [shiny_text.md](shiny_text.md) |
| `count_up` | Count Up (React Bits) | `bamboo::countup::build(CountUpProps, Ui*)` | [count_up.md](count_up.md) |
| `spotlight_card` | Spotlight Card (React Bits) | `bamboo::spotlightcard::build_with_state(SpotlightCardProps, Ui*)` | [spotlight_card.md](spotlight_card.md) |
| `dot_grid` | Dot Grid (React Bits) | `bamboo::dotgrid::build_with_state(DotGridProps)` | [dot_grid.md](dot_grid.md) |
| `particles` | Particles (React Bits) | `bamboo::particles::build_with_state(ParticlesProps)` | [particles.md](particles.md) |
| `waves` | Waves (React Bits) | `bamboo::waves::build_with_state(WavesProps)` | [waves.md](waves.md) |
| `slider` | Slider | `bamboo::slider::build(SliderProps)` | [slider.md](slider.md) |
| `switch` | Switch | `bamboo::toggle::build(props, ui)` | [switch.md](switch.md) |
| `terminal` | Terminal | `bamboo::terminal::build(ui, props)` | [terminal.md](terminal.md) |
| `text` | Text | `registry: create("text", ui, props)` | [text.md](text.md) |
| `titlebar` | Titlebar | `bamboo::titlebar::build(props, ui)` | [titlebar.md](titlebar.md) |
| `tooltip` | Tooltip | `bamboo::tooltip::attach / show / build` | [tooltip.md](tooltip.md) |

## Recurring concepts

- **Sentinel -1**: in radii and shadows, -1 asks for the theme or preset value; 0 is literal. **Empty string** in a color asks for the default token of that prop.
- **Needs Ui**: some builders take `Ui&` because they read or write host state or play a clip. Each one's page says so.
- **Shadow props**: button, contextmenu, input, select, tooltip, and overlay share the shadow_* block (see [Shadows](../guides/shadows.md)).

## GPU and ported components

`native_surface`, `shader_surface`, `canvas`, and `scene3d` are surface components: their node carries a `CustomPaintSource` (`include/bamboo/ui/custom_paint.hpp`) that the renderer compiles into the existing batch or an offscreen target and composites with `Style`. `aurora`, `tilted_card`, `shiny_text`, `count_up`, `spotlight_card`, `dot_grid`, `particles`, and `waves` are 1:1 React Bits ports (MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz); each manifest documents `attribution`/`license`/`source`, and see [Porting React Bits](../guides/porting-reactbits.md).

## Create your own

[Creating a component](creating-a-component.md) explains the complete folder contract.
