---
title: "Layout y texto"
group: architecture
order: 30
summary: "Los dos pases de layout (medir con memo por ancho+alto, colocar con sizing compartido y arena por pase) sobre flex/block/grid, relayout por subárboles sucios y la pila de texto: FreeType + HarfBuzz + ICU, fuente embebida con fallback, runs y medición."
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

> 🌐 [Read in English](../../en/architecture/layout-and-text.md)

# Layout y texto

Dos subsistemas sostienen todo lo demás: colocar cajas y romper texto. Se
evalúan por separado y comparten una caché por generación, porque medir un
subárbol muchas veces al mismo ancho es el coste caliente de cualquier frame.

## Layout: medir, colocar y (aparte) desplazar

`src/layout/layout.cpp` implementa `layout::compute` en dos pases
sobre el `Frame`:

1. **Medir** — tamaños intrínsecos bottom-up. Un nodo se re-mide solo si su
   par `(avail_w, avail_h)` exacto cambió desde la última visita (el memo
   guarda generación, ancho, alto y contador `measure_calls` por nodo): el
   wrap y el camino de filas re-miden hijos varias veces al mismo tamaño, y la
   segunda visita es un no-op. Incluir `avail_h` endurece el memo para
   contenedores wrap en columna (su capacidad de línea depende del alto
   disponible); la comparación float es exacta a propósito para no pagar
   epsilon por visita.
2. **Colocar** — rects finales dentro del viewport, con la herencia resuelta
   (fuente, tamaño y color de texto efectivos, baseline del primer hijo en
   flujo para alinear por baseline).

Medir y colocar comparten la misma pasada de sizing (`FlexItem` +
`resolve_flex_line` en `src/layout/layout.cpp`): bases con `basis`, grow y
shrink CSS-compatible (todos los ítems flex participan con `shrink * base`
default 1 y piso `min_w/min_h`, con reparto iterativo si alguno se congela;
`shrink(0)` opta por no encoger; los contenedores con scroll quedan exentos
para conservar el tamaño natural de su contenido). Así measure y arrange no
duplican la lógica de shrink/grow.

Modos de contenedor (`Display`): **flex** (el default: row/column, wrap,
grow/shrink/basis, gap, align/justify, orden estable, posición relativa y
absoluta contra el padding box, capas de solape explícitas), **block** (flujo
vertical CSS: hijos apilados a ancho completo) y **grid** (tracks px/fr/auto
hasta 12, colocación 0-based con spans, y auto-fill tipo
repeat(auto-fill, minmax(min, 1fr))). Los porcentajes se resuelven contra el
espacio definido del padre; aspect-ratio deriva el eje auto desde el definido.
`Length::Fit` / `Element::fit_content()` explicitan el ajuste al contenido sin
stretch en el eje cruzado.

