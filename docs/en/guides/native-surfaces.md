---
title: "Native Surfaces (external plugin libraries)"
group: guides
order: 172
summary: "Embed external native shared libraries (.so/.dll/.dylib) as nodes inside a BamboUI window: C ABI, NativeModule/NativeSurface C++ API, PIXELS, SHARED_TEXTURE (Linux DMA-BUF/EGLImage, Windows DXGI, macOS IOSurface), PRIMITIVES to Canvas2D, GPU_COMMANDS C command table, input/IME/focus forwarding, lifecycle, safe shared-texture access and security limits."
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

> 🌐 [Leer en español](../../es/guides/native-surfaces.md)

# Native Surfaces

A **Native Surface** embeds a custom renderer that lives in an external native shared library (`.so`, `.dll` or `.dylib`) as a normal node inside a BamboUI window. The plugin can be a video decoder, a game engine view, a terminal emulator, a web engine or any custom rasterizer. BamboUI owns the node box, layout, Style (radius, opacity, clip, transform, clip-path), local damage and compositing.

The boundary is a **pure C ABI**:

| Header | Role |
| --- | --- |
| `include/bamboo/native/native_surface_c.h` | Versioned POD structs, result codes, modes, shared-texture descriptor, primitive structs, host/plugin/GPU function tables, `bamboo_native_plugin_query`. Pure C (C++ guards provided). |
| `include/bamboo/native/NativeModule.hpp` | `bamboo::native::NativeModule`: RAII loader (`RTLD_NOW \| RTLD_LOCAL` on Linux/macOS, `LoadLibraryA` on Windows), query/ABI/struct_size validation, metadata, safe deferred unload. |
| `include/bamboo/native/NativeSurface.hpp` | `bamboo::native::NativeSurface`: host-owned lifecycle, frame mailbox, input/IME/focus forwarding, invalidation generation, `CustomPaintSource` implementation, renderer accessors. |
| `include/bamboo/components/native_surface/NativeSurfaceApi.hpp` | `native_surface` component: width/height/radius/opacity/paint_hz/paused props, typed `attach()`, registry chrome. |
| `include/bamboo/gpu/SharedTexture.hpp` | Public GPU shared-texture import API used by the SHARED_TEXTURE mode. |

No C++ vtable, `std::function`, STL type or Dawn/wgpu type crosses the plugin boundary. The host is compiled against the same C header as the plugin; C++ objects live entirely on the host side (`src/native/`). The renderer routes `CustomPaintKind::NativeSurface` in `src/render/renderer.cpp` and `src/render/gpu_surfaces.cpp`.

## Modes

| Mode | Frame kind | Plugin provides | Host path |
| --- | --- | --- | --- |
| PIXELS | `BAMBOO_NATIVE_MODE_PIXELS` | CPU RGBA8/BGRA8 pixels, stride, premultiplied flag | Uploads to a persistent RGBA8/BGRA8 GPU texture (`Device::write_texture`), composites through the shared `SurfaceInstance` compositor. |
| SHARED_TEXTURE | `BAMBOO_NATIVE_MODE_SHARED_TEXTURE` | Native shared texture descriptor + optional fence | Imports via `bamboo::gpu::SharedTexture` (Dawn `SharedTextureMemory`), begins/ends access around compositing, samples the imported view. Falls back to PIXELS if the plugin supports it and import/feature is unavailable. |
| PRIMITIVES | `BAMBOO_NATIVE_MODE_PRIMITIVES` | POD vector primitives (rect, round_rect, ellipse, line, polygon, polyline, text) | Converts to a host-owned `canvas::Canvas2D` (`src/native/primitives.cpp`) and paints through `paint_canvas_batches` (SDF/triangles/glyphs). |
| GPU_COMMANDS | `BAMBOO_NATIVE_MODE_GPU_COMMANDS` | `render_gpu` callback emitting passes through the C GPU API | Host creates/reuses one RGBA8 `gpu::OffscreenTarget`, invokes `render_gpu` with a host `CommandEncoder` and target handles, submits its own encoder, then composites the target. |

Auto mode (`NativeSurfaceMode::Auto`) picks the first mode the plugin declares in this order: PIXELS, PRIMITIVES, SHARED_TEXTURE, GPU_COMMANDS. Choose an explicit mode for predictable behaviour.

