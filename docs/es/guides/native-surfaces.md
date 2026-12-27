---
title: "Superficies nativas (plugins en librerías externas)"
group: guides
order: 172
summary: "Incrusta librerías compartidas nativas externas (.so/.dll/.dylib) como nodos dentro de una ventana BamboUI: ABI C, API C++ NativeModule/NativeSurface, PIXELS, SHARED_TEXTURE (Linux DMA-BUF/EGLImage, Windows DXGI, macOS IOSurface), PRIMITIVES a Canvas2D, tabla de comandos GPU C, reenvío de entrada/IME/foco, ciclo de vida, acceso seguro a texturas compartidas y límites de seguridad."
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

> 🌐 [Read in English](../../en/guides/native-surfaces.md)

# Superficies nativas

Una **superficie nativa** incrusta un renderer propio que vive en una librería compartida nativa externa (`.so`, `.dll` o `.dylib`) como un nodo normal dentro de una ventana BamboUI. El plugin puede ser un decodificador de vídeo, la vista de un motor de juego, un emulador de terminal, un motor web o cualquier rasterizador propio. BamboUI posee la caja del nodo, el layout, el Style (radio, opacidad, clip, transform, clip-path), el daño local y la composición.

La frontera es una **ABI C pura**:

| Cabecera | Papel |
| --- | --- |
| `include/bamboo/native/native_surface_c.h` | Structs POD versionados, códigos de resultado, modos, descriptor de textura compartida, primitivas, tablas de funciones host/plugin/GPU y `bamboo_native_plugin_query`. C puro (con guardas C++). |
| `include/bamboo/native/NativeModule.hpp` | `bamboo::native::NativeModule`: loader RAII (`RTLD_NOW \| RTLD_LOCAL` en Linux/macOS, `LoadLibraryA` en Windows), validación de query/ABI/struct_size, metadatos y descarga diferida segura. |
| `include/bamboo/native/NativeSurface.hpp` | `bamboo::native::NativeSurface`: ciclo de vida propiedad del host, buzón de frames, reenvío de entrada/IME/foco, generación de invalidación, implementación de `CustomPaintSource` y accesos para el renderer. |
| `include/bamboo/components/native_surface/NativeSurfaceApi.hpp` | Componente `native_surface`: props width/height/radius/opacity/paint_hz/paused, `attach()` tipado y chrome de registro. |
| `include/bamboo/gpu/SharedTexture.hpp` | API GPU pública de importación de texturas compartidas usada por el modo SHARED_TEXTURE. |

Ninguna vtable C++, `std::function`, tipo STL ni tipo Dawn/wgpu cruza la frontera del plugin. El host se compila contra la misma cabecera C que el plugin; los objetos C++ viven íntegramente en el host (`src/native/`). El renderer enruta `CustomPaintKind::NativeSurface` en `src/render/renderer.cpp` y `src/render/gpu_surfaces.cpp`.

## Modos

| Modo | Tipo de frame | El plugin aporta | Camino del host |
| --- | --- | --- | --- |
| PIXELS | `BAMBOO_NATIVE_MODE_PIXELS` | Píxeles CPU RGBA8/BGRA8, stride y flag premultiplied | Sube a una textura GPU RGBA8/BGRA8 persistente (`Device::write_texture`) y compone con el compositor `SurfaceInstance`. |
| SHARED_TEXTURE | `BAMBOO_NATIVE_MODE_SHARED_TEXTURE` | Descriptor de textura compartida nativa + fence opcional | Importa con `bamboo::gpu::SharedTexture` (`SharedTextureMemory` de Dawn), hace begin/end access alrededor de la composición y muestrea la vista importada. Si falla la importación/feature y el plugin soporta PIXELS, cae a PIXELS. |
| PRIMITIVES | `BAMBOO_NATIVE_MODE_PRIMITIVES` | Primitivas vectoriales POD (rect, round_rect, ellipse, line, polygon, polyline, text) | Convierte a un `canvas::Canvas2D` del host (`src/native/primitives.cpp`) y pinta con `paint_canvas_batches` (SDF/triángulos/glifos). |
| GPU_COMMANDS | `BAMBOO_NATIVE_MODE_GPU_COMMANDS` | Callback `render_gpu` que emite pases con la API GPU C | El host crea/reutiliza un `gpu::OffscreenTarget` RGBA8, llama a `render_gpu` con un `CommandEncoder` y handles de target, envía su propio encoder y compone el target. |

