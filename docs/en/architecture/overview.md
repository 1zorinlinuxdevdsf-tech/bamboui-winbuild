---
title: "Architecture overview"
group: architecture
order: 10
summary: "The path through a frame in BamboUI: building the view into arena nodes, layout, painting to instances, and one WebGPU render pass. Plus what is deliberately simple at each layer."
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

> 🌐 [Leer en español](../../es/architecture/overview.md)

# Architecture overview

BamboUI is a UI library with a functional view and a GPU renderer, but the
host keeps a **retained scene** and automatically classifies every change.
The view is still a pure function of `(Ui, state)`; what changes is that
a rebuild that only alters painting no longer re-measures or re-places anything, and live
bindings update nodes in place without calling the view.

```text
main ──▶ App::run ──▶ ventana GLFW + superficie Dawn (hilo worker GPU en paralelo)
            │
            ├─ build      view(Ui&) ──▶ Frame (arena reciclada, sin asignaciones en régimen)
            ├─ bindings   apply_style/text (antes de layout) ──▶ valores vivos
            ├─ analyse    RetainedScene ──▶ Skip / Incremental / Full
            ├─ layout     measure/arrange (solo si toca) ──▶ rects, scroll resuelto
            ├─ bindings   bounds sobre rects finales ──▶ progreso/barras
            ├─ publish    devtools (si abierto) publica el árbol colocado
            └─ paint      damage hint explícito o snapshot por ruta ──▶ GPU ──▶ present
```

The default path is described in the
[Retained updates and bindings](../guides/retained-updates.md) guide; the
comparison of the three tiers (automatic default, manual paint-only as an
escape hatch, and legacy rebuild as a fallback) is in the
[decision guide](../guides/paint-only-guide.md).

## Build: handles that write into the arena

`Element` is not an object with children: it is a NodeId. Each fluent
mutator writes to the corresponding `Node` in the current `Frame`
(`include/bamboo/core/frame.hpp`) and returns the same handle. The frame
recycles its capacity between frames (nodes are reused; callbacks are
dropped on reset before unloading a reloadable module, so that
no std::function points to dead code).

During the build, components read the theme, host state, and animation
runtime through `Ui`, and write only nodes and styles.
A component built without `Ui` (tests, headless) is inert for
animation by design.

## Layout: measure, place, scroll (and reuse)

`layout::compute` (`src/layout/layout.cpp`) walks the tree twice:
measure (intrinsic sizes, with a per-generation memo and exact `avail_w`+`avail_h`)
and place (final rects, with the same flex sizing pass and a
per-pass scratch arena). Text is measured through the text stack.

`RetainedScene` (`src/core/retained.{hpp,cpp}`) stores each node's layout
signature and its measurements/geometry. If a rebuild does not change any layout
signature, `analyze()` copies rects and measurements and skips `compute()`. If the layout
change falls inside a box with defined width and height, `relayout_subtree()`
re-places only that branch (`LayoutMode::Incremental`); if it crosses an
auto-sized container, full layout runs. A structural change is reconciled by
persistent path identity (key or index): inside a fixed box only that branch is
re-placed; outside it, it falls back to the full safe path. For
hosts that mark their own changes, the same idea exists as a public API:
`Element::layout_dirty()` + `layout::relayout_dirty()` (`<bamboo/ui/layout.hpp>`).

Smooth scroll does not enter here: `step_scroll` offsets already placed rects
by the eased delta, without re-measuring anything. Details in
[Layout and text](layout-and-text.md).

## Paint: instances, one pass

The renderer turns the laid-out tree into four instance families
(SDF rects, glyphs, images, tessellated triangles) grouped by paint layer,
and draws them in a single WebGPU render pass. Layer order
(`index`) is ascending and also decides hit-testing. Blur effects
run as barriers over the already painted scene. Details in
[Renderer](renderer.md).

## Custom GPU surfaces and post-processing

Besides the four base families, a node can carry a `CustomPaintSource`
(`include/bamboo/ui/custom_paint.hpp`): `shader_surface` (data-driven WGSL with state/event/spring/time passes),
`canvas` (Canvas2D compiled to the SDF/triangle/glyph/image batches), or
`scene3d` (offscreen render with depth). The renderer emits an
`EffectKind::CustomSurface` barrier that renders/compiles the content and composites
it with `Style` (opacity, 2D/3D transform, clip, radius, clip-path, and post
filters); the `content_signature(now)` signature feeds the damage snapshot
to repaint only the node's rect, and `paint_hz` schedules the host wake-up.
WGSL post-process effects (`shaders/effects/<id>/effect.json`) use
the same post-content barrier mechanism as grain, with ping-pong passes
over scratch targets. The public `bamboo::gpu` layer
([GPU guide](../guides/gpu-layer.md)) separates these modules from internal Dawn.
`Style::text_gradient` fills glyphs with a `Gradient` (including one
animated by CSS `background-image`) through a gradient storage buffer
in `shaders/text.wgsl`.

## Updates without rebuild