## Loading and embedding (C++ host API)

```cpp
#include <bamboo/native/NativeModule.hpp>
#include <bamboo/native/NativeSurface.hpp>
#include <bamboo/components/native_surface/NativeSurfaceApi.hpp>

using namespace bamboo;

std::shared_ptr<native::NativeSurface> make_surface(std::string* error) {
    auto module = native::NativeModule::load("/path/to/libmy_plugin.so", error);
    if (!module) return nullptr;
    native::NativeSurfaceOptions options;
    options.mode = native::NativeSurfaceMode::Primitives;
    options.width = 440;
    options.height = 280;
    options.paint_hz = 30.0f; // 0 = static, plugin wakes via host callbacks
    auto surface = native::NativeSurface::create(module, options, error);
    if (!surface) return nullptr;
    return surface;
}
// Inside a view:
Element native_card(Ui& ui, std::shared_ptr<native::NativeSurface> surface) {
    surface->set_repaint_callback([&ui]() { ui.request_repaint(); });
    native_surface::NativeSurfaceProps props;
    props.width = 440;
    props.height = 280;
    props.radius = 16;
    return native_surface::build(props, std::move(surface));
}
```

`NativeModule::load` resolves the exported symbol `bamboo_native_plugin_query`, calls it with `BAMBOO_NATIVE_ABI_VERSION` and validates the returned `bamboo_native_plugin_metadata`:

- `metadata.struct_size` covers the metadata through `api`, `metadata.api_version == BAMBOO_NATIVE_ABI_VERSION`, non-null `api`.
- `api->struct_size >= sizeof(bamboo_native_plugin_api)`, `api->api_version == BAMBOO_NATIVE_ABI_VERSION`, non-null `create`, `destroy` and `paint`.
- `supported_modes` is a non-empty subset of the four mode bits; `id` is non-empty.

Failures fill `error` and return null: missing file, missing symbol, query error, ABI mismatch (there is an explicit test fixture for this), invalid metadata or incomplete API table. `NativeModule::metadata()` exposes the validated `ModuleMetadata` (`id`, `name`, `version`, `description`, `supported_modes`, texture/fence kind masks, flags). `NativeModule::unload()` drops that handle's reference; the shared library stays mapped until every `NativeSurface` and `NativeModule` copy using it is destroyed.

`NativeSurface::create` validates the selected mode against metadata, dimensions (`BAMBOO_NATIVE_MAX_SURFACE_DIMENSION`), scale and `paint_hz`, builds the host API table (log, wake, invalidate, GPU C table), calls `api->create` with `bamboo_native_surface_config` and stores the returned opaque `void* instance`. Errors are returned in `error` and `failed()/error()`; runtime paint/GPU errors also paint the standard danger placeholder unless the plugin recovers on a later invalidated frame.

The `native_surface` component (`components/native_surface/`) adds props `width`, `height`, `radius`, `opacity`, `paint_hz` and `paused`. With no surface the registry form (`ui.components().create("native_surface", ui, props)`) paints a sized rounded chrome placeholder. The typed `native_surface::attach(element, surface)` / `build(props, surface)` wires layout resize, `focusable(true)`, a stable key (derived from the surface pointer when the node has none) and pointer/wheel/key/char/IME-commit callbacks.

## C ABI contract

A plugin exports one symbol:

```c
#include <bamboo/native/native_surface_c.h>

extern "C" BAMBOO_NATIVE_PLUGIN_EXPORT bamboo_native_result
bamboo_native_plugin_query(uint32_t host_abi_version,
                           bamboo_native_plugin_metadata* out) {
    if (!out) return BAMBOO_NATIVE_ERROR_INVALID_ARGUMENT;
    if (host_abi_version != BAMBOO_NATIVE_ABI_VERSION)
        return BAMBOO_NATIVE_ERROR_ABI_MISMATCH;
    out->struct_size = sizeof(*out);
    out->api_version = BAMBOO_NATIVE_ABI_VERSION;
    out->id = "my_plugin";
    out->name = "My Plugin";
    out->version = "1.0.0";
    out->supported_modes = BAMBOO_NATIVE_MODE_PRIMITIVES;
    out->api = &kPluginApi; // static bamboo_native_plugin_api table
    return BAMBOO_NATIVE_OK;
}
```