El modo Auto (`NativeSurfaceMode::Auto`) elige el primer modo declarado por el plugin en este orden: PIXELS, PRIMITIVES, SHARED_TEXTURE, GPU_COMMANDS. Conviene elegir un modo explícito para un comportamiento predecible.

## Carga e incrustación (API C++ del host)

```cpp
#include <bamboo/native/NativeModule.hpp>
#include <bamboo/native/NativeSurface.hpp>
#include <bamboo/components/native_surface/NativeSurfaceApi.hpp>

using namespace bamboo;

std::shared_ptr<native::NativeSurface> make_surface(std::string* error) {
    auto module = native::NativeModule::load("/ruta/a/libmi_plugin.so", error);
    if (!module) return nullptr;
    native::NativeSurfaceOptions options;
    options.mode = native::NativeSurfaceMode::Primitives;
    options.width = 440;
    options.height = 280;
    options.paint_hz = 30.0f; // 0 = estático, el plugin despierta con host callbacks
    auto surface = native::NativeSurface::create(module, options, error);
    if (!surface) return nullptr;
    return surface;
}
// Dentro de una vista:
Element native_card(Ui& ui, std::shared_ptr<native::NativeSurface> surface) {
    surface->set_repaint_callback([&ui]() { ui.request_repaint(); });
    native_surface::NativeSurfaceProps props;
    props.width = 440;
    props.height = 280;
    props.radius = 16;
    return native_surface::build(props, std::move(surface));
}
```

`NativeModule::load` resuelve el símbolo exportado `bamboo_native_plugin_query`, lo llama con `BAMBOO_NATIVE_ABI_VERSION` y valida el `bamboo_native_plugin_metadata` devuelto:

- `metadata.struct_size` cubre los metadatos hasta `api`, `metadata.api_version == BAMBOO_NATIVE_ABI_VERSION` y `api` no nulo.
- `api->struct_size >= sizeof(bamboo_native_plugin_api)`, `api->api_version == BAMBOO_NATIVE_ABI_VERSION` y `create`, `destroy`, `paint` no nulos.
- `supported_modes` es un subconjunto no vacío de los cuatro bits de modo; `id` no está vacío.

Los fallos rellenan `error` y devuelven null: archivo inexistente, símbolo ausente, error de query, desajuste de ABI (hay un fixture de test explícito), metadatos inválidos o tabla de API incompleta. `NativeModule::metadata()` expone el `ModuleMetadata` validado (`id`, `name`, `version`, `description`, `supported_modes`, máscaras de tipos de textura/fence, flags). `NativeModule::unload()` suelta la referencia de ese handle; la librería sigue mapeada hasta que se destruyan todas las copias de `NativeSurface` y `NativeModule` que la usan.

`NativeSurface::create` valida el modo elegido contra los metadatos, dimensiones (`BAMBOO_NATIVE_MAX_SURFACE_DIMENSION`), escala y `paint_hz`, construye la tabla host API (log, wake, invalidate, tabla GPU C), llama a `api->create` con `bamboo_native_surface_config` y guarda el `void* instance` opaco. Los errores se devuelven en `error` y en `failed()/error()`; los errores de paint/GPU en tiempo de ejecución pintan el placeholder de peligro estándar salvo que el plugin se recupere en un frame invalidado posterior.

El componente `native_surface` (`components/native_surface/`) aporta los props `width`, `height`, `radius`, `opacity`, `paint_hz` y `paused`. Sin superficie, la forma de registro (`ui.components().create("native_surface", ui, props)`) pinta un chrome redondeado del tamaño indicado. El `native_surface::attach(element, surface)` / `build(props, surface)` tipado cablea resize de layout, `focusable(true)`, una clave estable (derivada del puntero de la superficie si el nodo no tiene) y callbacks de puntero/rueda/teclado/carácter/commit IME.

## Contrato ABI C