`Element::bind_style/bg/opacity/text_color/border_color/text/bounds` attach
live values to nodes during the build. The `BindingEngine`
(`src/core/bindings.{hpp,cpp}`) re-evaluates them in place when a
`Signal` or `State` key changes, classifies the change (paint only, `bind_bounds`
geometry override, or layout), and hands the renderer an explicit `DamageHint`
to repaint only the damage. The renderer's structural-path snapshot remains
the fallback for rebuilds, backdrop effects, and unknown
mutations. Each frame also stores its `UpdateMode`
(`global`, `structural`, `layout-incremental`, `paint(bindings)`, `manual`)
for devtools/inspector and `BAMBOO_DAMAGE_DEBUG`. The manual escape hatch
`set_paint_update` is audited with `BAMBOO_PAINT_AUDIT=1` using the same
retained signatures. Details in
[Retained updates and bindings](../guides/retained-updates.md).

## IME input

`App::run` instantiates a `bamboo::ime::ImeService` in `AppState` and exposes
it as `Ui::ime()`. Configuration is loaded at startup from
`BAMBOO_IME_CONFIG`/`BAMBOO_IME*` (`bamboo::ime::ImeConfig::load_from_env`) and
selects a backend from the registry (`ImeBackendRegistry`: real `ibus` over
D-Bus/GIO, `xim` prepared, `fake`, `windows`/`macos` on their platform, or
`none`), with fallback to `auto`/`none` logged. The IBus worker thread
only enqueues events in a queue and wakes the loop with
`glfwPostEmptyEvent`; `ImeService::poll()` dispatches them on the UI thread.

The host integration (`src/core/app.cpp`) keeps the IME client
focused (`focus_client`/`blur_client`) when editable or surface focus
changes, routes keys before global/surface/editor shortcuts,
computes `set_cursor_rect`/`set_surrounding_text`, and mirrors preedit into
`NodeImeState`. The renderer composes inline preedit in editable nodes
(`src/render/renderer.cpp`) and `code_editor` inserts it as a run on the caret
line. Editables store their buffer/undo/redo in `ImeEditableState`
(`include/bamboo/ime/ImeText.hpp`). Full details in
[IME input](../guides/input-ime.md).

## App identity and icon

Startup applies the app identity (`WindowOptions::app`, or the embedded
identity generated by `bamboo_app_metadata` in `app_identity.generated.cpp`)
at two points: before `glfwCreateWindow`, setting the `GLFW_X11_CLASS_NAME`,
`GLFW_X11_INSTANCE_NAME`, and `GLFW_WAYLAND_APP_ID` hints; and after creating
the window, through the platform backend
(`src/platform/desktop/{x11,wayland,win32}.cpp`, `macos.mm`), which writes
`WM_CLASS`, `_GTK_APPLICATION_ID`, `_KDE_NET_WM_DESKTOP_FILE`, multi-scale
`_NET_WM_ICON`, `WM_SETICON`, or the Dock icon as appropriate. The same
`app.bamboo.json` manifest feeds `bamboo_iconpack`, which generates `.desktop`,
metainfo, hicolor icons, `.ico`, `.icns`, `.rc`, and `Info.plist`; user
integration (`App::install_desktop_integration`/`Ui::set_window_icon`) lives in
`src/platform/desktop/icon_theme.cpp` and `src/core/app.cpp`. Details, platform
matrix, and limits are in
[App identity and window icon](../guides/app-icon-identity.md).

## What runs in parallel

Startup overlaps the GPU worker (Dawn device, surface, and pipelines) with
the UI thread's build+layout: that is why the benchmark snapshot separates
`gpu_ms` (UI thread wait) from device/surface/pipelines (worker work). In steady state, a dirty frame rebuilds; with no changes, no frame is presented
(presentation only on changes, as `WindowOptions` declares), and hover, caret, eased scroll, paint-only binding, and
paint-only animation neither rebuild nor run layout.

## Design principles

- **Generic core, components as folders.** The core knows manifests,
  props, and builders; never a concrete id. Adding a component does not touch the
  core (see [Component system](component-system.md)).
- **Data, not code, for anything tunable.** Animations and manifests are JSON;
  C++ only knows the closed vocabulary (easings, channels, prop types).
- **State in the host.** Anything that must survive a rebuild or a module
  swap does not live in the view (see [State](../guides/state.md)).
- **Always one shared library.** libbamboo.so carries Dawn, GLFW,
  HarfBuzz, the font, and the atlas inside: copying the .so is enough to run.

## Declared limits

- Draw order by paint layers with per-family instancing;
  anti-aliasing is analytic (SDF), with no MSAA.
- Retained reconciliation covers paint/layout and structural branches inside
  fixed boxes; a structural change that crosses an auto-sized container
  runs full layout (deliberate fallback). Frames with backdrop effects
  use the classic snapshot/full render path. State clips sampled in `build()` (switch/checkbox) still request a rebuild while
  active (known limit, not migrated in this branch). A layout change
  triggered by a binding runs full `layout::compute()`.
- `bind_bounds` is a geometry override: it does not recompute flex or move children;
  it must stay inside a compatible fixed box.
- The binding engine does not do implicit dependency tracking: sources
  (`Signal`/`State` keys) are declared when attaching the binding.
- Custom GPU surfaces and post-processes have their own limits
  documented in their guides (HDR not supported in shader surf, normal blend in
  Canvas2D, 8 lights/pass in Scene3D, 12 passes per effect barrier).
- Manual paint-only (`set_paint_update`/`request_paint`) is an advanced escape hatch
  for static hot paths; it is not the default path and does not
  update layout/hitboxes/focus/scroll/children.

## Next steps

- [Renderer](renderer.md) — pipelines, shaders, and atlas.
- [Layout and text](layout-and-text.md) — measuring and placing.
- [Component system](component-system.md) — registry and discovery.