All structs carry `struct_size` and `api_version` (version 1). Callers zero-initialize descriptors and set `struct_size`; the host rejects smaller sizes with a message instead of reading past them. `BAMBOO_NATIVE_PLUGIN_QUERY_SYMBOL` is `"bamboo_native_plugin_query"`.

The plugin is an ordinary shared module (`add_library(my_plugin MODULE plugin.cpp)` in CMake, or the equivalent compiler invocation) with `include/` on its include path. It only includes `bamboo/native/native_surface_c.h`; it does not link `libbamboo` or Dawn, because every host capability arrives through `bamboo_native_host_api` (including the GPU command table). The repository's `tests/native_surface_plugin.cpp` and `examples/native_surface/plugin.cpp` are complete reference plugins in C++ using only this C header.

### Errors and ownership

- Every fallible host call passes `char* error, size_t error_capacity` (typically `BAMBOO_NATIVE_ERROR_CAPACITY` = 512). The plugin writes a NUL-terminated UTF-8 message (empty on success); the host zeroes the buffer before the call and truncates safely.
- `bamboo_native_result` values: `OK`, `ERROR_INVALID_ARGUMENT`, `ERROR_UNSUPPORTED`, `ERROR_ABI_MISMATCH`, `ERROR_PLUGIN`, `ERROR_GPU`, `ERROR_BUSY`, `ERROR_INVALID_STATE`, `ERROR_INTERNAL`.
- A returned frame (`bamboo_native_frame`) may point to plugin buffers (pixels, primitives, points, text). They must stay valid until the host calls `api->release_frame(instance, frame.frame_id)`. The host releases pending frames in `NativeSurface::frame_complete`, which the renderer calls **after** the frame's command buffer is submitted; calling `frame_complete` before submission is unsafe for shared textures.
- `host->wake()` / `host->invalidate()` may be called from any plugin thread; `invalidate` bumps the invalidation generation and both invoke the repaint callback set by `NativeSurface::set_repaint_callback` synchronously on the calling thread. An app whose plugin invalidates from a worker thread must provide a thread-safe callback that posts to its UI loop (or drive repaint with `paint_hz`). Everything else (create/destroy/paint/resize/set_* / input / render_gpu) is serialized on the host UI/render thread. Do not block the UI thread inside `paint` or `render_gpu`.

### Frame request and release_frame mailbox

`NativeSurface::prepare(now)` is called from the renderer paint/snapshot path. It calls `api->paint` only when the frame token changes: logical size, scale, paint_hz tick (`floor(now * paint_hz)` when animated and not paused), paused/visible/focused state, desired mode, or `invalidation_generation` changed. PIXELS frames are copied into a host-owned tight buffer during `prepare`, so the renderer can re-upload from retained-cache eviction after the plugin frame is released. Calling `prepare` twice for the same frame is idempotent; a static surface (paint_hz 0) only repaints after `request_invalidate()`, input forwarding, resize or plugin-triggered invalidation.

```c
typedef struct bamboo_native_frame_request {
    uint32_t struct_size, api_version;
    uint32_t width, height;               // logical px
    uint32_t pixel_width, pixel_height;   // round(width * scale), clamped
    float scale;
    uint32_t visible, focused, paused;
    uint32_t requested_mode;              // one bamboo_native_mode bit
    uint64_t invalidation_generation;
    uint64_t frame_sequence;
    double time_seconds;
} bamboo_native_frame_request;
```

The plugin fills `bamboo_native_frame` and sets `kind` to one supported mode bit (or `BAMBOO_NATIVE_MODE_NONE` to skip a frame). `frame_id` is passed back to `release_frame`; `premultiplied` marks RGBA8/BGRA8/shared/GPU output as premultiplied (0 = straight alpha). The host keeps one live frame slot and calls `release_frame` before starting the next paint or at `frame_complete`; plugins that need a double buffer should return one of two internally-owned buffers and wait for the release of a frame id before reusing it. The UI thread is never blocked waiting for the plugin.

## Shared textures and fences

`bamboo_native_shared_texture_desc` is the C ABI mirror of `bamboo::gpu::SharedTextureDesc` (`include/bamboo/gpu/SharedTexture.hpp`). Supported kinds and platform features:

| Kind | Descriptor fields | Dawn feature | Status in this tree |
| --- | --- | --- | --- |
| `BAMBOO_NATIVE_TEXTURE_DMA_BUF` / `SharedTextureKind::DmaBuf` | `drm_format` (DRM fourcc), `drm_modifier` (0 = linear), `plane_count` 1..4, `planes[i].fd/offset/stride` | `SharedTextureMemoryDmaBuf` | Implemented on Linux; stride must be >= width * bpp. |
| `BAMBOO_NATIVE_TEXTURE_EGL_IMAGE` / `EGLImage` | `native_handle` = EGLImage | `SharedTextureMemoryEGLImage` | Implemented; the import happens on Linux/EGL-capable backends. |
| `BAMBOO_NATIVE_TEXTURE_DXGI_SHARED_HANDLE` / `DXGISharedHandle` | `native_handle` = DXGI shared HANDLE, `use_keyed_mutex` | `SharedTextureMemoryDXGISharedHandle` | Guarded Windows path using the same Dawn WebGPU API. |
| `BAMBOO_NATIVE_TEXTURE_D3D11_TEXTURE2D` / `D3D11Texture2D` | `native_handle` | `SharedTextureMemoryD3D11Texture2D` | API/validation present; import returns a clear unsupported error because this Dawn vendor header set does not expose the D3D11 descriptor. Use DXGI shared handles. |
| `BAMBOO_NATIVE_TEXTURE_IOSURFACE` / `IOSurface` | `native_handle` = IOSurfaceRef | `SharedTextureMemoryIOSurface` | Guarded macOS path using the same Dawn WebGPU API. |

Optional synchronization fence (`bamboo_native_shared_fence` / `bamboo::gpu::SharedFenceDesc`):

| Fence kind | Fields | Dawn feature |
| --- | --- | --- |
| `BAMBOO_NATIVE_FENCE_NONE` | none | none |
| `BAMBOO_NATIVE_FENCE_SYNC_FD` | `fd` >= 0 | `SharedFenceSyncFD` |
| `BAMBOO_NATIVE_FENCE_DXGI_SHARED_HANDLE` | `handle` | `SharedFenceDXGISharedHandle` |
| `BAMBOO_NATIVE_FENCE_MTL_SHARED_EVENT` | `handle`, `value` | `SharedFenceMTLSharedEvent` |
| `BAMBOO_NATIVE_FENCE_EGL_SYNC` | `handle` | `SharedFenceEGLSync` |

Device creation requests these features **conditionally** when the adapter reports them in three places: the windowed context (`src/gpu/dawn/context.cpp`), `Device::create_headless` (`src/gpu/device.cpp`) and the legacy offscreen device (`src/gpu/dawn/offscreen.cpp`), through `src/gpu/dawn/shared_features.hpp`. Missing features degrade gracefully: the probe helpers return false and import fails with a clear message.

```cpp
#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/SharedTexture.hpp>

std::string error;
bamboo::gpu::SharedTextureDesc desc;
desc.kind = bamboo::gpu::SharedTextureKind::DmaBuf;
desc.width = 1920; desc.height = 1080;
desc.format = bamboo::gpu::TextureFormat::RGBA8Unorm;
desc.drm_format = 0x34324241u; // DRM_FORMAT_ABGR8888 (RGBA8)
desc.plane_count = 1;
desc.planes[0] = {fd, offset, stride};
desc.fence.kind = bamboo::gpu::SharedFenceKind::SyncFD;
desc.fence.fd = acquire_sync_fd;
if (!bamboo::gpu::validate_shared_texture_desc(desc, &error)) { /* report */ }
if (bamboo::gpu::shared_texture_supported(device, desc.kind)) {
    bamboo::gpu::SharedTexture tex = device.import_shared_texture(desc, &error);
    if (tex.valid()) {
        tex.begin_access();               // waits the producer fence / transitions layout
        // encode passes sampling tex.view() into an encoder ...
        device.submit(*encoder);
        tex.end_access();                 // after submission; Dawn EndAccess (end fences not exported)
    }
}
```

Public API in `SharedTexture.hpp`: `validate_shared_texture_desc()`, `shared_texture_supported(device, kind)`, `shared_fence_supported(device, kind)`, `to_string()`, `Device::import_shared_texture(desc, error)`, and `SharedTexture` (`valid`, `kind/width/height/format/premultiplied`, `texture()/view()`, `begin_access(initialized)`, `begin_access(fence, initialized)`, `end_access()`, `in_access()`, `error()`). Validation rejects zero/oversized dimensions, depth formats, missing fourcc, invalid plane counts/fds/strides, null native handles and invalid fence fields before touching the GPU.

