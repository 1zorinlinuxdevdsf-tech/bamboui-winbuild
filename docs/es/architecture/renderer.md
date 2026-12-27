---
title: "Renderer"
group: architecture
order: 20
summary: "Dawn/WebGPU con shaders WGSL (Tint en arranque) o SPIR-V horneado, un pase instanciado por familia, atlas de glifos pre-horneado, barreras de efecto, servicio de backdrop con mipmaps y orden de pintado con imágenes."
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

> 🌐 [Read in English](../../en/architecture/renderer.md)

# Renderer

El renderer es 100% GPU sobre **WebGPU vía Dawn**: la misma pareja de shaders
WGSL sirve en todas las plataformas que Dawn cubre (Vulkan en Linux aquí; el
README apunta a D3D12, Metal y navegador). Esta página describe las piezas
reales en `src/render/` y `shaders/`.

## Instancias, no geometría por nodo

Cada familia pinta con una draw instanciada sobre un buffer de storage:

| Familia | Shader | Instancia | Qué cubre |
| --- | --- | --- | --- |
| Rect | `shaders/rect.wgsl` | `RectInstance` | Relleno, radio por esquina, borde, sombra analítica, degradado y clip por rect — todo en una SDF. El campo kind de la instancia elige otra SDF: la misma instancia describe una línea a cualquier ángulo, un polígono regular o una elipse al mismo coste. |
| Texto | `shaders/text.wgsl` | `GlyphInstance` | Quads de glifo muestreando el atlas RGBA8 (cobertura por canal para LCD subpíxel y glifos a color premultiplicados, p. ej. emoji). |
| Imagen | `shaders/image.wgsl` | `ImageInstance` | Fotos raster, iconos SVG rasterizados y frames de GIF, con tinte y radio por instancia. |
| Triángulos | `shaders/tri.wgsl` | vértices sueltos | Polígonos tessellados (blobs de selección, polígonos redondeados) con AA solo en aristas de borde para no marcar costuras. |
| Formas AA instanciadas | `shaders/instanced_shapes.wgsl` | `AaGpuInstance` (240 bytes) | Círculos/elipses, cápsulas/líneas, arcos/anillos, rects redondeados y polígonos ≤8 del Canvas2D (y API pública `bamboo::gpu::InstancedShapes`): cobertura analítica SDF + `fwidth(d)`, `aa_width`/`softness`, gradiente de 2 paradas y clip rect por instancia. |

El anti-aliasing es analítico en el SDF (ancho de píxel derivado de la
distancia), no multisampling: no hay MSAA en el árbol. El batch instanciado de
formas (`m_aa_instances`/`m_aa_buffer`) se sube junto al resto de instancias y
se dibuja tras los triángulos y antes de los glifos dentro de cada grupo; los
polígonos >8 puntos, gradientes de 3+ paradas y transformaciones 3D siguen
usando los batches SDF/triangulados existentes.

## WGSL por defecto, SPIR-V horneado opcional

En tiempo de configuración, CMake compila cada shader a SPIR-V con el Tint
empaquetado de Dawn (un módulo por etapa y entry) y lo embebe como cabecera
generada. En tiempo de ejecución hay dos rutas:

- **WGSL (default)**: el renderer compila el WGSL en el proceso con Tint al
  arrancar. Es la ruta ganadora en la corrida archivada de esta máquina
  en [Benchmarks](../guides/benchmarks.md).
- **SPIR-V**: con `BAMBOO_SPIRV` puesto, los módulos vienen de los blobs
  horneados y no se compila nada al arrancar.

Cambiar de ruta es una variable de entorno, no un rebuild.

## El atlas de glifos va horneado

El primer frame nunca rasteriza cientos de glifos con FreeType: un paso de
build (`tools/bake_glyph_atlas.cpp`) rasteriza la Inter embebida a un
binario de atlas más metadatos generados, y CMake lo incrusta en la librería
como símbolo .rodata junto a la propia fuente. En régimen, un glifo nuevo que
falte en el atlas bakeado se rasteriza una vez y se sube; el snapshot de
benchmark cuenta los aciertos de bakeado (baked_glyph_hits). El resto de
glifos se rasteriza bajo demanda a la resolución del dispositivo (variantes
por subpíxel cuantizado, estilo GPUI: 4 en X) a un atlas RGBA8 con shelf
packer; el bakeado solo cubre variantes de píxel entero de la cara embebida
y el shader combina cobertura, contraste sobre oscuro y, para glifos a
color, el propio color premultiplicado. El atlas de iconos, en cambio, se
crea perezosamente en el primer icono: una app sin iconos no paga por él.

## Capas de paint y barreras de efecto

