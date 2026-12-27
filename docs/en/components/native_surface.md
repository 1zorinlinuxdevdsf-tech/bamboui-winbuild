---
title: "Native Surface (`native_surface`)"
group: components
order: 305
summary: "Host node that embeds an external native plugin surface through bamboo::native::NativeSurface: width/height/radius/opacity/paint_hz/paused props, typed attach with focus and pointer/wheel/key/char/IME (commit) forwarding, and a registry chrome placeholder when no plugin is attached."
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

> 🌐 [Leer en español](../../es/components/native_surface.md)

# Native Surface (`native_surface`)

Host node that embeds an external native shared-library surface through `bamboo::native::NativeSurface`: a plugin can paint PIXELS, import a SHARED_TEXTURE, emit PRIMITIVES converted to Canvas2D, or emit GPU_COMMANDS through the C GPU table. The node is a `CustomPaintKind::NativeSurface` source composited with Style radius/opacity/clip/transform and local damage.

- Manifest: `components/native_surface/data/component.json`
- Public header: `include/bamboo/components/native_surface/NativeSurfaceApi.hpp`
- Complete contract guide: [Native Surfaces](../guides/native-surfaces.md)

## Manifest props

| Prop | Type | Default |
| --- | --- | --- |
| `width` | number | `320` |
| `height` | number | `180` |
| `radius` | number | `0` |
| `opacity` | number | `1` |
| `paint_hz` | number | `0` |
| `paused` | boolean | `false` |

## Typed API

```cpp
#include <bamboo/components/native_surface/NativeSurfaceApi.hpp>
#include <bamboo/native/NativeModule.hpp>
#include <bamboo/native/NativeSurface.hpp>

std::string error;
auto module = bamboo::native::NativeModule::load("/path/to/plugin.so", &error);
bamboo::native::NativeSurfaceOptions options;
options.mode = bamboo::native::NativeSurfaceMode::Primitives;
options.width = 320;
options.height = 180;
options.paint_hz = 30.0f;
auto surface = bamboo::native::NativeSurface::create(module, options, &error);

bamboo::native_surface::NativeSurfaceProps props;
props.width = 320;
props.height = 180;
props.radius = 12;
props.opacity = 1.0f;
props.paint_hz = 30.0f;
props.paused = false;
bamboo::Element node = bamboo::native_surface::build(props, surface);
// Or attach to an existing element:
// bamboo::native_surface::attach(node, surface);
```

`attach()` sets `custom_paint(surface)`, `focusable(true)`, a stable key when the node has none, syncs size on layout, and forwards:
- pointer down/move/up (local logical px) and hover move (`pointer_move`),
- wheel (`on_wheel` returns the plugin result so consumed events stop scroll),
- key and char (`on_key`/`on_char` return plugin result),
- IME commit (`on_ime_commit`); IME preedit and pointer-leave are available on `NativeSurface` directly but not wired by the component.

Call `surface->set_repaint_callback([&ui]{ ui.request_repaint(); })` so plugin `host->invalidate()/wake()` calls repaint the window. Focus is app-driven (`Ui::request_focus`, `Element::focusable`); call `surface->set_focus(bool)` when focus changes.

## Registry form

`ui.components().create("native_surface", ui, props)` builds the same sized/rounded/opacity node **without** a plugin: it paints a chrome placeholder (theme surface background, border and "Native Surface" label). Mount plugin content through `native_surface::attach()` / `build(props, surface)`.