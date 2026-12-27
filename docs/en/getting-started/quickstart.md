---
title: "Quick start"
group: start
order: 20
summary: "The minimal window explained line by line: WindowOptions, Theme, the view(Ui&) function, and App::run. No magic."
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

> 🌐 [Leer en español](../../es/getting-started/quickstart.md)

# Quick start

Every BamboUI program has the same shape: you describe the window, pick a theme, and hand over a view function. The core takes care of the window, the GPU, layout, and paint. This is, almost verbatim, the `examples/border_resize/` example reduced to the essentials:

```cpp
#include <bamboo/bamboo.hpp>

using namespace bamboo;

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Hola, BamboUI";
    options.width = 800;
    options.height = 500;
    return options;
}

Theme bamboo_app_theme() {
    Theme theme = Theme::dark();
    theme.bg = rgb(0x1E1E1E);
    theme.surface = rgb(0x2A2A2A);
    return theme;
}

Element view(Ui& ui) {
    const Theme& t = ui.theme();
    Element surface = ui.components().create(
        "base", ui, Props{}.set("padding", 32.0).set("gap", 12.0));
    Element title = ui.components().create(
        "text", ui, Props{}.set("value", "Hola, **BamboUI**").set("size", 28.0));
    title.text_color(t.fg);
    surface.child(title);
    return surface;
}

int main() {
    return App::run(bamboo_app_window(), bamboo_app_theme(), view);
}
```

## 1. The three pieces

### The window — `WindowOptions`

`include/bamboo/core/app.hpp` defines it. The default fields are a title `"BamboUI"`, 900×600, `vsync = false` (mailbox presentation when the surface offers it: no scroll judder), and `native_titlebar = true`. With `native_titlebar = false` the window is frameless and the `titlebar` component draws your own bar.

The window size is constrained with `size_limits` (`WindowSizeLimits` in `include/bamboo/core/window_limits.hpp`): `min_width`, `min_height`, `max_width` and `max_height`, where `0` means "no limit" (mapped to `GLFW_DONT_CARE`). The default is a 320×200 minimum with no maximum; `WindowSizeLimits::fixed(w, h)` locks the size and `unlimited()` removes all limits. The same limits apply to the initial size, native resizing and manual/frameless resizing, and can be updated at runtime with `Ui::set_window_size_limits`.

An empty `font_path` means embedded Inter plus system fallback; with a TTF/OTF path you force your default font.

### The theme — `Theme`

`Theme::dark()` and `Theme::light()` (in `src/ui/theme.cpp`) build OKLCH tokens. You can start from one and override fields, as the monochrome example in `examples/text/main.cpp` does:

```cpp
Theme mono = Theme::dark();
mono.bg = rgb(0x0B0B0B);
mono.surface = rgb(0x151515);
mono.fg = rgb(0xF5F5F5);
mono.primary = colors::white;
```

Components read the theme with `ui.theme()` (or `Theme::current()` inside a builder). See [Styling and theme](../guides/styling-and-theme.md).

### The view — `Element view(Ui& ui)`

The view is a normal function. The host calls it on every rebuild, passes it the `Ui` context, and it returns the frame's tree. Do not keep `Element` values across frames: they are handles into a per-frame arena (see [Project structure](project-structure.md)).

`ui.components().create(id, ui, props)` is the gateway to components: the registry applies the defaults from the `components/<id>/data/component.json` manifest and overlays your props.

## 2. Running it

```bash
cmake -S . -B build -G Ninja && cmake --build build -j8
./build/bamboo_text_example
```

`App::run` blocks until the window closes and returns the process exit code. There is an overload without a theme (`App::run(options, build)`) that uses the default theme, and the overload with a theme used by the examples.

## 3. Two ways to say the same thing

The view above uses the registry. The typed API builds the component directly when you want C++ callbacks (the Props path cannot carry functions):

```cpp
#include <bamboo/components/button/ButtonApi.hpp>

button::ButtonProps props;
props.value = "Guardar";
props.compact = true;
props.radius = 8.0f;
Element save = button::build(props);
save.on_click([] { });
```

Both paths end at the same builder: the typed one converts to props where applicable. When to prefer each is covered in the [Component index](../components/README.md).

## Limits

- `App::run` owns the window and the loop. If your app is a 3D engine or already has its own window, do not use it: [Embedding](../guides/embedding.md).
- `Element` handles do not survive the frame that created them.

## Next steps

- [Your first app](your-first-app.md) — controlled state, slider, and switch.
- [Layout](../guides/layout.md) — composing with `div/row/col`.