Un plugin exporta un símbolo:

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
    out->id = "mi_plugin";
    out->name = "Mi Plugin";
    out->version = "1.0.0";
    out->supported_modes = BAMBOO_NATIVE_MODE_PRIMITIVES;
    out->api = &kPluginApi; // tabla static bamboo_native_plugin_api
    return BAMBOO_NATIVE_OK;
}
```

Todos los structs llevan `struct_size` y `api_version` (versión 1). El llamador pone a cero los descriptores y asigna `struct_size`; el host rechaza tamaños menores con un mensaje en vez de leer de más. `BAMBOO_NATIVE_PLUGIN_QUERY_SYMBOL` es `"bamboo_native_plugin_query"`.

El plugin es un módulo compartido normal (`add_library(my_plugin MODULE plugin.cpp)` en CMake o la invocación equivalente del compilador) con `include/` en su include path. Solo incluye `bamboo/native/native_surface_c.h`; no enlaza `libbamboo` ni Dawn, porque todas las capacidades del host llegan por `bamboo_native_host_api` (incluida la tabla de comandos GPU). `tests/native_surface_plugin.cpp` y `examples/native_surface/plugin.cpp` del repo son plugins de referencia completos en C++ usando solo esta cabecera C.

### Errores y propiedad

- Toda llamada del host que puede fallar pasa `char* error, size_t error_capacity` (normalmente `BAMBOO_NATIVE_ERROR_CAPACITY` = 512). El plugin escribe un mensaje UTF-8 terminado en NUL (vacío si va bien); el host pone a cero el buffer antes de llamar y trunca con seguridad.
- Valores de `bamboo_native_result`: `OK`, `ERROR_INVALID_ARGUMENT`, `ERROR_UNSUPPORTED`, `ERROR_ABI_MISMATCH`, `ERROR_PLUGIN`, `ERROR_GPU`, `ERROR_BUSY`, `ERROR_INVALID_STATE`, `ERROR_INTERNAL`.
- Un frame devuelto (`bamboo_native_frame`) puede apuntar a buffers del plugin (píxeles, primitivas, puntos, texto). Deben seguir vivos hasta que el host llame a `api->release_frame(instance, frame.frame_id)`. El host libera los frames pendientes en `NativeSurface::frame_complete`, que el renderer llama **después** de enviar el command buffer del frame; llamar a `frame_complete` antes de enviar no es seguro para texturas compartidas.
- `host->wake()` / `host->invalidate()` pueden llamarse desde cualquier hilo del plugin; `invalidate` incrementa la generación de invalidación y ambos invocan el callback de repintado fijado por `NativeSurface::set_repaint_callback` de forma síncrona en el hilo llamante. Una app cuyo plugin invalide desde un hilo worker debe dar un callback thread-safe que publique al loop UI (o dirigir el repintado con `paint_hz`). Todo lo demás (create/destroy/paint/resize/set_* / entrada / render_gpu) se serializa en el hilo UI/render del host. No bloquear el hilo UI dentro de `paint` ni `render_gpu`.

### Petición de frame y buzón release_frame

`NativeSurface::prepare(now)` se llama desde el camino de pintado/snapshot del renderer. Solo llama a `api->paint` cuando cambia el token de frame: tamaño lógico, escala, tick de paint_hz (`floor(now * paint_hz)` si está animado y no pausado), estado paused/visible/focused, modo deseado o `invalidation_generation`. Los frames PIXELS se copian a un buffer propio del host en `prepare`, para que el renderer pueda resubirlos si se desaloja la caché retenida después de liberar el frame del plugin. Llamar a `prepare` dos veces en el mismo frame es idempotente; una superficie estática (paint_hz 0) solo repinta tras `request_invalidate()`, reenvío de entrada, resize o invalidación lanzada por el plugin.

```c
typedef struct bamboo_native_frame_request {
    uint32_t struct_size, api_version;
    uint32_t width, height;               // px lógicos
    uint32_t pixel_width, pixel_height;   // round(width * scale), acotado
    float scale;
    uint32_t visible, focused, paused;
    uint32_t requested_mode;              // un bit bamboo_native_mode
    uint64_t invalidation_generation;
    uint64_t frame_sequence;
    double time_seconds;
} bamboo_native_frame_request;
```

El plugin rellena `bamboo_native_frame` y pone `kind` a un bit de modo soportado (o `BAMBOO_NATIVE_MODE_NONE` para omitir el frame). `frame_id` vuelve a `release_frame`; `premultiplied` marca la salida RGBA8/BGRA8/compartida/GPU como premultiplicada (0 = alfa recto). El host mantiene una ranura de frame viva y llama a `release_frame` antes de iniciar el siguiente paint o en `frame_complete`; los plugins que necesiten doble buffer deben devolver uno de dos buffers propios y esperar la liberación de un frame id antes de reutilizarlo. El hilo UI nunca se bloquea esperando al plugin.

## Texturas compartidas y fences

`bamboo_native_shared_texture_desc` es el espejo ABI C de `bamboo::gpu::SharedTextureDesc` (`include/bamboo/gpu/SharedTexture.hpp`). Tipos soportados y features por plataforma:

| Tipo | Campos del descriptor | Feature de Dawn | Estado en este árbol |
| --- | --- | --- | --- |
| `BAMBOO_NATIVE_TEXTURE_DMA_BUF` / `SharedTextureKind::DmaBuf` | `drm_format` (fourcc DRM), `drm_modifier` (0 = linear), `plane_count` 1..4, `planes[i].fd/offset/stride` | `SharedTextureMemoryDmaBuf` | Implementado en Linux; el stride debe ser >= width * bpp. |
| `BAMBOO_NATIVE_TEXTURE_EGL_IMAGE` / `EGLImage` | `native_handle` = EGLImage | `SharedTextureMemoryEGLImage` | Implementado; la importación ocurre en backends Linux/EGL. |
| `BAMBOO_NATIVE_TEXTURE_DXGI_SHARED_HANDLE` / `DXGISharedHandle` | `native_handle` = HANDLE compartido DXGI, `use_keyed_mutex` | `SharedTextureMemoryDXGISharedHandle` | Ruta Windows protegida con la misma API WebGPU de Dawn. |
| `BAMBOO_NATIVE_TEXTURE_D3D11_TEXTURE2D` / `D3D11Texture2D` | `native_handle` | `SharedTextureMemoryD3D11Texture2D` | API/validación presentes; la importación devuelve un error claro de no soportado porque estas cabeceras vendor de Dawn no exponen el descriptor D3D11. Usar handles compartidos DXGI. |
| `BAMBOO_NATIVE_TEXTURE_IOSURFACE` / `IOSurface` | `native_handle` = IOSurfaceRef | `SharedTextureMemoryIOSurface` | Ruta macOS protegida con la misma API WebGPU de Dawn. |

Fence de sincronización opcional (`bamboo_native_shared_fence` / `bamboo::gpu::SharedFenceDesc`):

| Tipo de fence | Campos | Feature de Dawn |
| --- | --- | --- |
| `BAMBOO_NATIVE_FENCE_NONE` | ninguno | ninguna |
| `BAMBOO_NATIVE_FENCE_SYNC_FD` | `fd` >= 0 | `SharedFenceSyncFD` |
| `BAMBOO_NATIVE_FENCE_DXGI_SHARED_HANDLE` | `handle` | `SharedFenceDXGISharedHandle` |
| `BAMBOO_NATIVE_FENCE_MTL_SHARED_EVENT` | `handle`, `value` | `SharedFenceMTLSharedEvent` |
| `BAMBOO_NATIVE_FENCE_EGL_SYNC` | `handle` | `SharedFenceEGLSync` |

La creación de dispositivo pide estas features **condicionalmente** cuando el adaptador las reporta en tres sitios: el contexto con ventana (`src/gpu/dawn/context.cpp`), `Device::create_headless` (`src/gpu/device.cpp`) y el dispositivo offscreen legado (`src/gpu/dawn/offscreen.cpp`), mediante `src/gpu/dawn/shared_features.hpp`. Si faltan, degrada con elegancia: los helpers de sondeo devuelven false y la importación falla con un mensaje claro.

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
if (!bamboo::gpu::validate_shared_texture_desc(desc, &error)) { /* informar */ }
if (bamboo::gpu::shared_texture_supported(device, desc.kind)) {
    bamboo::gpu::SharedTexture tex = device.import_shared_texture(desc, &error);
    if (tex.valid()) {
        tex.begin_access();               // espera el fence productor / cambia layout
        // codificar pases muestreando tex.view() en un encoder ...
        device.submit(*encoder);
        tex.end_access();                 // tras enviar; EndAccess de Dawn (end fences no exportados)
    }
}
```

