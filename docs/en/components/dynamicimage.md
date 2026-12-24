---
title: "DynamicImage (dynamicimage)"
group: components
order: 85
summary: "Live image surface fed by a host-owned DynamicTexture: screen preview, camera, video decoder or canvas updated from a producer thread at 60 fps into one persistent GPU texture."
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

> 🌐 [Leer en español](../../es/components/dynamicimage.md)

# DynamicImage — `dynamicimage`

Live image surface fed by a host `DynamicTexture`: screen preview, camera, video decoder, canvas, or game framebuffer. The producer updates frames from its thread; the UI presents them from its own. There are no intermediate files or new textures per frame.

- Manifest: `components/dynamicimage/data/component.json` (id `dynamicimage`, version `0.1.0`)
- Typed API: `bamboo::dynamicimage::build(DynamicImageProps)` + `bamboo::dynamicimage::DynamicTexture`
- Header: `include/bamboo/components/dynamicimage/DynamicImageApi.hpp` (types in `DynamicImageTypes.hpp`)

## How it is created

The texture is a host C++ object, not Props data: it is created once, the producer feeds it, and each build samples it.

```cpp
#include <bamboo/components/dynamicimage/DynamicImageApi.hpp>

auto preview = std::make_shared<bamboo::dynamicimage::DynamicTexture>();

// Hilo productor (captura, cámara, decoder...): sólo el último frame cuenta.
preview->update(frame.data, frame.width, frame.height, frame.stride,
                bamboo::dynamicimage::PixelFormat::BGRA8);

// En la vista:
bamboo::dynamicimage::DynamicImageProps props;
props.texture = preview;
props.width = 860.0f;
props.height = 484.0f;
props.fit = bamboo::dynamicimage::Fit::Contain;
props.radius = 12.0f;
props.background = "#000000";
root.child(bamboo::dynamicimage::build(props));
```

Through the registry (manifest defaults + your props on top), the surface is built **without a frame**, because the texture is typed C++ data and does not travel in `Props` — the same warning `select` documents for its options:

```cpp
Element el = ui.components().create("dynamicimage", ui, Props{});
```

It paints the full chrome (size, fit, per-corner radii, border, background, opacity) and is ready as a placeholder until a typed view feeds it.

## The texture: DynamicTexture

| Method | What it does |
| --- | --- |
| `update(data, width, height, stride_bytes = 0, format = RGBA8)` | Copies a frame into its own RGBA8 storage. `stride_bytes = 0` means packed. `BGRA8` swaps red/blue during the copy (the X11 format and most cameras). Returns `false` without touching the previous frame if input is invalid. |
| `update_rgba(buffer, width, height)` | Adopts an already packed RGBA8 buffer without copying it. |
| `clear()` | Drops the current frame (generation advances: the renderer stops painting the old image). |
| `snapshot()` | Immutable `FrameSnapshot{ rgba, width, height, generation }` for the UI thread. |
| `generation() / width() / height() / has_frame()` | State without copying pixels. `generation() == 0` means "nothing yet". |
| `key()` | Stable, unique key of the instance within the renderer's image cache. |

Mailbox semantics: only the latest frame is kept. A producer faster than the screen drops intermediate frames instead of blocking or queueing. All methods are thread-safe; the cost of `update()` is one copy of the frame into its own buffer (with swap if BGRA).

## Producer at 60 fps (complete example)

The `examples/dynamic_texture` example feeds two textures from a thread (one RGBA8 and one BGRA8) and repaints only when the generation advanced:

```cpp
void producer() {
    std::vector<uint8_t> frame;
    uint32_t n = 0;
    auto next = std::chrono::steady_clock::now();
    while (true) {
        next += std::chrono::milliseconds(16); // ~60 fps
        draw_frame(n++, frame, 640, 360);
        preview->update_rgba(
            std::make_shared<const std::vector<uint8_t>>(frame), 640, 360);
        std::this_thread::sleep_until(next);
    }
}

void arm_timer(Ui& ui) {
    ui.schedule_after(1.0f / 60.0f, [&ui, seen = uint64_t{0}]() mutable {
        if (preview->generation() != seen) {
            seen = preview->generation();
            ui.request_repaint();
        }
        arm_timer(ui);
    });
}
```

The renderer creates **one** GPU texture per instance (key = `DynamicTexture::key()`) and only re-uploads the buffer when the generation or size changed: a static frame pays neither staging copy nor upload. The host decides the repaint cadence (1/60 timer, a binding with `Signal`, or the deadline returned by the producer); `build()` samples the current snapshot on each rebuild.

## Manifest props

Table generated from `components/dynamicimage/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `width` | number | `0` |
| `height` | number | `0` |
| `fit` | string | `"contain"` |
| `radius` | number | `0` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `opacity` | number | `1` |

In the typed API, `width`/`height` at 0 derive from the current frame's aspect ratio (or native pixel size if both are 0, with a 320×180 fallback when frameless), just like in `imagecontainer`.

## Performance and limits

- One persistent texture per instance: the recurring cost is the visible frame's `WriteTexture`, with no decode or resource creation. It takes `width*height*4` bytes in the image cache (shared 64 MiB LRU budget).
- While a frame contains a dynamic texture (and the following frame), the renderer repaints fully instead of using the retained partial path: damage from content outside paint inputs would leave slices of the previous frame. The cost is a full repaint per presented frame, limited to apps using live textures.
- No mipmaps on purpose: for previews and video, linear sampler filtering and downscale in the producer are enough; generating mipmaps per frame would cost more than the upload.
- Input formats: `RGBA8` and `BGRA8` (conversion during the producer copy). NV12 frames from a hardware decoder would need an RGBA conversion before `update_rgba`.
- Upload is of the full frame (no dirty rects): for huge canvases with local changes, splitting into several small textures is better.
- With no frame (or after `clear()`), the node paints only background/border/radius: use it as a natural placeholder while the producer starts.

## Bound animations

- Role `enter` → clip `dynamicimage/enter/fade_scale` (automatic wiring by the registry).
- Role `loop` → clip `dynamicimage/loop/live_breathe` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [ImageContainer](imagecontainer.md) · [GIF Viewer](gifviewer.md) — static and animated images from files
- [Images, icons, and shapes](../guides/images-icons-shapes.md) — the three media paths in BamboUI
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
