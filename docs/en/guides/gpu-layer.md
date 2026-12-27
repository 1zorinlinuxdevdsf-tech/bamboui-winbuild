---
title: "Public GPU layer (bamboo::gpu)"
group: guides
order: 170
summary: "Modular GPU API over Dawn separate from the internal renderer: Device, RAII resources, WGSL compilation with diagnostics, hash PipelineCache, bind groups/uniforms/SSBO, custom render passes, offscreen targets, and analytic AA instancing (InstancedShapes)."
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

> 🌐 [Leer en español](../../es/guides/gpu-layer.md)

# Public GPU layer (`bamboo::gpu`)

`include/bamboo/gpu/` exposes a stable GPU layer of its own above Dawn. The internal renderer (`src/render/`) still uses Dawn directly for its hot path, but new modules (`Scene3D`, shader surfaces, post-processes) and apps can talk to `bamboo::gpu` without including Dawn headers or knowing its C++ types.

## Modules

| Header | Responsibility |
| --- | --- |
| `GpuTypes.hpp` | Enums and POD: `TextureFormat`, `BufferUsage`, `TextureUsage`, `ShaderStage`, `BlendMode`, `Topology`, `VertexFormat`, `DepthState`, `GpuLimits`, buffer/texture/sampler/shader descriptors, and `parse_gpu_limits()`/`load_gpu_limits_file()`. |
| `Resources.hpp` | Ref-counted wrappers `Buffer`, `Texture`, `TextureView`, `Sampler`, `ShaderModule`, `BindGroupLayout`, `BindGroup`, `Pipeline`. Copying shares ownership; moving invalidates the source; each wrapper keeps its `DeviceState` alive. |
| `Descriptors.hpp` | `BindGroupEntry` and `PipelineDesc` (entries and complete pipeline state). |
| `Device.hpp` | `Device::create_headless(limits, error)`, `create_headless_from_file()`, resource creation, `compile_shader()`, `write_buffer`/`write_texture`, `read_pixels()`, `create_offscreen_target()`/`resize_offscreen_target()`, `create_command_encoder()`/`submit()`. |
| `PipelineCache.hpp` | `PipelineCache::get_or_create(desc)`, `stats()` (hits/misses/failures/entries/evictions), `pipeline_key_hash(desc)`. |
| `OffscreenTarget.hpp` | Reusable color (+ optional depth) target, views, and resize. |
| `CommandEncoder.hpp` | `CommandEncoder::begin_render_pass(target, desc)`, `RenderPass` (`set_pipeline`, `set_bind_group`, `set_vertex_buffer`, `set_index_buffer`, `set_viewport`, `set_scissor`, `draw`, `draw_indexed`, `end`), and `copy_texture`. |
| `InstancedShapes.hpp` | `AaInstanceList` (pure CPU batch + 240-byte `AaGpuInstance` struct), `InstancedShapes` (GPU batch with cached pipeline/bind group, `add_round_rect/add_ellipse/add_capsule/add_arc/add_polygon/add_triangle`, `set_last_clip`, `upload`, `draw`, `stats`) and analytic SDF + `fwidth` coverage contract (`aa_width`, `softness`, `opacity`). See [instanced-aa.md](instanced-aa.md). |
| `SharedTexture.hpp` | Native shared texture import: `SharedTextureKind` (`DmaBuf`, `EGLImage`, `DXGISharedHandle`, `D3D11Texture2D`, `IOSurface`), `SharedFenceKind` (`None`, `SyncFD`, `DXGISharedHandle`, `MTLSharedEvent`, `EGLSync`), `SharedTextureDesc`/`SharedFenceDesc`, `validate_shared_texture_desc`, `shared_texture_supported`, `shared_fence_supported`, and `SharedTexture` with `begin_access`/`end_access` paired semantics. |

Implementation in `src/gpu/` (`device.cpp`, `resources.cpp`, `shader.cpp`, `bindgroups.cpp`, `pipeline_cache.cpp`, `command.cpp`, `limits.cpp`, `bridge.cpp`). `bridge.hpp` is internal: it connects the renderer's active device (`Renderer::init`) to the public layer and exposes raw handles only to `src/render/`; no public header mentions `wgpu`.

## Controlled WGSL errors

`Device::compile_shader()` awaits Dawn `CompilationInfo` (`GetCompilationInfo`) and returns a `ShaderModule`:

- `valid()` is true only if there are no `Error` messages; warnings are logged with `BAMBOO_WARN` and kept in `diagnostics()`.
- An invalid shader returns `valid() == false`, `diagnostics()` with `error:line:column: message`, and logs `BAMBOO_ERROR`; it does not throw or create a broken module.
- `PipelineCache::get_or_create()` with an invalid shader returns an invalid `Pipeline` with the same diagnostics and caches it (`failures++`), so repeated drawing does not retry compilation.

`Renderer::execute_custom_surface_op()` uses this contract to paint a colored placeholder (theme error color, alpha 0.55, node radius) when a preset's WGSL fails, and logs the error once.

## Pipeline cache

`pipeline_key_hash()` combines with FNV-1a + mixing: WGSL code hash, validity, vertex and fragment entry points, color format, `BlendMode`, topology, cull mode, vertex layout (stride, attributes, formats, offsets), depth state, and `BindGroupLayout` ids in order. `PipelineCache` avoids recreating pipelines every frame and has a configurable maximum (`GpuLimits::pipeline_cache_entries`, or argument to `create_pipeline_cache(max_entries)`), with FIFO eviction counted in `stats().evictions`.