Access semantics: import creates the Dawn `SharedTextureMemory` and a texture/view with the memory properties (`TextureBinding` is required). `begin_access` imports/waits the producer fence (if any) and calls Dawn `BeginAccess`; `end_access` calls `EndAccess`. Dawn produces consumer completion fences during `EndAccess`; this wrapper currently discards them, so `end_access()` and `release_frame` are not a GPU-idle signal. The renderer calls `begin_access` before compositing, records the imported pointer in `Renderer::m_pending_native_shared_textures`, and calls `end_access` only after `m_queue.Submit`, before `frame_complete` (and therefore `api->release_frame`). A plugin that recycles a native texture should use a small ring of textures and/or its own producer/consumer fence so a newly written frame cannot race an in-flight composite. A new `frame_serial` creates a new imported `SharedTexture`; the old wrapper stays alive through the pending list until its end access completes.

Fallback: in SHARED_TEXTURE mode, if import fails and metadata supports PIXELS, the renderer calls `NativeSurface::fallback_to_pixels()`; the next `prepare` requests PIXELS (`requested_mode` becomes `BAMBOO_NATIVE_MODE_PIXELS`) and the plugin can answer with a pixel frame. Apps can probe ahead of time with `shared_texture_supported()` and choose PIXELS in `NativeSurfaceOptions` when the GPU/backend cannot import. The same fallback is exercised by `tests/native_surface_test.cpp` on adapters without EGLImage support.

## Vector primitives

A PRIMITIVES frame points to an array of `bamboo_native_primitive` (POD, `struct_size` required) with node-local logical-pixel coordinates and straight RGBA colors in 0..1 (matching Canvas2D color semantics). Kinds:

| Kind | Geometry | Fill | Stroke |
| --- | --- | --- | --- |
| `BAMBOO_NATIVE_PRIMITIVE_RECT` | `x,y,w,h` | `fill_rect` | `stroke_rect` |
| `BAMBOO_NATIVE_PRIMITIVE_ROUND_RECT` | `x,y,w,h,radius` | `fill_round_rect` | `stroke_rect(radius)` |
| `BAMBOO_NATIVE_PRIMITIVE_ELLIPSE` | `cx,cy,rx,ry` | `fill_ellipse` | `stroke_ellipse` |
| `BAMBOO_NATIVE_PRIMITIVE_LINE` | `x0,y0,x1,y1` | falls back to fill color when only fill is set | `draw_line` |
| `BAMBOO_NATIVE_PRIMITIVE_POLYGON` | `points[point_count]`, closed | `fill_polygon` | `stroke_polygon(closed=true)` |
| `BAMBOO_NATIVE_PRIMITIVE_POLYLINE` | `points[point_count]`, `closed` | filled only when `closed` and >=3 points | `stroke_polygon(closed)` |
| `BAMBOO_NATIVE_PRIMITIVE_TEXT` | `text[text_length]` UTF-8, `x,y` baseline, `font_size`, `bold`, `text_align` | `fill_text` | ignored (text is filled) |

Each primitive accepts `has_fill`, `has_stroke`, `stroke_width`, `opacity` and an optional per-primitive clip rectangle (`has_clip`, `clip_x/y/w/h`). `src/native/primitives.cpp` resets the host-owned `Canvas2D` state per primitive for isolation, converts colors/points/text and calls the public Canvas2D methods; the renderer then sends that canvas through the existing `paint_canvas_batches` path (SDF rects, analytic-AA shapes, triangles, glyphs). No plugin vtable is involved. Limits: `BAMBOO_NATIVE_MAX_PRIMITIVES` (65536), `BAMBOO_NATIVE_MAX_POINTS_PER_PRIMITIVE` (65536), `BAMBOO_NATIVE_MAX_TEXT_BYTES` (1 MiB); invalid pointers/counts/non-finite points return a clear error.

## GPU commands (C API)

