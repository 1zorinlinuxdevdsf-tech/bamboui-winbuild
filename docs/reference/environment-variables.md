---
title: "Variables de entorno"
group: reference
order: 40
summary: "Cada BAMBOO_* que el runtime o CMake lee de verdad y en qué fichero: diagnóstico, benchmarks, devtools, iconos, blur, webview y opciones de build."
---

# Variables de entorno

Dos familias distintas conviven bajo el mismo prefijo y no hay que mezclarlas:
**variables de entorno del proceso** (las lee el binario con getenv en tiempo
de ejecución) y **variables de caché de CMake** (las lee la configuración en
tiempo de build). Ambas listas salen de buscar los nombres en el árbol.

## Runtime (getenv)

### Diagnóstico y trazas

| Variable | Dónde | Qué hace |
| --- | --- | --- |
| `BAMBOO_CLICK_TRACE` | `src/core/app.cpp`, `src/input/input.cpp` | Forense de clicks: cada press/release se loguea. |
| `BAMBOO_SCROLL_TRACE` | `src/core/app.cpp`, `src/gpu/dawn/context.cpp` | Traza de gestos de scroll. |
| `BAMBOO_SCROLL_DEBUG` | `src/core/embedded.cpp` | Dump de scroll en modo embebido. |
| `BAMBOO_LAYOUT_DEBUG` | `src/layout/layout.cpp` | Avisa cuando el espacio libre es negativo en un contenedor. |
| `BAMBOO_INSPECT` | `src/core/embedded.cpp` | Dump del árbol colocado en modo embebido. |
| `BAMBOO_ICON_DUMP` | `src/render/icon_atlas.cpp` | Vuelca el atlas de iconos a disco para inspeccionarlo. |

### Benchmarks

| Variable | Dónde | Qué hace |
| --- | --- | --- |
| `BAMBOO_BENCH` | `src/core/bench.cpp` | Emite el JSON de arranque del primer frame a stderr. |
| `BAMBOO_BENCH_OUT` | `src/core/bench.cpp` | Fichero al que se añade la misma línea. |
| `BAMBOO_SPIRV` | `src/render/renderer.cpp` | Usa los shaders SPIR-V horneados en vez de compilar WGSL con Tint en el arranque. |

### Devtools

| Variable | Dónde | Qué hace |
| --- | --- | --- |
| `BAMBOO_DEVTOOLS` | `src/devtools/devtools.cpp` | «1» abre el inspector al arrancar la app (lo lee App::run). |
| `BAMBOO_DEVTOOLS_BIN` | `src/devtools/devtools.cpp` | Ruta explícita del binario bamboo_devtools (si no, junto al ejecutable de la app). |

### Iconos

| Variable | Dónde | Qué hace |
| --- | --- | --- |
| `BAMBOO_NODE_MODULES` | `src/icons/icon_pack.cpp` | Raíz node_modules alternativa para el descubrimiento del pack de iconos. |

### Blur (efectos)

Leídas en `src/render/effects/blur/blur_effect.cpp` para afinar la ruta
de desenfoque sin recompilar: `BAMBOO_BLUR_BOX` (fuerza caja),
`BAMBOO_BLUR_BOX_GPU` (caja en GPU), `BAMBOO_BLUR_CACHE` (tamaño de
caché de texturas scratch) y `BAMBOO_BLUR_DOWN` (factor de downsample,
con su valor como número). Son perillas de diagnóstico del backend, no
configuración de app.

### WebView

| Variable | Dónde | Qué hace |
| --- | --- | --- |
| `BAMBOO_WEBVIEW_SNAPSHOT` | `src/core/webview_linux.cpp` | Ruta de captura de la página para diagnosticar pantallas en blanco. |
| `BAMBOO_WEBVIEW_FLOAT` | `src/core/webview_linux.cpp` | Modo flotante del webview. |
| `WEBKIT_DISABLE_DMABUF_RENDERER` | `src/core/webview_linux.cpp` | No lleva el prefijo: lo lee el toolkit al crear la vista (se fija a 1 si no está puesta). |

## Build (caché de CMake, -D…)

| Variable | Default | Dónde | Qué hace |
| --- | --- | --- | --- |
| `BAMBOO_DAWN_MODE` | local | `cmake/Dependencies.cmake` | Origen de Dawn: local / system / download (con tag y URL fijados en BAMBOO_DAWN_TAG / BAMBOO_DAWN_URL y raíz en BAMBOO_DAWN_ROOT). |
| `BAMBOO_HOT` | ON | `cmake/BambooHot.cmake` | Construye la vista como módulo recargable y vigila fuentes. |
| `BAMBOO_HOT_REPL` | ON | `cmake/BambooHot.cmake` | Permite el compilador en proceso vía Clang (opcional si no están sus dev files). |
| `BAMBOO_HOT_DEBOUNCE_MS` | 25 | `cmake/BambooHot.cmake` | Periodo de silencio tras la última edición antes de compilar. |
| `BAMBOO_CLANG_ROOT` | vacío | `cmake/BambooHot.cmake` | Raíz de una instalación LLVM/Clang para el REPL (o la variable de entorno habitual de Clang). |
| `BAMBOO_VENDOR_DEPS` | ON | `cmake/BambooVendored.cmake` | Compila GLFW y HarfBuzz dentro de libbamboo.so en vez de depender de las .so del sistema. |
| `BAMBOO_SHARED` | ON | `CMakeLists.txt` | Se conserva por compatibilidad: BamboUI siempre construye la librería compartida. |
| `BAMBOO_WISE_PAGE` | ruta del example wise | `CMakeLists.txt` | Página generada del ejemplo de porte con hot-reload F5; solo afecta a ese ejemplo opt-in. |

## Siguientes pasos

- [Benchmarks](../guides/benchmarks.md) — BAMBOO_BENCH en uso.
- [Devtools](../guides/devtools.md) — BAMBOO_DEVTOOLS en uso.