API pública en `SharedTexture.hpp`: `validate_shared_texture_desc()`, `shared_texture_supported(device, kind)`, `shared_fence_supported(device, kind)`, `to_string()`, `Device::import_shared_texture(desc, error)` y `SharedTexture` (`valid`, `kind/width/height/format/premultiplied`, `texture()/view()`, `begin_access(initialized)`, `begin_access(fence, initialized)`, `end_access()`, `in_access()`, `error()`). La validación rechaza dimensiones cero/excesivas, formatos de profundidad, fourcc ausente, cuentas/fds/strides inválidos, handles nativos nulos y campos de fence inválidos antes de tocar la GPU.

Semántica de acceso: la importación crea el `SharedTextureMemory` de Dawn y una textura/vista con las propiedades de memoria (`TextureBinding` es obligatorio). `begin_access` importa/espera el fence productor (si hay) y llama a `BeginAccess` de Dawn; `end_access` llama a `EndAccess`. Dawn produce fences de finalización del consumidor en `EndAccess`; este wrapper los descarta por ahora, así que `end_access()` y `release_frame` no son una señal de GPU idle. El renderer llama a `begin_access` antes de componer, guarda el puntero importado en `Renderer::m_pending_native_shared_textures` y llama a `end_access` solo después de `m_queue.Submit`, antes de `frame_complete` (y por tanto de `api->release_frame`). Un plugin que recicle una textura nativa debe usar un anillo pequeño de texturas y/o su propio fence productor/consumidor para que un frame nuevo no compita con un composite en vuelo. Un `frame_serial` nuevo crea un `SharedTexture` importado nuevo; el wrapper viejo sigue vivo en la lista pendiente hasta que termina su end access.