In GPU_COMMANDS mode the plugin implements `render_gpu(instance, const bamboo_native_gpu_frame*, error, capacity)`. The host creates/reuses one `gpu::OffscreenTarget` per node sized to `round(box.w * scale) x round(box.h * scale)` (clamped to `GpuLimits::max_offscreen_dimension`), passes a host `bamboo::gpu::CommandEncoder` and target as opaque handles in `bamboo_native_gpu_frame`, invokes the callback, submits the encoder and composites the resulting RGBA8 target through the same `SurfaceInstance` compositor as the other modes.

```c
typedef struct bamboo_native_gpu_frame {
    uint32_t struct_size, api_version;
    uint64_t frame_id;
    uint64_t device_generation;
    uint32_t target_width, target_height, target_format, reserved;
    double time_seconds;
    uint64_t invalidation_generation;
    void* host;        // pass to every gpu_api call
    uint64_t encoder;  // opaque, valid only during render_gpu
    uint64_t target;   // opaque, valid only during render_gpu
} bamboo_native_gpu_frame;
```

The function table is `host->gpu` (`bamboo_native_gpu_api`, versioned, with `struct_size`, `api_version`):

- Buffers: `create_buffer`, `destroy_buffer`, `write_buffer`.
- Textures/views/samplers: `create_texture`, `destroy_texture`, `write_texture`, `create_texture_view`, `destroy_texture_view`, `create_sampler`, `destroy_sampler`.
- Shaders/pipelines: `compile_shader` (WGSL + diagnostics buffer), `destroy_shader`, `create_bind_group_layout`, `destroy_bind_group_layout`, `create_bind_group`, `destroy_bind_group`, `create_pipeline` (diagnostics buffer), `destroy_pipeline`.
- Render pass: `begin_render_pass(host, encoder, target, desc)`, `render_pass_set_pipeline`, `render_pass_set_bind_group`, `render_pass_set_vertex_buffer`, `render_pass_set_index_buffer`, `render_pass_set_viewport`, `render_pass_set_scissor`, `render_pass_draw`, `render_pass_draw_indexed`, `end_render_pass`.
- Diagnostics: `last_error(host)` returns the last session error string.

Handles are opaque `uint64_t` (0 = invalid). All resources belong to the host GPU session for one `device_generation`; the host resets the session and its handles when the device changes, so plugins compare `frame->device_generation` and recreate cached shaders/pipelines when it changes. Pipeline creation uses the host `gpu::PipelineCache` (WGSL hash + pipeline state), and shader/pipeline errors are returned in the diagnostics buffer (null handle). Pass handles are invalid after `end_render_pass`; the host also closes an unclosed pass after `render_gpu` returns. The target is RGBA8Unorm without depth; pass descriptors expose color load/clear and optional depth fields coherent with the public `RenderPassDesc`. The plugin should clear or fully overwrite the target each call. Example sequence:

```c
const bamboo_native_gpu_api* gpu = host->gpu;
char diag[512] = {0};
bamboo_native_gpu_shader sh = gpu->compile_shader(frame->host, kQuadWGSL, "quad",
                                                  diag, sizeof(diag));
bamboo_native_gpu_pipeline_desc pd = {0};
pd.struct_size = sizeof(pd);
pd.api_version = BAMBOO_NATIVE_ABI_VERSION;
pd.shader = sh;
pd.vertex_entry = "vs_main";
pd.fragment_entry = "fs_main";
pd.color_format = BAMBOO_NATIVE_GPU_FORMAT_RGBA8_UNORM;
pd.blend = BAMBOO_NATIVE_GPU_BLEND_NONE;
pd.topology = BAMBOO_NATIVE_GPU_TOPOLOGY_TRIANGLE_LIST;
bamboo_native_gpu_pipeline pipe = gpu->create_pipeline(frame->host, &pd, diag, sizeof(diag));
bamboo_native_gpu_render_pass_desc rp = {0};
rp.struct_size = sizeof(rp);
rp.api_version = BAMBOO_NATIVE_ABI_VERSION;
rp.color_load = BAMBOO_NATIVE_GPU_LOAD_CLEAR;
rp.clear_a = 1.0f;
bamboo_native_gpu_render_pass pass =
    gpu->begin_render_pass(frame->host, frame->encoder, frame->target, &rp);
gpu->render_pass_set_pipeline(frame->host, pass, pipe);
gpu->render_pass_set_viewport(frame->host, pass, 0, 0,
                              (float)frame->target_width, (float)frame->target_height,
                              0.0f, 1.0f);
gpu->render_pass_draw(frame->host, pass, 3, 1, 0, 0);
gpu->end_render_pass(frame->host, pass);
```