El árbol se pinta por capas de índice ascendente (0 = árbol base). Dentro de
cada capa, el paint acumula las cuatro familias y registra **barreras** en
orden de paint (`BlurOp` en `src/render/renderer.hpp`). Una barrera corta el
lote: todo lo anterior es el backdrop que el efecto lee y el nodo con su
contenido se pinta después. `execute_effect_op`
(`src/render/effects/effect_backend.cpp`) despacha por `EffectKind`; un
efecto nuevo es un `EffectKind`, un `execute_*_op` en su carpeta de
`src/render/effects/` y un `case`, sin tocar el motor de barreras.

Cada barrera lleva lo que un efecto necesita del árbol, ya resuelto en el
paint:

| Campo | Qué es |
| --- | --- |
| `rect` / `node` | Rect visible (recortado) y caja lógica del nodo. |
| `radius` | Radios por esquina, para la SDF de la forma. |
| `clip` | Clip del ancestro: lo que un efecto pinta fuera de la caja (la sombra del cristal) se queda dentro. |
| `surface` | Color del ancestro pintado más cercano: la superficie sobre la que está el nodo (fondos y degradados se acumulan en el recorrido). |
| `mask_top` / `mask_bottom` | Máscara vertical. |
| `glass` | Parámetros del cristal (`LiquidGlass`). |

Mientras la escena tiene un efecto de fondo, los frames son completos: el
render parcial solo repinta el daño y el efecto leería la textura retenida
en lugar del backdrop real.

### Grain: barrera post-contenido

`EffectKind::Grain` es la excepción al orden "backdrop antes del nodo": su
barrera se registra al final del `paint` del nodo, cuando ya se pintaron su
fondo, su texto y sus hijos. El backend captura esa región con
`capture_backdrop` y la escribe de vuelta con ruido y dithering Bayer desde
`grain.wgsl`; la barrera queda antes de las scrollbars y de los hermanos
posteriores, que por eso no se texturan. El shader comparte el vertex
`vs_main` y los bind groups del composite; solo cambia el fragment.

### Vibrancy: blur + composite de material

`EffectKind::Vibrancy` reutiliza `execute_blur_op`: tras la pirámide/cache del
blur, el composite elige `m_vibrancy_pipeline` (`vs_main` + `fs_vibrancy`) y
un binding uniform extra de 32 bytes con saturación, brillo, contraste y tinte.
El layout del composite compartido, el blit y el glass no cambian. La textura
desenfocada se cachea igual: si solo cambia el grade o el tinte, se reusa el
blur y solo corre el composite de material.

### Border beam: overlay sin captura

`EffectKind::BorderBeam` también usa la barrera post-contenido, pero no
captura la escena: el backend dibuja un quad expandido por el glow con su
propio shader (`vs_beam`/`fs_beam`, uniform de 112 bytes con rect, node,
radios, parámetros y dos colores) y el mismo blend premultiplicado. El anillo
y la caída del glow se calculan con el SDF del rect redondeado. Sin textura,
sin copia y sin mips: es el efecto más barato de los tres de superficie.

## Servicio de backdrop (mipmaps)

`src/render/effects/backdrop/` es infraestructura compartida por efectos:
`capture_backdrop(encoder, x, y, w, h, max_lod, out)` copia una región de la
escena (px de dispositivo) a un slot reutilizable (1024²/2048²) con cadena
de mips completa y construye **solo los niveles que el efecto va a leer**, cada uno
con un pase de downsample 2× (`mip_down.wgsl`) recortado por scissor a la
región. El sampler es trilineal, así que un efecto lee el backdrop a
cualquier nivel de blur con `textureSampleLevel`, igual que el `textureLod`
de WebGL. La pipeline y la textura se crean perezosamente en la primera
captura: una app sin efectos que la usen no paga nada.

El blur conserva su propio camino (pirámide dual-filter, caja en compute y
caché por barrera) porque está optimizado para blurs grandes con un solo
nivel; el liquid glass usa el servicio porque lee muchos niveles distintos
en el mismo píxel (borde, centro, mirror, frost).

## Presupuesto de efectos y reutilización de recursos

La optimización de efectos mantiene **la misma calidad y las mismas
ecuaciones** que los kernels originales; lo que se recorta es trabajo de
fontanería y estado redundante:

- **Blur:** el blur por defecto sigue siendo la pirámide dual-filter de
  `master` (13 taps en bajada, 9 en subida, `effects.wgsl`) con su caché por
  barrera. No se sustituye por una aproximación ni se baja la resolución.
- **Liquid glass:** se conserva la matemática exacta de 32 taps en ángulo
  áureo con pesos gaussianos y el espejo de 3 anillos × 3 muestras (18
  `around`); solo se precomputan constantes, se desenrollan los bucles y se
  hoistean LOD y clamps fuera de los píxeles.
