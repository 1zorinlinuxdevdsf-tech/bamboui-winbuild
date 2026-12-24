# BamboUI

A native C++20 UI library with a fluent, Tailwind-flavoured API and a 100% GPU
renderer on **WebGPU**. Inspired by GPUI's ergonomics, built without Rust.

```cpp
Element view(Ui& ui) {
    return ui.components()
        .create("base", ui, Props{}.set("padding", 32.0).set("gap", 12.0))
        .child(ui.components().create("text", ui,
                   Props{}.set("value", "Hello, **BamboUI**").set("size", 24.0)))
        .child(ui.components().create("text", ui,
                   Props{}.set("value", "Native C++ · WebGPU · zero Rust")));
}
```

## Why

- **Fluent value semantics.** `div()`, `col()`, `text()` return handles that
  write straight into a per-frame arena. No virtual DOM, no macros, no markup.
- **One renderer, every platform.** Dawn (WebGPU) targets Vulkan, D3D12, Metal
  and `emdawnwebgpu` for the browser. The same WGSL shaders ship everywhere.
- **Components are folders, not core code.** A component is
  `components/<id>/` with `data/component.json` (identity, version, props schema
  and defaults) plus `api/`, `syntax/`, `logic/` and `ui/`. CMake discovers
  every folder, embeds its manifest and pairs it with one C entry point; the
  generic `ComponentRegistry` applies defaults and distributes props. Adding a
  component touches no core file, no switch, no factory list.

## Status

P0 — skeleton + renderer + text.

| Layer | State |
| --- | --- |
| Window (GLFW) | Linux X11 / Wayland · native Windows (MSVC, Win32) |
| GPU context (Dawn) | Linux (Vulkan) · Windows (D3D12; DXC DLLs copied from the Windows SDK) |
| Rounded rects | instanced SDF: fill, border, per-corner radius, shadow, AA |
| Text | FreeType + HarfBuzz, inline markdown, instanced glyph quads, R8 atlas |
| Layout | flex row/column with CSS-compatible shrink (default on, scroll-exempt), grow/basis, wrap, min/max, aspect-ratio, auto-margins, relative/absolute (padding box), block and grid (tracks/fr/auto-fill/span), `fit_content()` |
| Reactivity | `Signal<T>` + `Ui::state()` + retained bindings, automatic paint/layout/structural classification |
| Components | 38 folders discovered by `data/component.json`: base, text, inputs, editors, effects, shapes, dynamicimage, plus `shader_surface` (WGSL con estado multipase, eventos, muelles y tiempo), `canvas`, `scene3d`, five 1:1 React Bits components (`aurora`, `tilted_card`, `shiny_text`, `count_up`, `spotlight_card`) and three Canvas2D React Bits backgrounds (`dot_grid`, `particles`, `waves`) |
| GPU layer | `include/bamboo/gpu/`: public Dawn wrapper (resources, WGSL error diagnostics, `PipelineCache` by content hash, data-driven `GpuLimits`, custom render passes, offscreen targets and instanced analytic-AA shapes via `InstancedShapes`) |
| GPU surfaces | 1:1 React Bits WGSL presets (`aurora`, `plasma`, `orb`, `galaxy`, `ripple_grid` in `shaders/surfaces/*.json + *.wgsl`), native `Canvas2D` compiled to existing SDF/triangle/glyph/image batches, `Scene3D` offscreen renderer (depth, lights, unlit/lit/custom WGSL, instancing) and data-driven WGSL post effects (`shaders/effects/*/effect.json`) |
| IME | Modular `bamboo::ime` service/backend contract (`include/bamboo/ime/`), data-driven `ImeConfig` (JSON/`BAMBOO_IME*`), real Linux IBus backend over D-Bus/GIO (optional `gio-2.0`, real context/focus/cursor/surrounding smoke), XIM/Windows/macOS scaffolded behind platform guards, deterministic `fake` backend, inline theme-token preedit in `input`/`multilineinput`/`code_editor`, commit-only terminal, undo/redo and surrounding text. See [IME guide](docs/en/guides/input-ime.md). |
| App identity & icons | Single `app.bamboo.json` manifest, embedded runtime identity + CMake `bamboo_iconpack` artifacts (`.desktop`/metainfo/hicolor/`.ico`/`.icns`/`.rc`/`Info.plist`), runtime backends (X11 `WM_CLASS`/`_NET_WM_ICON`/`_GTK_APPLICATION_ID`, Wayland `app_id`, Win32 AUMID/`WM_SETICON`, macOS Dock tile), XDG user install/remove, and IconProbe + LuxuryCam pilots. See [English guide](docs/en/guides/app-icon-identity.md) · [Guía en español](docs/es/guides/app-icon-identity.md). |

Known gaps: `clip()` is parsed but not enforced, draw order is rects-then-glyphs
per frame, no MSAA (analytic AA only). The retained scene reuses geometry and
relayouts fixed-box branches incrementally; structural changes outside fixed
boxes still fall back to full layout. Normal apps use retained bindings and the
automatic update path; `Ui::set_paint_update`/`request_paint()` remains an
advanced static-layout escape hatch (auditable with `BAMBOO_PAINT_AUDIT=1`) and
legacy rebuild is the correctness fallback. See
[docs/en/guides/retained-updates.md](docs/en/guides/retained-updates.md) and
[docs/en/guides/paint-only-guide.md](docs/en/guides/paint-only-guide.md).

## Build

Requirements: CMake ≥ 3.22, Ninja, a C++20 compiler, GLFW 3, HarfBuzz,
FreeType, and Dawn (downloaded automatically on first configure).