`BlendMode`: `None` (no blend), `Alpha` (SrcAlpha/OneMinusSrcAlpha), `Premultiplied` (One/OneMinusSrcAlpha), and `Additive` (One/One).

## Data-configurable limits

`GpuLimits` can be parsed from JSON with `parse_gpu_limits()` or loaded with `load_gpu_limits_file(path)`:

```json
{
  "max_texture_dimension": 4096,
  "max_offscreen_dimension": 4096,
  "max_bind_groups": 4,
  "max_uniform_buffer_binding_size": 65536,
  "max_storage_buffer_binding_size": 67108864,
  "pipeline_cache_entries": 256,
  "max_shader_diagnostics": 32
}
```

Unknown keys or out-of-range values fail with a message. `create_texture`/`create_offscreen_target` reject sizes above configured limits, `max_shader_diagnostics` truncates diagnostics, and `pipeline_cache_entries` sizes the default cache. The renderer uses default `GpuLimits{}` when wrapping its device.

## Headless Device and custom render

`Device::create_headless()` creates Dawn instance/adapter/device without a window (same display-GPU adapter selection as the window context: Vulkan ICD scoping on Linux, primary-display DXGI LUID on Windows), and `Device::read_pixels()` does copy + `MapAsync` + `WaitAny` and returns unpacked RGBA8 (with channel swap if the texture is BGRA8).

Minimal custom pass example:

```cpp
auto device = bamboo::gpu::Device::create_headless();
auto target = device->create_offscreen_target(128, 128, gpu::TextureFormat::RGBA8Unorm);
auto module = device->compile_shader({.label = "solid", .wgsl = kMyWGSL});
if (!module.valid()) { /* module.diagnostics() */ }
// layout + bind group + cache->get_or_create(pipeline_desc)
auto encoder = device->create_command_encoder();
auto pass = encoder->begin_render_pass(target, {.color_load = gpu::LoadOp::Clear});
pass.set_pipeline(pipeline);
pass.set_bind_group(0, bind_group);
pass.draw(3);
pass.end();
device->submit(*encoder);
auto pixels = device->read_pixels(target.color_texture());
```

`SceneRenderer` (`src/scene3d/renderer.cpp`) is the real consumer of this layer: vertex/index buffers, scene uniforms, object storage buffer, depth buffer, `PipelineCache` per material, and one `CommandEncoder` per render.

## Shared textures

`SharedTexture.hpp` imports native textures through Dawn `SharedTextureMemory`. `SharedTextureDesc` selects a `SharedTextureKind` (`DmaBuf` with DRM fourcc/modifier/planes, `EGLImage` handle, `DXGISharedHandle`, `D3D11Texture2D`, or `IOSurface` handle) and optionally a `SharedFenceDesc` (`SyncFD`, `DXGISharedHandle`, `MTLSharedEvent` with value, or `EGLSync`). `validate_shared_texture_desc()` checks dimensions (<= 16384), format (RGBA8/BGRA8/RGBA16Float), plane count/fds/strides, non-null handles and fence fields before any GPU call. Device creation requests the matching Dawn shared-memory/fence features only when `adapter.HasFeature` reports them (windowed `src/gpu/dawn/context.cpp`, `Device::create_headless`, and `src/gpu/dawn/offscreen.cpp` via `src/gpu/dawn/shared_features.hpp`). `shared_texture_supported(device, kind)` and `shared_fence_supported(device, kind)` probe the enabled device features; import returns an invalid wrapper with a clear error when unsupported or when the backend rejects the descriptor.

```cpp
auto tex = device->import_shared_texture(desc, &error); // Device method
if (tex.valid()) {
    tex.begin_access();          // optional fence wait + Dawn BeginAccess
    // sample tex.view() in an encoder ...
    device->submit(*encoder);
    tex.end_access();            // after submission: Dawn EndAccess (end fences not exported)
}
```

`begin_access` / `end_access` bracket GPU reads; `end_access` must run after the command buffer that samples the texture has been submitted (there is no implicit wait). `NativeSurface`'s SHARED_TEXTURE mode uses this API and ends access in `Renderer` after `m_queue.Submit`, before plugin `release_frame`. D3D11Texture2D descriptor import currently returns a clear unsupported error because these Dawn vendor headers do not expose the D3D11 descriptor struct; DXGI shared handles cover the Windows path. See [Native surfaces](native-surfaces.md).

## Honest limits

- `bamboo::gpu` covers render passes (color + depth, no compute passes or render bundles in the public API). Dawn remains the source of truth for uncaptured validation/errors.
- `Device::read_pixels()` is synchronous (copy + wait) and meant for tests/tools, not the UI loop.
- Bind groups reference full buffers; dynamic offsets exist in the layout but internal consumers use `first_instance`/slots in storage buffers to avoid per-draw bind groups.
- The public API does not expose `wgpu`; projects needing advanced Dawn features can use their own device (the `bridge` layer is internal).

## Tests

`tests/gpu_layer_test.cpp` (`ctest -R gpu_layer`) validates JSON limits, pipeline hash, valid and invalid WGSL compilation with diagnostics, cache hits/misses/failures, resource creation, and a real render pass with readback (GPU part is skipped if no adapter, reported on output). `tests/instanced_aa_test.cpp` (`ctest -R instanced_aa`) validates the analytic AA instancing batch, real fractional edge coverage, shapes/gradient/clip/limits, no-growth steady-state reuse, and Canvas2D integration with readback. Complete guide in [Instancing with analytic AA](instanced-aa.md).
