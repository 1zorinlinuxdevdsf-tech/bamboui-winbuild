---
title: "Instalación"
group: start
order: 10
summary: "Requisitos reales del build, modos de Dawn, cómo compilar los ejemplos y cómo instalar libbamboo para enlazarla desde otra app."
---

# Instalación

BamboUI se compila con CMake y produce **una** librería compartida: `libbamboo.so`. Todo lo que necesita (Dawn, GLFW, HarfBuzz, el atlas de glifos horneado y la fuente Inter) va dentro, así que una app consumidora solo enlaza contra esa librería. Así está declarado en `CMakeLists.txt`.

## Requisitos

| Pieza | Por qué |
| --- | --- |
| CMake ≥ 3.22 | `cmake_minimum_required(VERSION 3.22)` en `CMakeLists.txt`. |
| Ninja (recomendado) | El README del repo lo usa; cualquier generador funciona, pero el hot-reload invoca directamente la herramienta del generador. |
| Compilador C++20 | `CMAKE_CXX_STANDARD 20` con `CXX_STANDARD_REQUIRED ON`. |
| GLFW 3 | Ventana. Puede venir vendorizado/encontrado en build time (ver `cmake/Dependencies.cmake`). |
| HarfBuzz + FreeType | Shaping y rasterizado de texto. |
| ICU (`icu-uc`, `icu-i18n`) | Segmentación Unicode, breaks de línea y bidi. |
| Dawn (WebGPU) | El renderer. Ver «Dawn» abajo. |
| Python 3 (opcional) | Solo para el target `bench` (`tools/bench.py`). |

Opcionales, detectados en silencio si existen (ver `cmake/Dependencies.cmake`):

- **WebKitGTK 4.1 + GTK 3** — habilita el WebView embebido en Linux. Sin él, la app corre igual; simplemente no muestra páginas web.
- **libwebp / libtiff** — decodificadores extra salvo que se fuerce vendorizado. PNG/JPEG/SVG funcionan con los decodificadores incorporados.
- **Clang/LLVM de desarrollo** — habilita el REPL de hot-reload en proceso (`BAMBOO_HOT_REPL`). Sin él, el hot-reload sigue funcionando por la vía lenta (build del módulo + swap).

## Compilar

```bash
cmake -S . -B build -G Ninja
cmake --build build -j8
```

Con esto quedan en `build/`, entre otros:

| Binario | Qué es |
| --- | --- |
| `bamboo_text_example` | La galería de componentes de `examples/text/` (una card por componente). |
| `bamboo_discord_example` | Réplica de Discord en `examples/discord_example/`. |
| `bamboo_border_resize_example` | El borde entre paneles convertido en resize (`examples/border_resize/`). |
| `bamboo_layout_system_example` | Target condicional: CMake solo lo añade si existe `examples/layout_system/app/main.cpp` (guardado con `if(EXISTS…)`); esa carpeta **no está en este árbol**, así que un build desde cero no lo produce (puede quedar un binario previo en la raíz). |
| `bamboo_devtools` | El inspector: es una app BamboUI más (`apps/devtools/`). |
| `libbamboo.so` | La librería. |

Cada ejemplo copia `assets/` junto a su ejecutable en un paso `POST_BUILD`, porque las imágenes de ejemplo se referencian por ruta relativa. Tu app puede no necesitar assets en disco: la fuente y el atlas van embebidos en la librería.

## Dawn: de dónde sale WebGPU

La caché `BAMBOO_DAWN_MODE` decide el origen, por este orden (`cmake/Dependencies.cmake`):

- `local` (default) — `third_party/dawn`. Si no está, CMake pasa solo a descargar.
- `download` — descarga el prebuilt fijado (`BAMBOO_DAWN_TAG` / `BAMBOO_DAWN_URL`) la primera vez.
- `system` — `find_package(Dawn)` del sistema.

```bash
cmake -S . -B build -DBAMBOO_DAWN_MODE=system
cmake -S . -B build -DBAMBOO_DAWN_MODE=download
```

Dawn apunta a Vulkan, D3D12, Metal y navegador según el README; en este árbol la vía probada y presente es Linux + Vulkan.

## Instalar para enlazar desde otra app

```bash
cmake --install build --prefix /ruta/bambo
# tu app compila con: -I/ruta/bambo/include -L/ruta/bambo/lib -lbamboo
```

Eso deja exactamente cabeceras + `libbamboo.so` (+ el `.pc` generado desde `cmake/bamboo.pc.in`). No hay assets que copiar: la fuente Inter y el atlas de glifos están horneados dentro de la librería (ver [Renderer](../architecture/renderer.md)).

Si tu app no usa CMake, enlaza la librería y añade `include/` (y el directorio de generados del build, si compilas contra el árbol sin instalar).

## Límites

- El árbol está probado en **Linux** (X11/Wayland). No documentamos como disponibles plataformas que el árbol no ejercita.

## Siguientes pasos

- [Quick start](quickstart.md) — la primera ventana.
- [Setup de desarrollo](../contributing/setup.md) — tests y benchmarks.