The repository ships a platform driver so the same tree builds either host:

```bash
./build.sh --linux        # libbamboo.so  -> build/
./build.sh --windows      # bamboo.dll (cross from Linux) -> build-win-msvc/
./build.sh --both --test  # both + headless test suites
```

On a Windows host, the native MSVC driver builds the DLL and all examples
without pkg-config, xwin or Wine:

```powershell
.\build-windows.ps1              # bamboo.dll + examples -> build-win-msvc/
.\build-windows.ps1 -Clean
.\build-windows.ps1 -Tests       # run ctest
```

It needs Visual Studio 2022 C++ Build Tools, CMake, Ninja, Dawn for Windows in
`third_party/dawn-win`, and the vcpkg packages `icu glfw3 freetype
"harfbuzz[freetype]" libwebp tiff` for the `x64-windows-static-md` triplet under
`.win-deps/vcpkg`. Full steps are in
[docs/en/getting-started/install.md](docs/en/getting-started/install.md).

`--windows` (bash) still cross-compiles from Linux with clang in MSVC mode and
needs the toolchain in `.win-deps/` plus `third_party/dawn-win/` (instructions in
[docs/en/getting-started/install.md](docs/en/getting-started/install.md)). Manual
CMake invocations still work:

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/bamboo_text_example
```

Dawn is resolved in this order (`BAMBOO_DAWN_MODE`):

- `local` (default) — `third_party/dawn`
- `download` — fetch the pinned prebuilt release
- `system` — `find_package(Dawn)`

## Embedding in a foreign window

`libbamboo.so` can now be used as a UI subsystem inside another application's
window. Build it with `-DBAMBOO_SHARED=ON` and use the hosted API:

```cpp
#include <bamboo/core/embedded.hpp>

auto ui = bamboo::Embedded::overlay(options, bamboo::Theme::dark(),
    [](bamboo::Ui& ui) { return view(ui); });  // no App::run(), no glfwInit

while (host_running) {
    ui->tick();        // pump events, rebuild if dirty, present one frame
    host_render_3d();
}
```

- **`Embedded::offscreen(theme, build)` is the real embedding path**: no window
  and no surface. Dawn renders into an offscreen texture and `render(w, h)`
  returns premultiplied RGBA that the host composites inside **its own window**
  with its own API (OpenGL, Vulkan, DirectX...). This is what the engine uses.
  It also works headless — no X11 presentation / DRI3 needed.
- `Embedded::overlay(...)` creates a floating transparent window on top of a
  foreign window. Convenient, but it is a separate window.
- `Embedded::attach(window, ...)` reuses a host window dedicated to BamboUI.
- `set_pointer`, `set_mouse_down`, `set_wheel` forward input from the host
  window into the offscreen UI. GLFW ownership stays with the host.

A pure C ABI is available in `<bamboo/embedded_c.h>`:
`bamboo_embedded_create/render/pointer/mouse/destroy`, so any native app can
use `libbamboo.so` without C++ or GLFW.

`App::run()` is unchanged for standalone apps.

## Layout of the tree

```
include/bamboo/component/        core component layer: manifest · props · registry · entry
include/bamboo/components/<id>/  public headers of one component
src/                             core runtime (frame, layout, text, render, gpu, input)
components/<id>/                 data · api · syntax · logic · ui
shaders/                         WGSL, compiled into a header at configure time
examples/                        host windows that consume components
```

Animations are data too: 116 JSON clips live in `animations/` (79 legacy v1 state/hover/press/click/entrance/loop clips plus 37 CSS schema v2 clips covering layout, auto sizes, scroll timelines, 3D transforms, filter chains, clip-path and animated gradients; ShinyText animates its own 14-stop gradient with a 60 Hz timer like the original), are validated and embedded by CMake, and are catalogued with sources and triggers in [docs/en/guides/animations-catalog.md](docs/en/guides/animations-catalog.md). `examples/anim_gallery/` (`bamboo_anim_gallery_example`) shows every clip with real interaction. See [docs/en/guides/animations.md](docs/en/guides/animations.md) for the runtime (progress/direct channels, opt-in hover interpolation, generic manifest wiring, lift) and [docs/en/guides/css-animations.md](docs/en/guides/css-animations.md) for CSS Animations/Transitions parity (timing functions, keyframes, composition, transitions and the `bamboo_anim_css2json` converter).

GPU, 1:1 React Bits backgrounds (WGSL + Canvas2D), Canvas 2D, Scene 3D, post effects and the five ported components are demonstrated in `examples/gpu_showcase` (`bamboo_gpu_showcase_example`). Guides: [GPU layer](docs/en/guides/gpu-layer.md), [Shader surfaces](docs/en/guides/shader-surfaces.md), [Instancing with analytic AA](docs/en/guides/instanced-aa.md), [Canvas 2D](docs/en/guides/canvas-2d.md), [Scene 3D](docs/en/guides/scene-3d.md), [Custom effects](docs/en/guides/custom-effects.md) and [Porting React Bits](docs/en/guides/porting-reactbits.md).

See the [official documentation](docs/en/README.md) ([Español](docs/es/README.md)) — start with [Creating a component](docs/en/components/creating-a-component.md) for the folder and manifest contract, and the [component index](docs/en/components/README.md) for every component and its props. Docs are available in English (`docs/en/`) and Spanish (`docs/es/`). For keyboard composition, see the [IME guide](docs/en/guides/input-ime.md).

## License

BamboUI is MIT-licensed. Bundled Inter is licensed under the SIL Open Font
License 1.1 (`assets/fonts/Inter-LICENSE.txt`). Dawn is BSD-3-Clause.