El scratch de un pase vive en una arena encadenada por bloques
(`ScratchArena`/`LayoutScratch`, thread_local y reutilizada entre pases):
las arrays de flow, bases, crosses, rects, wrap y grid salen de ahí con
`ScratchGuard` para reutilizar memoria entre hermanos, y el bitmap de
ocupación de grid se conserva con capacidad; en régimen no hay allocations de
heap en measure/arrange (medido por `bamboo_layout_bench`, ver
[Layout](../guides/layout.md#medir-el-motor)).

Para cambios localizados, `layout::relayout_dirty()`(`<bamboo/ui/layout.hpp>`)
re-layoutea solo los subárboles marcados con `Element::layout_dirty()`
(buscando su ancestro con ancho y alto definidos), sin re-medir hermanos no
sucios; el camino retenido automático sigue usando `relayout_subtree()` para
sus raíces fijas. Detalles y límites en [Layout](../guides/layout.md).

El scroll **no** pasa por aquí en régimen: la rueda anima un objetivo y
`step_scroll` desplaza los rects ya colocados de cada viewport en
movimiento, devolviendo true mientras dure el gesto. Solo el modo
virtualizado reconstruye cuando el offset actual sale del span de filas
construido, para pintar otra ventana; ese rebuild se hace dentro del
intervalo del frame de scroll y no añade un present extra.

## Texto: FreeType + HarfBuzz + ICU

`src/text/` es la pila completa:

- `font_db.cpp` — la base de fuentes: la Inter embebida como fuente por
  defecto (leída desde memoria, sin fichero en disco) más un registro por
  **familia** (peso/itálica desde los metadatos FreeType de cada cara). Vías
  de carga: `set_default_font(ruta)` (una TTF/OTF por defecto),
  `load_font_file(ruta)` (registra las caras de un fichero, todas las de un
  TTC), `scan_system_fonts()` (escaneo síncrono de las carpetas de fuentes
  del sistema: ver su coste en la guía de texto) y `load_google_fonts(url)`
  (css2 → TTFs cacheados en `~/.cache/bamboo/fonts`, vía `font_fetcher.cpp`).
  Un codepoint sin cubrir cae a `fallback_font()`, que carga perezosamente
  caras Noto (p. ej. hebreo/árabe) la primera vez que falta un glifo.

  **Firmas de glifos entre caras.** Dos caras con el mismo nombre de familia
  pueden venir de orígenes distintos (Inter embebida, Google Fonts, sistema) y
  asignar **glyph IDs distintos** a los mismos caracteres. Por eso cada
  `FaceEntry` guarda un `glyph_sig` de compatibilidad y `plan_weight()`
  solo mezcla caras de la misma familia cuando comparten firma; el shaping y
  el rasterizado de un texto usan siempre la misma tabla de glifos. Esto evita
  que cambiar a un tema sin `uiFontFamily` propio (que caía a la Inter del
  sistema tras cargar Google/system fonts) corrompa los glifos con IDs
  mezclados.
- `text_layout.cpp` — shaping con HarfBuzz (clusters por glifo), quiebre
  de línea con las oportunidades de ICU (incluye bidi y grafemas), y
  colocación de runs con enlaces clicables (regiones en coordenadas de
  ventana), clamp de líneas y ellipsis.
- El resultado se cachea por nodo entre frames (generación + ancho + texto):
  un repaint (hover, caret, reflow por scroll) reutiliza el layout modelado
  en vez de volver a romper líneas.

Los componentes deciden qué texto llega: el nodo de texto pelado lleva una
pasada plana; el componente text parsea markdown inline a runs mediante el
parser inline compartido de markdown (`components/text/syntax/markdown.cpp` adapta
`components/markdown/syntax/inline.cpp`) antes de llamar al layout. El
core transporta runs, no parsea nada.

### Modo celdas

`TextProps::cell_width > 0` (desde `Style::cell_width` / `cell_grid(w)`)
salta el flujo de párrafo y emite el mismo `Line`/`PlacedGlyph` con
posiciones de columna: `x = columna * cell_width`. Los anchos siguen las
reglas de libvterm (combinantes 0, EAW Wide/Fullwidth 2, emoji 2, VS16
convierte 1→2), y `shape_cells` apaga ligaduras para que un cluster sea un
glifo. Es la pieza que permite que la terminal reutilice este renderer.

## Medición al servicio de la vista

El layout de texto es también una API pública de medición
(`txt::api::measure` con y sin ancho de wrap), útil para reservar
espacio antes de construir o para virtualizar filas de alto variable. El
contador de llamadas y el tiempo de texto forman parte de los contadores de
benchmark: en una app con mucho texto, text_ms y text_calls explican la
diferencia mejor que el total.

## Rendimiento a resoluciones altas

El costo por frame no debe escalar con el tamaño de la ventana:

- **Texto**: la tokenización (ICU) y el shaping por chunk se cachean sin
  dependencia del ancho de wrap (`tokenize_cached`, `prepared_doc_cached`);
  el wrap se rehace por ancho desde avances cacheados. La búsqueda de
  fuentes es por mapa ordenado (`lower_bound`), no lineal sobre el registro.
- **Medida**: el memo de layout reusa mediciones de una línea ya medida en
  la misma generación y clave `(avail_w, avail_h)`; las pasadas flex no
  re-miden lo idéntico y la arena de scratch evita alocar arrays por nodo.
- **Scroll virtualizado**: la ventana se reconstruye al salir del overscan
  declarado (`virtual_overscan_rows`, 24 en el editor; default 12). El
  patrón de host es leer `ui.scroll_offset(key)` al construir y recortar
  la ventana; en Embedded el store por key ahora existe igual que en
  AppState (offsets/targets persistidos entre rebuilds, aplicables en
  `rebuild()`), y `set_wheel` persiste el target del gesto.
- **Damage parcial (activo por defecto)**: los subárboles sin cambios
  quedan en una textura retenida y solo se repintan los rects dañados,
  con scissor **por rect** (nunca la unión: un fondo de contenedor emitido
  por intersectar un rect no debe borrar contenido sano entre rects).
  Los rects de daño se intersectan con el viewport y se descartan los
  degenerados (ancho/alto 0, nodos fuera de pantalla); si un pase
  calculado daría scissor vacío se salta entero — dibujar sin scissor
  pintaría los fondos de contenedor emitidos (raíz incluida, a pantalla
  completa) sobre la retenida sin repintar el contenido, borrando la UI
  hasta el próximo hover/selección que la repinta por partes.
  `BAMBOO_PARTIAL=0` lo desactiva (pintado directo a superficie). Ante
  blur en escena, churn estructural alto o daño que cubre la mayor parte
  del viewport se cae a repintado completo (fallbacks intactos).
  Verificado píxel a píxel contra el pintado completo (harness offline y
  A/B en ventana a 800p/1080p: abrir, tipear, borrar, drag, scrolls,
  modal). El snapshot usa arena de paths (sin allocs por nodo), hashes por
  combines, expansión de daño en un pase y memoización de subárboles
  (`sub_hash`: `paint()` saltea subárboles intactos fuera del daño).
  Costos medidos a 1080p con `BAMBOO_FPS_LOG=1` (`snap=` snapshot+decisión,
  `snapw=` solo el walk): drag paint 0.03–0.05 ms (memo), tipeo 0.16 ms.
  El scroll glide reutiliza el retenido por traslación: si todo el cambio
  es un contenedor scroll desplazándose en píxeles enteros de dispositivo
  (el glide se cuantiza a enteros en `step_scroll`, sin perder
  monotonicidad ni el asentamiento exacto), la región válida se copia
  desplazada vía la textura de escena y solo se repintan las franjas
  expuestas, los tracks de scrollbar y el contenido que cambió bajo el
  desplazamiento (hover, ediciones). Delta fraccionario, escala no entera
  o cualquier cambio fuera del contenedor abortan al daño normal.
  Medido a 1080p: 326 frames traducidos en ráfagas explorer+editor,
  paint de glide 0.14–0.20 ms (antes ~0.65 ms a frame completo).
  Sin texturas por capa: el retenido de escena completa más la
  memoización ya retienen los subárboles estáticos caros — un panel
  sintético de 320 tarjetas repinta en 0.09–0.19 ms con un overlay
  dinámico encima, contra 1.2–2.7 ms a frame completo; hover y drag en
  ventana miden 0.03–0.05 ms. Una caché de capas por subárbol agregaría
  memoria y pases de blit sin ganancia medible sobre ese costo.
- **FPS en tiempo real**: `BAMBOO_FPS_LOG=1` imprime cada 60 frames
  presentados el fps sostenido y promedios por fase
  (texto/paint/blur/present) desde los contadores de benchmark.

## Presupuesto de memoria (rama optimize-memory)

- **Fuentes del sistema perezosas**: `scan_system_fonts()` registra
  metadata (familia/peso/cursiva) con una cara temporal y la destruye;
  la cara real abre en el primer uso (`FontDb::get` →
  `ensure_loaded`), y los bytes CBDT de caras a color solo entonces.
  Antes cada archivo escaneado quedaba mapeado de por vida (las caras
  CJK solas sumaban ~48 MB file-backed y >100 MB de heap en FT).
- **Sin clang en el build por defecto**: `BAMBOO_HOT_REPL` ahora es OFF
  por defecto (`cmake/BambooHot.cmake`); sin él no se enlazan
  libclang/libLLVM en `libbamboo.so` y la recarga en caliente sigue por
  el camino de build del sistema. Activarlo es opt-in de desarrollo.
- **Caché de imágenes con presupuesto**: 64 MB de texturas raster en
  LRU (`ImageCache::collect_garbage`, al inicio de cada frame).
- **Trim al minimizar**: al pasar la ventana a iconificada, el loop en
  `src/core/app.cpp` llama `Renderer::trim_memory()` — libera
  retenida/escena/pirámide/cache de blur, achica los buffers de
  instancias a su tamaño inicial, limpia snapshot+arena y la caché de
  imágenes, y hace `malloc_trim`. Todo se recrea perezosamente al
  mostrar de nuevo. Medido en scrakk-studio-n (1280×800): PSS
  631 MB → 163 MB visible / 149 MB minimizada (clang fuera −55 MB,
  fuentes lazy el resto).
- **Sin atlas horneado incbin** (`BAMBOO_BAKE_GLYPHS` OFF por defecto):
  el blob de ~16 MB ya no va en el `.so`; los glifos rasterizan bajo
  demanda y el mirror del atlas es un `MirrorBuffer` mmap perezoso
  (solo residen las filas escritas) en glifos e iconos. Dawn compartido
  y pipeline-cache quedan bloqueados: el vendor es solo `.a` y sus
  headers no traen la API; lo que sí se libera en trim son texturas,
  atlas completos (con sus cachés, recreación perezosa) y, con
  `MADV_PAGEOUT`, las páginas file-backed frías de driver/libbamboo
  (nunca `MADV_DONTNEED` en mappings privados: devuelve ceros).

## Límites

- Flex/block/grid son un subconjunto suficiente para apps reales pero no CSS
  completo: sin márgenes negativos de verdad, sin `position: fixed` ni
  alineaciones exóticas del spec; el shrink CSS cubre el eje principal de
  flex (wrap incluido) y deja el scroll exento.
- Un solo estilo de shaping por run (peso/cursiva del run); el color y los
  chips de fondo son pintura, no afectan a la medición.

## Siguientes pasos

- [Guía de Layout](../guides/layout.md) — la superficie fluida.
- [Guía de Texto](../guides/text.md) — markdown, wrap y runs.


## Familias por run

Cada `TextRun` puede pedir su propia
`font_family` (`"monospace"` para código inline y kbd). La resolución de
la cara ocurre por run en `resolve_run_font`, así que un párrafo mezcla
familias sin partir el nodo ni la selección; la clave de cache de layout
incluye la familia de cada run.


## Relleno de texto con gradiente

`Style::text_gradient` + `Element::text_gradient()` (o `disable_text_gradient()`)
rellenan los glifos con `Style::gradient` en vez de `text_color`
(equivalente a CSS `background-clip:text`). El layout y el shaping no cambian:
el renderer asigna al nodo un gradiente de hasta 4 paradas y el fragment
shader `shaders/text.wgsl` lo evalúa con las coordenadas de mundo del glifo
antes de multiplicar por la cobertura. Los clips CSS schema 2 que animan
`background-image` sobre un nodo de texto actualizan ese gradiente por frame
sin rebuild (lo usa `shiny_text` con sus 14 paradas extendidas). Límite: el gradiente se evalúa
en coordenadas de pantalla del nodo (para nodos con rotación 3D fuerte no se
proyecta la máscara de texto).
