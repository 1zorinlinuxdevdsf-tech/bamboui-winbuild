---
title: "Capa GPU pública (bamboo::gpu)"
group: guides
order: 170
summary: "API GPU modular sobre Dawn separada del renderer interno: Device, recursos RAII, compilación WGSL con diagnósticos, PipelineCache por hash, bind groups/uniforms/SSBO, render passes custom, targets offscreen e instancing con AA analítico (InstancedShapes)."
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

> 🌐 [Read in English](../../en/guides/gpu-layer.md)

# Capa GPU pública (`bamboo::gpu`)

`include/bamboo/gpu/` expone una capa GPU propia y estable por encima de Dawn. El renderer interno (`src/render/`) sigue usando Dawn directamente para su camino caliente, pero los módulos nuevos (`Scene3D`, shader surfaces, post-procesos) y las apps pueden hablar con `bamboo::gpu` sin incluir cabeceras de Dawn ni conocer sus tipos C++.

## Módulos

| Cabecera | Responsabilidad |
| --- | --- |
| `GpuTypes.hpp` | Enums y POD: `TextureFormat`, `BufferUsage`, `TextureUsage`, `ShaderStage`, `BlendMode`, `Topology`, `VertexFormat`, `DepthState`, `GpuLimits`, descriptores de buffer/textura/sampler/shader y `parse_gpu_limits()`/`load_gpu_limits_file()`. |
| `Resources.hpp` | Wrappers ref-counted `Buffer`, `Texture`, `TextureView`, `Sampler`, `ShaderModule`, `BindGroupLayout`, `BindGroup`, `Pipeline`. Copiar comparte dueño; mover deja el origen inválido; cada wrapper mantiene vivo su `DeviceState`. |
| `Descriptors.hpp` | `BindGroupEntry` y `PipelineDesc` (entradas y estado completo de pipeline). |
| `Device.hpp` | `Device::create_headless(limits, error)`, `create_headless_from_file()`, creación de recursos, `compile_shader()`, `write_buffer`/`write_texture`, `read_pixels()`, `create_offscreen_target()`/`resize_offscreen_target()`, `create_command_encoder()`/`submit()`. |
| `PipelineCache.hpp` | `PipelineCache::get_or_create(desc)`, `stats()` (hits/misses/failures/entries/evictions), `pipeline_key_hash(desc)`. |
| `OffscreenTarget.hpp` | Target reutilizable color (+ depth opcional), vistas y resize. |
| `CommandEncoder.hpp` | `CommandEncoder::begin_render_pass(target, desc)`, `RenderPass` (`set_pipeline`, `set_bind_group`, `set_vertex_buffer`, `set_index_buffer`, `set_viewport`, `set_scissor`, `draw`, `draw_indexed`, `end`) y `copy_texture`. |
| `InstancedShapes.hpp` | `AaInstanceList` (batch CPU puro + struct `AaGpuInstance` de 240 bytes), `InstancedShapes` (batch GPU con pipeline/bind group cacheados, `add_round_rect/add_ellipse/add_capsule/add_arc/add_polygon/add_triangle`, `set_last_clip`, `upload`, `draw`, `stats`) y contrato de cobertura analítica SDF + `fwidth` (`aa_width`, `softness`, `opacity`). Ver [instanced-aa.md](instanced-aa.md). |
| `SharedTexture.hpp` | Importación de texturas compartidas nativas: `SharedTextureKind` (`DmaBuf`, `EGLImage`, `DXGISharedHandle`, `D3D11Texture2D`, `IOSurface`), `SharedFenceKind` (`None`, `SyncFD`, `DXGISharedHandle`, `MTLSharedEvent`, `EGLSync`), `SharedTextureDesc`/`SharedFenceDesc`, `validate_shared_texture_desc`, `shared_texture_supported`, `shared_fence_supported` y `SharedTexture` con semántica emparejada `begin_access`/`end_access`. |

Implementación en `src/gpu/` (`device.cpp`, `resources.cpp`, `shader.cpp`, `bindgroups.cpp`, `pipeline_cache.cpp`, `command.cpp`, `limits.cpp`, `bridge.cpp`). `bridge.hpp` es interno: conecta el device activo del renderer (`Renderer::init`) con la capa pública y expone handles crudos solo a `src/render/`; ninguna cabecera pública menciona `wgpu`.

## Errores WGSL controlados

`Device::compile_shader()` espera la `CompilationInfo` de Dawn (`GetCompilationInfo`) y devuelve un `ShaderModule`:

- `valid()` es verdadero solo si no hay mensajes `Error`; los warnings se registran con `BAMBOO_WARN` y quedan en `diagnostics()`.
- Un shader inválido devuelve `valid() == false`, `diagnostics()` con `error:línea:columna: mensaje` y registra `BAMBOO_ERROR`; no lanza ni crea un módulo roto.
- `PipelineCache::get_or_create()` con un shader inválido devuelve un `Pipeline` inválido con los mismos diagnósticos y lo cachea (`failures++`), así un dibujado repetido no reintenta la compilación.

`Renderer::execute_custom_surface_op()` usa este contrato para pintar un placeholder coloreado (color de error del tema, alpha 0.55, radio del nodo) cuando el WGSL de un preset falla, y registra el error una sola vez.

## Pipeline cache