- **Border beam:** salida temprana en el interior del rect (no calcula glow
  donde no se ve) y wrap aritmético del ángulo en lugar de ramas; mismo SDF
  de rect redondeado.
- **Backdrop:** el servicio usa dos slots de scratch reutilizables (1024² y
  2048²) y se evita recrear texturas por barrera; la pool de targets de blur
  resetea su marca `in_use` cada frame para que las texturas vuelvan a la
  pool en vez de acumularse (causa de `VK_ERROR_OUT_OF_DEVICE_MEMORY` en
  escenas con muchos efectos).
- **Swapchain y copies:** cuando el target de salida admite `CopyDst`, la
  copia `retained → swapchain` va directa; si no, se cae al camino de copia
  intermedia. El contexto de Dawn solicita `TextureBinding` / `CopyDst`
  solo cuando la ruta de efectos los necesita.
- **Clear y damage:** `LoadOp::Undefined` se usa cuando Dawn expone
  `DawnAllowUndefinedLoadStoreOp` (con fallback a `Load` cuando la feature
  no está); el clear parcial se salta si el daño ya queda cubierto por el
  frame completo, y el damage se recorta por nodo/viewport antes del pase.
- **Scroll por traslación:** un viewport que solo cambia de offset reutiliza
  la región retenida desplazada y repinta los bordes expuestos. Las
  scrollbars viven en espacio de ventana (no se mueven con el contenido):
  además de dañar su track actual, se daña el track desplazado por delta,
  porque la copia trasladada arrastra sus píxeles viejos y dejaría un rastro
  al scrollear en el otro eje (la barra horizontal estirada al scrollear
  verticalmente, o la vertical al scrollear en horizontal).
- **Rect shader:** fast path de círculos en `shaders/rect.wgsl` para no
  evaluar el SDF genérico de rect redondeado en formas circulares.
- **Escena de estrés:** `examples/effects_lab` pone todo junto (liquid
  glass, blur, vibrancy, grain, border beam, sombras, animaciones paint-only
  y todas las familias de componentes) para medir que estas optimizaciones
  sostienen 60 fps sin cambiar la calidad visual; ver
  [Benchmarks](../guides/benchmarks.md) §«Stress de efectos».

## Daño explícito de los bindings retenidos

`Renderer::render(..., const DamageHint* hint)` acepta rects de daño ya
calculados por el motor de bindings. Con un hint:

- Se salta el snapshot global por nodo (no se camina el árbol hasheando
  pintura) y se dibujan solo los rects indicados con scissor sobre la textura
  retenida.
- Si el daño cubre más del 60 % del viewport, o el hint pide frame completo, se
  dibuja directo al target sin copiar la textura retenida entera.
- Si el contexto global (viewport, generación de fuentes, caret, tema) o el
  tamaño de la textura retenida cambiaron, se fuerza un frame completo.
- Si hay efectos de backdrop, o no hay hint (rebuild, hover, caret, scroll,
  efectos), se usa el camino clásico de snapshot por ruta estructural y la
  reutilización por traslación del scroll. Los frames con cualquier efecto
  habilitado (`frame_has_any_effect`) ignoran el hint explícito y van por el
  camino clásico/full seguro.
- `BAMBOO_DAMAGE_DEBUG=1` incluye `update=<global|structural|layout-incremental|
paint(bindings)|manual>` en la línea `[dmg]`, leído de `Frame::update_mode()`;
  el formato previo se conserva y el campo es aditivo.

Los rects del hint se expanden con `style_visual_bounds` (sombras y border
beam), la misma regla que usa el snapshot. Cualquier animación de textura/
pintura que no pase por bindings sigue funcionando por el camino clásico.
Detalle en [Actualizaciones retenidas y bindings](../guides/retained-updates.md).

## Efectos que leen el puntero

`Frame::pointer()` guarda la posición del puntero que el host ve. Un efecto
puede usarla en paint (el rim del liquid glass se inclina hacia el cursor).
El renderer expone `has_pointer_effects()` después de cada frame, y el host
solo repinta en cada movimiento del puntero mientras eso es cierto.

## Orden de pintado con imágenes

Un segmento dibuja rects, triángulos, glifos e iconos, y luego las imágenes
raster. Para que un nodo pintado después de una imagen que solapa (texto
sobre una foto) quede encima, el paint abre un segmento nuevo con una
barrera sin efecto (`EffectKind::None`) justo antes de ese nodo. Las
imágenes que solo están lado a lado no generan barreras, y las barreras sin
efecto no fuerzan el target de escena.
## Imágenes y GIF

