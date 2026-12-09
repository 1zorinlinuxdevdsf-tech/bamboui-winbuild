---
title: "Renderer"
group: architecture
order: 20
summary: "Dawn/WebGPU con shaders WGSL (Tint en arranque) o SPIR-V horneado, un pase instanciado por familia, atlas de glifos pre-horneado y el backend de blur por barreras."
---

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

El anti-aliasing es analítico en el SDF (ancho de píxel derivado de la
distancia), no multisampling: no hay MSAA en el árbol.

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
cada capa, el paint acumula las cuatro familias y el backend de efectos
registra barreras en orden de paint: todo lo anterior a una barrera es el
backdrop que el efecto lee. El blur usa una copia de la escena a resolución
completa más una cadena de pirámide y un ping-pong de caja, con texturas
scratch agrupadas por tamaño entre frames
(`src/render/effects/blur/`: box_blur.wgsl, pyramid.wgsl y effects.wgsl).

## Imágenes y GIF

Las decodificaciones raster corren en segundo plano por familia
(`prefetch_images` es seguro antes de init: solo la subida necesita la
GPU), y el renderer expone la próxima deadline de animación para que el host
despierte solo cuando el siguiente frame de GIF toca.

## Siguientes pasos

- [Layout y texto](layout-and-text.md) — qué llega ya medido al paint.
- [Benchmarks](../guides/benchmarks.md) — fases device/surface/pipelines solapadas con el build.