Fallback: en modo SHARED_TEXTURE, si falla la importación y los metadatos soportan PIXELS, el renderer llama a `NativeSurface::fallback_to_pixels()`; el siguiente `prepare` pide PIXELS (`requested_mode` pasa a `BAMBOO_NATIVE_MODE_PIXELS`) y el plugin puede responder con un frame de píxeles. Las apps pueden sondear antes con `shared_texture_supported()` y elegir PIXELS en `NativeSurfaceOptions` cuando la GPU/backend no pueda importar. El mismo fallback lo ejerce `tests/native_surface_test.cpp` en adaptadores sin soporte EGLImage.

## Primitivas vectoriales

Un frame PRIMITIVES apunta a un array de `bamboo_native_primitive` (POD, `struct_size` obligatorio) con coordenadas locales al nodo en píxeles lógicos y colores RGBA rectos en 0..1 (misma semántica que Canvas2D). Tipos:

| Tipo | Geometría | Relleno | Trazo |
| --- | --- | --- | --- |
| `BAMBOO_NATIVE_PRIMITIVE_RECT` | `x,y,w,h` | `fill_rect` | `stroke_rect` |
| `BAMBOO_NATIVE_PRIMITIVE_ROUND_RECT` | `x,y,w,h,radius` | `fill_round_rect` | `stroke_rect(radius)` |
| `BAMBOO_NATIVE_PRIMITIVE_ELLIPSE` | `cx,cy,rx,ry` | `fill_ellipse` | `stroke_ellipse` |
| `BAMBOO_NATIVE_PRIMITIVE_LINE` | `x0,y0,x1,y1` | usa el color de relleno si solo hay fill | `draw_line` |
| `BAMBOO_NATIVE_PRIMITIVE_POLYGON` | `points[point_count]`, cerrado | `fill_polygon` | `stroke_polygon(closed=true)` |
| `BAMBOO_NATIVE_PRIMITIVE_POLYLINE` | `points[point_count]`, `closed` | solo rellena si `closed` y >=3 puntos | `stroke_polygon(closed)` |
| `BAMBOO_NATIVE_PRIMITIVE_TEXT` | `text[text_length]` UTF-8, `x,y` línea base, `font_size`, `bold`, `text_align` | `fill_text` | ignorado (el texto se rellena) |

Cada primitiva acepta `has_fill`, `has_stroke`, `stroke_width`, `opacity` y un rect de clip opcional por primitiva (`has_clip`, `clip_x/y/w/h`). `src/native/primitives.cpp` reinicia el estado del `Canvas2D` propiedad del host por primitiva para aislarlas, convierte colores/puntos/texto y llama a los métodos públicos de Canvas2D; el renderer envía ese canvas por el camino existente `paint_canvas_batches` (rects SDF, formas AA analíticas, triángulos, glifos). No interviene ninguna vtable del plugin. Límites: `BAMBOO_NATIVE_MAX_PRIMITIVES` (65536), `BAMBOO_NATIVE_MAX_POINTS_PER_PRIMITIVE` (65536), `BAMBOO_NATIVE_MAX_TEXT_BYTES` (1 MiB); punteros/cuentas inválidos o puntos no finitos devuelven un error claro.