`pipeline_key_hash()` combina con FNV-1a + mezcla: hash del código WGSL, validez, entry points de vértice y fragmento, formato de color, `BlendMode`, topología, cull mode, layout de vértices (stride, atributos, formatos, offsets), estado de profundidad y los ids de los `BindGroupLayout` en orden. `PipelineCache` evita recrear pipelines en cada frame y tiene un máximo configurable (`GpuLimits::pipeline_cache_entries`, o argumento de `create_pipeline_cache(max_entries)`), con evicción FIFO contabilizada en `stats().evictions`.

`BlendMode`: `None` (sin blend), `Alpha` (SrcAlpha/OneMinusSrcAlpha), `Premultiplied` (One/OneMinusSrcAlpha) y `Additive` (One/One).

## Límites configurables por datos

`GpuLimits` se puede parsear desde JSON con `parse_gpu_limits()` o cargar con `load_gpu_limits_file(path)`:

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

Claves desconocidas o fuera de rango fallan con mensaje. `create_texture`/`create_offscreen_target` rechazan tamaños por encima de los límites configurados, `max_shader_diagnostics` trunca diagnósticos y `pipeline_cache_entries` dimensiona el cache por defecto. El renderer usa `GpuLimits{}` por defecto al envolver su device.

## Device headless y render custom

`Device::create_headless()` crea instancia/adapter/device Dawn sin ventana (misma selección de adaptador por GPU de pantalla que el contexto de ventana: filtrado de ICD Vulkan en Linux, LUID DXGI de la pantalla principal en Windows) y `Device::read_pixels()` hace copia + `MapAsync` + `WaitAny` y devuelve RGBA8 desempaquetado (con swap de canales si la textura es BGRA8).

Ejemplo mínimo de pase custom:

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

`SceneRenderer` (`src/scene3d/renderer.cpp`) es el consumidor real de esta capa: buffers de vértices/índices, uniforms de escena, storage buffer de objetos, depth buffer, `PipelineCache` por material y un `CommandEncoder` por render.

## Texturas compartidas

`SharedTexture.hpp` importa texturas nativas mediante `SharedTextureMemory` de Dawn. `SharedTextureDesc` selecciona un `SharedTextureKind` (`DmaBuf` con fourcc/modificador/planos DRM, handle `EGLImage`, `DXGISharedHandle`, `D3D11Texture2D` o handle `IOSurface`) y opcionalmente un `SharedFenceDesc` (`SyncFD`, `DXGISharedHandle`, `MTLSharedEvent` con valor o `EGLSync`). `validate_shared_texture_desc()` valida dimensiones (<= 16384), formato (RGBA8/BGRA8/RGBA16Float), planos/fds/strides, handles no nulos y campos de fence antes de tocar la GPU. La creación de dispositivo pide las features de memoria/fence compartida de Dawn solo cuando `adapter.HasFeature` las reporta (contexto con ventana `src/gpu/dawn/context.cpp`, `Device::create_headless` y `src/gpu/dawn/offscreen.cpp` mediante `src/gpu/dawn/shared_features.hpp`). `shared_texture_supported(device, kind)` y `shared_fence_supported(device, kind)` sondean las features activas del dispositivo; la importación devuelve un wrapper inválido con error claro cuando no hay soporte o el backend rechaza el descriptor.

```cpp
auto tex = device->import_shared_texture(desc, &error); // método de Device
if (tex.valid()) {
    tex.begin_access();          // espera opcional de fence + BeginAccess de Dawn
    // muestrear tex.view() en un encoder ...
    device->submit(*encoder);
    tex.end_access();            // tras enviar: EndAccess de Dawn (end fences no exportados)
}
```

`begin_access`/`end_access` envuelven las lecturas GPU; `end_access` debe ejecutarse después de enviar el command buffer que muestrea la textura (no hay espera implícita). El modo SHARED_TEXTURE de `NativeSurface` usa esta API y termina el acceso en `Renderer` tras `m_queue.Submit`, antes de `release_frame` del plugin. La importación del descriptor D3D11Texture2D devuelve por ahora un error claro de no soportado porque estas cabeceras vendor de Dawn no exponen el struct descriptor D3D11; los handles compartidos DXGI cubren la ruta Windows. Ver [Superficies nativas](native-surfaces.md).

## Límites honestos

- `bamboo::gpu` cubre render passes (color + depth, sin compute passes ni render bundles en la API pública). Dawn sigue siendo la fuente de verdad para validación/errores no capturados.
- `Device::read_pixels()` es síncrono (copia + wait) y está pensado para tests/herramientas, no para el bucle de UI.
- Los bind groups referencian buffers completos; offsets dinámicos existen en el layout pero los consumidores internos usan `first_instance`/slots en storage buffers para evitar bind groups por dibujo.
- La API pública no expone `wgpu`; proyectos que necesiten features avanzadas de Dawn pueden usar su propio device (la capa `bridge` es interna).

## Pruebas

`tests/gpu_layer_test.cpp` (`ctest -R gpu_layer`) valida límites JSON, hash de pipeline, compilación WGSL válida e inválida con diagnósticos, cache hits/misses/failures, creación de recursos y un render pass real con readback (se omite la parte GPU si no hay adapter, informándolo por salida). `tests/instanced_aa_test.cpp` (`ctest -R instanced_aa`) valida el batch de instancing con AA analítico, cobertura fraccional real en bordes, formas/gradiente/clip/límites, reutilización sin crecimiento en régimen y la integración Canvas2D con readback. Guía completa en [Instancing con AA analítico](instanced-aa.md).