Las decodificaciones raster corren en segundo plano por familia
(`prefetch_images` es seguro antes de init: solo la subida necesita la
GPU), y el renderer expone la próxima deadline de animación para que el host
despierte solo cuando el siguiente frame de GIF toca.

## Siguientes pasos

- [Layout y texto](layout-and-text.md) — qué llega ya medido al paint.
- [Benchmarks](../guides/benchmarks.md) — fases device/surface/pipelines solapadas con el build.


## Capa GPU pública, superficies custom y efectos data-driven

`include/bamboo/gpu/` (implementación en `src/gpu/`) expone una API modular
sobre Dawn: `Device`, `Buffer/Texture/TextureView/Sampler`, `ShaderModule`
con diagnósticos de compilación, `PipelineCache` por hash de WGSL+estado,
`BindGroupLayout/BindGroup`, `OffscreenTarget`, `CommandEncoder/RenderPass` y
`GpuLimits` parseables desde JSON. El renderer crea un wrapper de su device
activo (`src/gpu/bridge.*`) solo para los módulos nuevos; el camino caliente
de rects/glifos/imágenes sigue usando Dawn directo sin coste añadido cuando no
hay nodos custom.

En `Renderer::paint()` un nodo con `Node::custom_paint` añade:
- Para `Canvas2D` (`paint_canvas_batches`, `src/render/canvas_batches.cpp`):
  instancias SDF (`RectInstance`), **instancias de formas con AA analítico**
  (`AaInstanceList` → `m_aa_instances`, shader `shaders/instanced_shapes.wgsl`),
  triángulos con máscara de borde, glifos e imágenes directamente a los
  batches existentes, con clip/transform/opacidad. El batch AA se sube a su
  propio storage buffer cacheado y se dibuja tras los triángulos y antes de
  los glifos.
- Para shader surfaces: una barrera `EffectKind::CustomSurface` que usa un
  plan GPU cacheado (`src/render/shader_surface_gpu.*`) con texturas de estado
  ping-pong RGBA16F/RGBA8 y pases declarativos (el último escribe el target
  RGBA8 final), compuesto con `shaders/surface.wgsl` (SDF de radios,
  clip-path, quad proyectado 2D/3D, opacidad). El estado de interacción/tiempo
  se integra sin GPU en `src/render/shader_surface_runtime.*` y se empaqueta
  en el uniform de 448 bytes; los targets, bind groups y pipelines se cachean
  por preset/params/instancia/tamaño. `content_signature(now)` incluye eventos
  y controles de tiempo además de `paint_hz`, por lo que el repintado es local
  al rect del nodo. Un WGSL inválido produce placeholder coloreado y log,
  nunca crash. Scene3D reutiliza la misma barrera con target RGBA8 + Depth32Float.
- Para superficies nativas (`CustomPaintKind::NativeSurface`, `src/render/gpu_surfaces.cpp`):
  PRIMITIVES se convierten a un `Canvas2D` del host y van directas a
  `paint_canvas_batches` en `Renderer::paint()`; PIXELS sube el buffer con
  stride del plugin a una textura RGBA8/BGRA8 persistente (`native_serial`
  evita resubir sin cambios); SHARED_TEXTURE importa/reutiliza
  `bamboo::gpu::SharedTexture` y lo registra en
  `m_pending_native_shared_textures` para que `end_access()` corra solo tras
  `m_queue.Submit`; GPU_COMMANDS crea/reutiliza un target offscreen RGBA8,
  llama a `NativeSurface::render_gpu` con la tabla GPU C y su propio encoder,
  lo envía y compone el target. Todos los modos reutilizan el compositor
  `SurfaceInstance` para radio/clip/clip-path/transform/opacidad y llaman a
  `CustomPaintSource::frame_complete()` tras el envío para liberar los frames
  del plugin con seguridad.
- Para efectos post-proceso (`EffectKind::CustomPost`, `src/render/effects/
  custom_effect.cpp`): captura la región del nodo, ejecuta los pases del
  manifiesto sobre dos targets scratch ping-pong (cada pase lee la salida
  previa y la entrada original) y compone con la máscara de esquinas.

`shaders/text.wgsl` añade un binding storage `text_gradients` con estructura
de 8 `vec4` por gradiente; cuando `Style::text_gradient` está activo (o un clip
CSS anima `background-image` sobre un nodo de texto) el renderer asigna un id
de gradiente (`GlyphInstance::params[2]`) y el fragment shader mezcla las
hasta 4 paradas en el espacio del nodo antes de aplicar cobertura/subpíxel.
El coste sin `text_gradient` es una rama `params.z > 0.5` nunca tomada; el
tamaño de `GlyphInstance` no crece.