## Comandos GPU (API C)

En modo GPU_COMMANDS el plugin implementa `render_gpu(instance, const bamboo_native_gpu_frame*, error, capacity)`. El host crea/reutiliza un `gpu::OffscreenTarget` por nodo del tamaño `round(box.w * scale) x round(box.h * scale)` (acotado a `GpuLimits::max_offscreen_dimension`), pasa un `bamboo::gpu::CommandEncoder` del host y el target como handles opacos en `bamboo_native_gpu_frame`, invoca el callback, envía el encoder y compone el target RGBA8 resultante con el mismo compositor `SurfaceInstance` que los demás modos.

```c
typedef struct bamboo_native_gpu_frame {
    uint32_t struct_size, api_version;
    uint64_t frame_id;
    uint64_t device_generation;
    uint32_t target_width, target_height, target_format, reserved;
    double time_seconds;
    uint64_t invalidation_generation;
    void* host;        // pasar a cada llamada de gpu_api
    uint64_t encoder;  // opaco, válido solo durante render_gpu
    uint64_t target;   // opaco, válido solo durante render_gpu
} bamboo_native_gpu_frame;
```

La tabla de funciones es `host->gpu` (`bamboo_native_gpu_api`, versionada, con `struct_size`, `api_version`):

- Buffers: `create_buffer`, `destroy_buffer`, `write_buffer`.
- Texturas/vistas/samplers: `create_texture`, `destroy_texture`, `write_texture`, `create_texture_view`, `destroy_texture_view`, `create_sampler`, `destroy_sampler`.
- Shaders/pipelines: `compile_shader` (WGSL + buffer de diagnósticos), `destroy_shader`, `create_bind_group_layout`, `destroy_bind_group_layout`, `create_bind_group`, `destroy_bind_group`, `create_pipeline` (buffer de diagnósticos), `destroy_pipeline`.
- Render pass: `begin_render_pass(host, encoder, target, desc)`, `render_pass_set_pipeline`, `render_pass_set_bind_group`, `render_pass_set_vertex_buffer`, `render_pass_set_index_buffer`, `render_pass_set_viewport`, `render_pass_set_scissor`, `render_pass_draw`, `render_pass_draw_indexed`, `end_render_pass`.
- Diagnóstico: `last_error(host)` devuelve el último error de la sesión.

Los handles son `uint64_t` opacos (0 = inválido). Todos los recursos pertenecen a la sesión GPU del host para una `device_generation`; el host reinicia la sesión y sus handles cuando cambia el dispositivo, así que los plugins comparan `frame->device_generation` y recrean shaders/pipelines cacheados al cambiar. La creación de pipelines usa el `gpu::PipelineCache` del host (hash de WGSL + estado), y los errores de shader/pipeline se devuelven en el buffer de diagnósticos (handle nulo). Los handles de pase son inválidos tras `end_render_pass`; el host también cierra un pase abierto al volver de `render_gpu`. El target es RGBA8Unorm sin profundidad; los descriptores de pase exponen carga/clear de color y campos opcionales de profundidad coherentes con `RenderPassDesc` público. El plugin debe limpiar o sobreescribir por completo el target en cada llamada. Secuencia de ejemplo:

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

## Entrada, foco, IME e invalidación

Los eventos usan códigos/acciones/modificadores compatibles con GLFW y coordenadas locales en píxeles lógicos desde la esquina superior izquierda del nodo:

| Struct de evento | Callback del plugin | Método del host |
| --- | --- | --- |
| `bamboo_native_pointer_event` (`x,y,buttons,modifiers`) | `pointer_move` | `NativeSurface::pointer_move(x, y, buttons, mods)` |
| `bamboo_native_pointer_event` (`x,y,button,action,modifiers`) | `pointer_button` | `pointer_button`, `pointer_down`, `pointer_up` |
| `bamboo_native_wheel_event` (`dx,dy,modifiers`) | `wheel` | `wheel(dx, dy, mods)` |
| `bamboo_native_key_event` (`key,action,modifiers`) | `key` | `key(key, action, mods)` |
| `bamboo_native_char_event` (`codepoint`) | `char_input` | `char_input(codepoint)` |
| `bamboo_native_focus_event` (`focused`) | `focus_changed` | `set_focus(bool)` |
| `bamboo_native_ime_event` (`text,text_length,cursor`) | `ime_commit`, `ime_preedit` | `ime_commit(text)`, `ime_preedit(text, cursor)` |