## Input, focus, IME and invalidation

Input events use GLFW-compatible codes/actions/modifiers and local logical pixel coordinates from the node top-left:

| Event struct | Plugin callback | Host method |
| --- | --- | --- |
| `bamboo_native_pointer_event` (`x,y,buttons,modifiers`) | `pointer_move` | `NativeSurface::pointer_move(x, y, buttons, mods)` |
| `bamboo_native_pointer_event` (`x,y,button,action,modifiers`) | `pointer_button` | `pointer_button`, `pointer_down`, `pointer_up` |
| `bamboo_native_wheel_event` (`dx,dy,modifiers`) | `wheel` | `wheel(dx, dy, mods)` |
| `bamboo_native_key_event` (`key,action,modifiers`) | `key` | `key(key, action, mods)` |
| `bamboo_native_char_event` (`codepoint`) | `char_input` | `char_input(codepoint)` |
| `bamboo_native_focus_event` (`focused`) | `focus_changed` | `set_focus(bool)` |
| `bamboo_native_ime_event` (`text,text_length,cursor`) | `ime_commit`, `ime_preedit` | `ime_commit(text)`, `ime_preedit(text, cursor)` |

Input forwarding is optional per callback (null function pointers are skipped; methods return false). Every accepted event bumps `invalidation_generation()` and wakes the repaint callback, so the next `prepare` acquires a new frame unless the plugin is paused at rest. The `native_surface` component wires pointer down/move/up, hover move, wheel, key, char and IME commit and sets `focusable(true)`; the app chooses keyboard focus with `focusable`/`Ui::request_focus` and calls `surface->set_focus(bool)` if it needs to forward focus changes; `ime_preedit` and pointer-leave are not wired by the component (call the NativeSurface methods directly). Focus/visibility/pause/size changes call `focus_changed`, `set_visible`, `set_paused`, `resize` plugin callbacks and bump the generation; `set_paint_hz` updates the paint_hz cadence.

`NativeSurface` implements `CustomPaintSource` with `CustomPaintKind::NativeSurface`: `paint_hz()`, `animated()`, `prepare(now)`, `content_signature(now)` (mixes frame serial, invalidation generation, mode, size and animation tick), `failed()/error()` and `frame_complete(now)`. Local damage therefore repaints only the node rect when the surface changes, and `paint_hz` schedules the next frame through `Renderer::next_animation_time()`.

## Lifecycle, threading, ABI and security limits

1. Load a `NativeModule`, create a `NativeSurface` with explicit mode and size, keep the surface alive (shared_ptr) while the node is mounted.
2. `prepare()` runs on the renderer thread; it acquires a frame and converts it (host-owned pixel copy for PIXELS, Canvas2D for PRIMITIVES, metadata/converted descriptor for others). PIXELS upload happens during GPU op encoding; SHARED_TEXTURE import/begin_access happens there; GPU_COMMANDS render callback runs there with a host encoder.
3. After the frame command buffer is submitted, the renderer calls `end_access()` on pending shared textures and then `frame_complete()` on custom paints, which calls `release_frame` on the plugin. Never sample plugin pixel/primitive memory after `frame_complete`.
4. Destroy the `NativeSurface` (calls `api->destroy`) before unloading the module reference; `NativeModule::unload` is deferred-safe if other copies/surfaces still hold the library.

Threading: one surface instance is driven serially by the UI/render thread; only `host->wake` and `host->invalidate` may be called from plugin threads, and their repaint callback runs on the calling thread (a worker-driven plugin must post to the UI loop itself). Native plugins are **trusted native code** loaded into the process, not sandboxed; the host still validates all descriptors, dimensions, strides, primitive counts and pointers to turn mistakes into errors instead of out-of-bounds reads. Limits: `BAMBOO_NATIVE_MAX_SURFACE_DIMENSION` 16384, PIXELS max 1 GiB (and width/height <= 16384), primitive/text/point limits above; GPU target dimensions clamp to `GpuLimits::max_offscreen_dimension`; shared textures max 16384 per side and must be RGBA8/BGRA8/RGBA16Float.

## Webview via shared texture

