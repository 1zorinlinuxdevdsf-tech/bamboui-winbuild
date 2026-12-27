---
title: "Índice de componentes"
group: components
order: 0
summary: "Los 39 componentes descubiertos por carpeta en components/, su namespace tipado y el enlace a su página con las props exactas del manifiesto (incluye native_surface, shader_surface, canvas, scene3d, 5 componentes React Bits y 3 fondos Canvas2D React Bits)."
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

> 🌐 [Read in English](../../en/components/README.md)

# Índice de componentes

BamboUI descubre componentes por carpeta: cada entrada de abajo es un `components/<id>/data/component.json` real del árbol, escaneado por `cmake/BambooComponents.cmake`. El core no nombra ninguno; esta tabla tampoco inventa ninguno.

Hay dos caminos para crearlos: por el registro genérico (`ui.components().create(id, ui, props)`, con defaults del manifiesto) y por la API tipada de cada uno (callbacks C++ cuando los props no bastan). Cada página enlaza su cabecera pública.

| Id | Componente | API tipada | Página |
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
| `effects` | Effects | `bamboo::effects::blur(elemento, sigma)` | [effects.md](effects.md) |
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
| `text` | Text | `registro: create("text", ui, props)` | [text.md](text.md) |
| `titlebar` | Titlebar | `bamboo::titlebar::build(props, ui)` | [titlebar.md](titlebar.md) |
| `tooltip` | Tooltip | `bamboo::tooltip::attach / show / build` | [tooltip.md](tooltip.md) |

## Conceptos que se repiten

- **Centinela -1**: en radios y sombras, -1 pide el valor del tema o del preset; 0 es literal. **String vacío** en un color pide el token por defecto de esa prop.
- **Necesita Ui**: algunos builders reciben `Ui&` porque leen o escriben estado del host o reproducen un clip. La pagina de cada uno lo dice.
- **Props de sombra**: button, contextmenu, input, select, tooltip y overlay comparten el bloque shadow_* (ver [Sombras](../guides/shadows.md)).

## Componentes GPU y portados

`native_surface`, `shader_surface`, `canvas` y `scene3d` son componentes-superficie: su nodo lleva un `CustomPaintSource` (`include/bamboo/ui/custom_paint.hpp`) que el renderer compila en el batch existente o en un target offscreen y compone con `Style`. `aurora`, `tilted_card`, `shiny_text`, `count_up`, `spotlight_card`, `dot_grid`, `particles` y `waves` son ports 1:1 de React Bits (MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz); cada manifiesto documenta `attribution`/`license`/`source` y ver [Portar React Bits](../guides/porting-reactbits.md).

## Crear el tuyo

[Crear un componente](creating-a-component.md) explica el contrato de carpeta completo.