El reenvío de entrada es opcional por callback (los punteros nulos se omiten; los métodos devuelven false). Todo evento aceptado incrementa `invalidation_generation()` y despierta el callback de repintado, así que el siguiente `prepare` adquiere un frame nuevo salvo que el plugin esté pausado en reposo. El componente `native_surface` cablea pointer down/move/up, hover move, wheel, key, char e IME commit y pone `focusable(true)`; la app elige el foco de teclado con `focusable`/`Ui::request_focus` y llama a `surface->set_focus(bool)` si necesita reenviar cambios de foco; `ime_preedit` y pointer-leave no los cablea el componente (llamar directamente a los métodos de NativeSurface). Los cambios de foco/visibilidad/pausa/tamaño llaman a los callbacks `focus_changed`, `set_visible`, `set_paused`, `resize` del plugin e incrementan la generación; `set_paint_hz` actualiza la cadencia.

`NativeSurface` implementa `CustomPaintSource` con `CustomPaintKind::NativeSurface`: `paint_hz()`, `animated()`, `prepare(now)`, `content_signature(now)` (mezcla serial de frame, generación de invalidación, modo, tamaño y tick de animación), `failed()/error()` y `frame_complete(now)`. Así el daño local repinta solo el rect del nodo cuando cambia la superficie, y `paint_hz` programa el siguiente frame mediante `Renderer::next_animation_time()`.

## Ciclo de vida, hilos, ABI y límites de seguridad

1. Cargar un `NativeModule`, crear un `NativeSurface` con modo y tamaño explícitos, mantener viva la superficie (shared_ptr) mientras el nodo esté montado.
2. `prepare()` corre en el hilo del renderer; adquiere un frame y lo convierte (copia propia de píxeles para PIXELS, Canvas2D para PRIMITIVES, metadatos/descriptor convertido para los demás). La subida PIXELS ocurre al codificar la operación GPU; la importación/begin_access SHARED_TEXTURE ocurre ahí; el callback GPU_COMMANDS corre ahí con un encoder del host.
3. Tras enviar el command buffer del frame, el renderer llama a `end_access()` en las texturas compartidas pendientes y después a `frame_complete()` en los custom paints, que llama a `release_frame` del plugin. Nunca muestrear memoria de píxeles/primitivas del plugin después de `frame_complete`.
4. Destruir el `NativeSurface` (llama a `api->destroy`) antes de soltar la referencia del módulo; `NativeModule::unload` es seguro de forma diferida si otras copias/superficies aún mantienen la librería.

Hilos: una instancia de superficie se maneja en serie por el hilo UI/render; solo `host->wake` y `host->invalidate` pueden llamarse desde hilos del plugin, y su callback de repintado corre en el hilo llamante (un plugin con worker debe publicar al loop UI por su cuenta). Los plugins nativos son **código nativo confiable** cargado en el proceso, sin sandbox; el host aun así valida todos los descriptores, dimensiones, strides, cuentas de primitivas y punteros para convertir errores en mensajes en vez de lecturas fuera de rango. Límites: `BAMBOO_NATIVE_MAX_SURFACE_DIMENSION` 16384, PIXELS máximo 1 GiB (y width/height <= 16384), límites de primitivas/texto/puntos arriba; las dimensiones del target GPU se acotan a `GpuLimits::max_offscreen_dimension`; las texturas compartidas máximo 16384 por lado y deben ser RGBA8/BGRA8/RGBA16Float.

## Webview mediante textura compartida

Un motor de navegador/webview puede incrustarse sin copiar píxeles: el motor renderiza offscreen a una superficie nativa y exporta un `bamboo_native_shared_texture_desc` por frame (por ejemplo un DMA-BUF de Linux desde WebKitGTK/Cef o un EGLImage, un handle compartido DXGI de Windows desde WebView2/interop D3D11, o un IOSurface de WKWebView). El plugin implementa SHARED_TEXTURE:

