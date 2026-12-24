---
title: "Embedding"
group: guides
order: 120
summary: "BamboUI inside another app's window: offscreen (the real engine path, no window or surface), floating overlay, and attach, plus the C ABI for hosts without C++/GLFW."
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

> 🌐 [Leer en español](../../es/guides/embedding.md)

# Embedding

`App::run()` owns the window and the loop. When your app already has its
window — a 3D engine, an existing editor, any host — ask for embedded mode:
the host keeps its main loop and calls `tick()` once per frame. Nothing here calls glfwInit or glfwTerminate: GLFW belongs to the host.

`Embedded` (`include/bamboo/core/embedded.hpp`) offers three modes:

| Mode | Window | When |
| --- | --- | --- |
| `offscreen(theme, build)` | None, no surface | The real embedding path: Dawn renders to an offscreen texture and render(w,h) returns premultiplied RGBA that the host composites inside its own window with its own API (OpenGL, Vulkan, DirectX…). Works headless, without X11 presentation. |
| `overlay(options, theme, build)` | Transparent floating window over the foreign one | Convenient, but it is a separate window. Useful for prototypes and quick overlays. |
| `attach(options, theme, build)` | A GLFWwindow the host creates | Only if that window is dedicated to the UI (its surface belongs to BamboUI). |

## Offscreen: the complete flow

```cpp
#include <bamboo/core/embedded.hpp>

auto ui = bamboo::Embedded::offscreen(bamboo::Theme::dark(),
    [](bamboo::Ui& ui) { return view(ui); });

while (host_running) {
    // El input del host entra por aquí (antes de renderizar el frame):
    ui->set_pointer(mx, my);
    ui->set_mouse_down(down);
    ui->set_wheel(delta);

    std::vector<std::uint8_t> rgba = ui->render(w, h); // 4 bytes/px, top-down
    host_composite_inside_its_window(rgba.data(), w, h);
    host_render_3d();
}
```

`render()` builds, lays out, and paints one frame at the requested size and returns premultiplied RGBA8, ready to composite. In offscreen mode the animation clock is monotonic since `Embedded` creation (it does not depend on `glfwGetTime()` or a window), so animations and `shader_surface` intros also progress headless. In offscreen mode `tick()` with a window is not needed: render() is the pump. In overlay/attach it is: `tick()` pumps events, rebuilds if dirty, and presents a frame; `set_bounds(x, y, w, h)` moves the overlay window, and `invalidate()` forces a rebuild (e.g., after changing a theme token).

## C ABI for hosts without C++

For a pure native host, `include/bamboo/embedded_c.h` exposes opaque handles: neither GLFW nor Dawn nor C++ types cross the boundary.

```c
BambooEmbedded* bamboo_embedded_create(BambooBuildFn build, void* userdata);
int  bamboo_embedded_render(BambooEmbedded* h, int w, int h, uint8_t* rgba, int* out_stride);
void bamboo_embedded_pointer(BambooEmbedded* h, float x, float y);
void bamboo_embedded_mouse(BambooEmbedded* h, int down);
void bamboo_embedded_destroy(BambooEmbedded* h);

/* Helpers para construir la vista sin constructores C++: */
BambooElement* bamboo_element_new(void);
void bamboo_element_set_text(BambooElement* el, BambooUi* ui, const char* value, float size);
void bamboo_element_add_child(BambooElement* parent, BambooElement* child);
```

The host provides the builder: it returns an Element from the `bamboo_element_new()` heap, or NULL for an empty view.

## When to go back to App::run

If the window is yours from start to finish, `App::run()` is the right thing:
less code and view hot-reload included (see
[Hot-reload](hot-reload.md)). Embedding shines when the loop and window owner is someone else.

## Limits

- In overlay, input is owned by the floating window; in offscreen, the host forwards pointer, button, and wheel with the three calls above.
- A host without GLFW cannot use attach/overlay, but can use offscreen and the C ABI.
- **Destroying an offscreen host:** a crash has been reported when destroying the host in one specific headless capture tool (poisoned pointer inside the Renderer destructor), avoidable with `_exit()` instead of destroying. It was not reproduced with the current library in this tree (create → render → destroy cycles, with and without prior render, end cleanly), so treat it as a report scoped to that environment/version, not a confirmed general failure; if you see it, capture the backtrace before applying the workaround.

## Next steps

- [Hot-reload](hot-reload.md) — editing the view with the window open.