A browser/webview engine can be embedded without copying pixels: the engine renders offscreen to a native surface and exports a `bamboo_native_shared_texture_desc` each frame (for example a Linux DMA-BUF from WebKitGTK/Cef or an EGLImage, a Windows DXGI shared handle from WebView2/D3D11 interop, or an IOSurface from WKWebView). The plugin implements SHARED_TEXTURE:

1. The web engine paints a frame into its native texture and signals an acquire fence (often a sync_file fd, DXGI fence handle or MTLSharedEvent value).
2. The plugin's `paint` returns the descriptor + fence with `premultiplied` set appropriately (browser compositors usually premultiply) and marks the frame's mode SHARED_TEXTURE.
3. The host imports it through `SharedTexture`, calls `begin_access` (waiting the producer fence), samples it in the compositor with radius/clip/transform/opacity, submits, then calls `end_access` after submission. The plugin receives `release_frame` at `frame_complete`; because end fences are not exported yet, the plugin/webview wrapper must keep a texture ring or its own producer/consumer fence before letting the engine overwrite a frame that may still be in flight.
4. The web engine's input events are forwarded through the input callbacks (`pointer_move/button`, `wheel`, `key`, `char`, IME), and the plugin calls `host->invalidate` when a new web frame is ready.

If the platform/GPU lacks the required shared texture feature or the engine can only read back RGBA pixels, use PIXELS (host uploads the stride buffer to a persistent texture) or switch at runtime with `fallback_to_pixels()`. BamboUI does not ship a built-in webview or browser engine; this guide only defines the hosting path. Real engines differ in DRM format/modifier, plane layout, alpha premultiplication, fence ownership and recycling rules; verify the adapter's `shared_texture_supported()` capabilities and keep the producer fence valid until after `begin_access`/import.

## Example and tests

- `examples/native_surface/plugin.cpp` (target `bamboo_native_surface_example_plugin`) draws an animated panel via PRIMITIVES and a gradient via PIXELS; `examples/native_surface/main.cpp` (target `bamboo_native_surface_example`) loads it with `NativeModule::load`, creates a `NativeSurface` in PRIMITIVES mode at 30 Hz, wires `Ui::request_repaint` and embeds it with `native_surface::build`.
- `tests/native_surface_plugin.cpp` implements all four modes and input callbacks for `bamboo_native_surface_tests` (ctest `native_surface`). It covers module errors, ABI mismatch (`tests/native_surface_bad_plugin.cpp`), PIXELS/PRIMITIVES frames, primitive conversion and clip/opacity/text details, input/IME/focus forwarding, invalidation/idempotent prepare, animation ticks, shared descriptor acquisition + fallback, component wiring and headless GPU_COMMANDS readback.
- `tests/shared_texture_test.cpp` (ctest `shared_texture`) covers descriptor validation, feature probes and graceful unsupported import; GPU checks skip when `Device::create_headless` is unavailable and direct import is skipped when the adapter advertises the feature without a real producer.

Build and run:

```bash
cmake --build build -j4
ctest --test-dir build -R "native_surface|shared_texture" --output-on-failure
```

## Honest limits

- D3D11 texture import is blocked by the bundled Dawn headers (no public D3D11Texture2D descriptor); use DXGI shared handles. Windows/macOS paths are compile-guarded with the same Dawn API but are not exercised by the Linux test environment.
- Shared texture import support depends on the active adapter/backend; fallback to PIXELS requires the plugin to support PIXELS and to answer `requested_mode` frames, otherwise the node shows the error placeholder.
- GPU_COMMANDS renders into one RGBA8Unorm target without depth; plugins needing depth/bloom/MSAA must do their own internal passes and present the final RGBA8 target.
- The host does not wait for GPU idle in `end_access`/`frame_complete`, and this wrapper currently discards the end fences produced by Dawn `EndAccess`; `end_access()` is not a GPU-completion signal for the producer. A plugin that recycles a native texture should keep a ring/double buffer and respect its own producer/consumer fence, otherwise it can race an in-flight frame.
- The component's registry form is chrome only (no plugin); typed attach is required to mount content. Input forwarding does not include pointer-leave, scroll phase or preedit composition (use the NativeSurface methods from the host).
- There is no automatic font/theme plumbing into the plugin: PRIMITIVES text uses the Canvas2D default font stack; plugins render text or UI however they want.