1. El motor web pinta un frame en su textura nativa y señala un fence de adquisición (a menudo un fd sync_file, un handle de fence DXGI o un valor MTLSharedEvent).
2. El `paint` del plugin devuelve el descriptor + fence con `premultiplied` correcto (los compositores de navegador suelen premultiplicar) y marca el modo del frame como SHARED_TEXTURE.
3. El host lo importa con `SharedTexture`, llama a `begin_access` (esperando el fence productor), lo muestrea en el compositor con radio/clip/transform/opacidad, envía y llama a `end_access` después del envío. El plugin recibe `release_frame` en `frame_complete`; como los end fences todavía no se exportan, el wrapper del plugin/webview debe mantener un anillo de texturas o su propio fence productor/consumidor antes de dejar que el motor sobrescriba un frame que puede seguir en vuelo.
4. Los eventos de entrada del motor web se reenvían por los callbacks de entrada (`pointer_move/button`, `wheel`, `key`, `char`, IME), y el plugin llama a `host->invalidate` cuando hay un frame web nuevo listo.

Si la plataforma/GPU carece de la feature de textura compartida necesaria o el motor solo puede leer píxeles RGBA, usar PIXELS (el host sube el buffer con stride a una textura persistente) o cambiar en ejecución con `fallback_to_pixels()`. BamboUI no incluye un webview ni motor de navegador propio; esta guía solo define el camino de hospedaje. Los motores reales difieren en formato/modificador DRM, disposición de planos, premultiplicación de alfa, propiedad de fences y reglas de reciclado; verificar las capacidades de `shared_texture_supported()` del adaptador y mantener el fence productor válido hasta después de `begin_access`/importación.

## Ejemplo y tests

- `examples/native_surface/plugin.cpp` (target `bamboo_native_surface_example_plugin`) dibuja un panel animado con PRIMITIVES y un degradado con PIXELS; `examples/native_surface/main.cpp` (target `bamboo_native_surface_example`) lo carga con `NativeModule::load`, crea un `NativeSurface` en modo PRIMITIVES a 30 Hz, conecta `Ui::request_repaint` y lo incrusta con `native_surface::build`.
- `tests/native_surface_plugin.cpp` implementa los cuatro modos y callbacks de entrada para `bamboo_native_surface_tests` (ctest `native_surface`). Cubre errores de módulo, desajuste ABI (`tests/native_surface_bad_plugin.cpp`), frames PIXELS/PRIMITIVES, conversión de primitivas y detalles de clip/opacidad/texto, reenvío de entrada/IME/foco, invalidación/prepare idempotente, ticks de animación, adquisición de descriptor compartido + fallback, cableado del componente y lectura headless de GPU_COMMANDS.
- `tests/shared_texture_test.cpp` (ctest `shared_texture`) cubre validación de descriptores, sondeo de features e importación no soportada con degradación; las comprobaciones GPU se omiten si `Device::create_headless` no está disponible y la importación directa se omite si el adaptador anuncia la feature sin un productor real.

Compilar y ejecutar:

```bash
cmake --build build -j4
ctest --test-dir build -R "native_surface|shared_texture" --output-on-failure
```

## Límites honestos

- La importación de texturas D3D11 está bloqueada por las cabeceras vendor de Dawn incluidas (no hay descriptor público D3D11Texture2D); usar handles compartidos DXGI. Las rutas Windows/macOS están protegidas con la misma API de Dawn pero no se ejercitan en el entorno Linux de tests.
- El soporte de importación de texturas compartidas depende del adaptador/backend activo; el fallback a PIXELS requiere que el plugin soporte PIXELS y responda a frames con `requested_mode`, si no el nodo muestra el placeholder de error.
- GPU_COMMANDS renderiza en un único target RGBA8Unorm sin profundidad; los plugins que necesiten profundidad/bloom/MSAA deben hacer sus propios pases internos y presentar el target RGBA8 final.
- El host no espera a que la GPU quede idle en `end_access`/`frame_complete`, y este wrapper descarta por ahora los end fences que produce el `EndAccess` de Dawn; `end_access()` no es una señal de finalización GPU para el productor. Un plugin que recicle una textura nativa debe mantener un anillo/doble buffer y respetar su propio fence productor/consumidor, o puede competir con un frame en vuelo.
- La forma de registro del componente es solo chrome (sin plugin); hace falta el attach tipado para montar contenido. El reenvío de entrada no incluye pointer-leave, fase de scroll ni composición preedit (usar los métodos de NativeSurface desde el host).
- No hay font/theme automáticos hacia el plugin: el texto de PRIMITIVES usa la pila de fuentes por defecto de Canvas2D; los plugins dibujan texto o UI como quieran.