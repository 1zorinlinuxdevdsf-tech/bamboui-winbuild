---
title: "Resumen de arquitectura"
group: architecture
order: 10
summary: "El recorrido de un frame en BamboUI: build de la vista a nodos en arena, layout, paint a instancias y un render pass WebGPU. Y qué es deliberadamente simple en cada capa."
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

> 🌐 [Read in English](../../en/architecture/overview.md)

# Resumen de arquitectura

BamboUI es una librería de UI con una vista funcional y renderer GPU, pero el
host mantiene una **escena retenida** y clasifica automáticamente cada cambio.
La vista sigue siendo una función pura de `(Ui, estado)`; lo que cambia es que
un rebuild que solo altera pintura no vuelve a medir ni a colocar, y los
bindings vivos actualizan nodos en sitio sin llamar a la vista.

```text
main ──▶ App::run ──▶ ventana GLFW + superficie Dawn (hilo worker GPU en paralelo)
            │
            ├─ build      view(Ui&) ──▶ Frame (arena reciclada, sin asignaciones en régimen)
            ├─ bindings   apply_style/text (antes de layout) ──▶ valores vivos
            ├─ analyse    RetainedScene ──▶ Skip / Incremental / Full
            ├─ layout     measure/arrange (solo si toca) ──▶ rects, scroll resuelto
            ├─ bindings   bounds sobre rects finales ──▶ progreso/barras
            ├─ publish    devtools (si abierto) publica el árbol colocado
            └─ paint      damage hint explícito o snapshot por ruta ──▶ GPU ──▶ present
```

El camino por defecto está descrito en la guía
[Actualizaciones retenidas y bindings](../guides/retained-updates.md); la
comparación de los tres niveles (default automático, paint-only manual como
escape hatch y legacy rebuild como fallback) está en la
[guía de decisión](../guides/paint-only-guide.md).

## Build: handles que escriben en la arena

`Element` no es un objeto con hijos: es un NodeId. Cada mutador
fluido escribe en el `Node` correspondiente del `Frame` actual
(`include/bamboo/core/frame.hpp`) y devuelve el mismo handle. El frame
recicla su capacidad entre frames (los nodos se reutilizan; las callbacks se
descartan al resetear antes de descargar un módulo recargable, para que
ningún std::function apunte a código muerto).

Durante el build, los componentes leen el tema, el estado del host y el
runtime de animación a través de `Ui`, y escriben solo nodos y estilos.
Un componente construido sin `Ui` (tests, headless) queda inerte de
animación por diseño.

## Layout: medir, colocar, desplazar (y reutilizar)

`layout::compute` (`src/layout/layout.cpp`) recorre el árbol dos
veces: medir (tamaños intrínsecos, con memo por generación y `avail_w`+`avail_h`
exactos) y colocar (rects finales, con la misma pasada de sizing flex y arena
de scratch por pase). El texto se mide a través de la pila de texto.

`RetainedScene` (`src/core/retained.{hpp,cpp}`) guarda por nodo su firma de
layout y sus medidas/geometría. Si un rebuild no cambia ninguna firma de layout,
`analyze()` copia rects y medidas y se salta `compute()`. Si el cambio de
layout cae dentro de una caja con ancho y alto definidos, `relayout_subtree()`
recoloca solo esa rama (`LayoutMode::Incremental`); si cruza un contenedor
auto-sized, se hace layout completo. Un cambio estructural se reconcilia por
identidad de ruta persistente (clave o índice): dentro de una caja fija se
recoloca solo esa rama, fuera de ella se cae al camino completo seguro. Para
hosts que marcan sus propios cambios existe la misma idea como API pública:
`Element::layout_dirty()` + `layout::relayout_dirty()` (`<bamboo/ui/layout.hpp>`).

El scroll suave no entra aquí: `step_scroll` desplaza rects ya colocados
por el delta eased, sin re-medir nada. Detalle en
[Layout y texto](layout-and-text.md).

## Paint: instancias, un pase

El renderer convierte el árbol colocado en cuatro familias de instancias
(rect SDF, glifos, imágenes, triángulos tessellados) agrupadas por capa de
paint, y las dibuja en un único render pass WebGPU. El orden de capas
(`index`) es ascendente y decide también el hit-test. Los efectos de
blur se ejecutan como barreras sobre la escena ya pintada. Detalle en
[Renderer](renderer.md).

## Superficies GPU custom y post-proceso

Además de las cuatro familias base, un nodo puede llevar un `CustomPaintSource`
(`include/bamboo/ui/custom_paint.hpp`): `shader_surface` (WGSL data-driven con pases de estado/eventos/muelles/tiempo),
`canvas` (Canvas2D compilado a los batches SDF/triángulos/glifos/imágenes) o
`scene3d` (render offscreen con depth). El renderer emite una barrera
`EffectKind::CustomSurface` que renderiza/compila el contenido y lo compone
con `Style` (opacidad, transform 2D/3D, clip, radio, clip-path y filtros
posteriores); la firma `content_signature(now)` entra en el snapshot de daño
para repintar solo el rect del nodo y `paint_hz` programa el despertar del
host. Los efectos post-proceso WGSL (`shaders/effects/<id>/effect.json`) usan
el mismo mecanismo de barreras post-contenido que grain, con pases ping-pong
sobre targets scratch. La capa pública `bamboo::gpu`
([Guía GPU](../guides/gpu-layer.md)) separa estos módulos de Dawn interno.
`Style::text_gradient` permite rellenar glifos con un `Gradient` (incluido uno
animado por CSS `background-image`) mediante un storage buffer de gradientes
en `shaders/text.wgsl`.

## Actualizaciones sin rebuild

`Element::bind_style/bg/opacity/text_color/border_color/text/bounds` adjuntan
valores vivos a nodos durante el build. El `BindingEngine`
(`src/core/bindings.{hpp,cpp}`) los re-evalúa en sitio cuando cambia un
`Signal` o una clave de `State`, clasifica el cambio (solo paint, override de
geometría `bind_bounds`, o layout) y entrega al renderer un `DamageHint`
explícito para repintar solo el daño. El snapshot por ruta estructural del
renderer sigue siendo el fallback para rebuilds, efectos de backdrop y
mutaciones desconocidas. Cada frame guarda además su `UpdateMode`
(`global`, `structural`, `layout-incremental`, `paint(bindings)`, `manual`)
para devtools/inspector y `BAMBOO_DAMAGE_DEBUG`. El escape hatch manual
`set_paint_update` se audita con `BAMBOO_PAINT_AUDIT=1` usando las mismas
firmas retenidas. Detalle en
[Actualizaciones retenidas y bindings](../guides/retained-updates.md).

## Entrada IME

`App::run` instancia un `bamboo::ime::ImeService` en `AppState` y lo expone
como `Ui::ime()`. La configuración se carga al arrancar desde
`BAMBOO_IME_CONFIG`/`BAMBOO_IME*` (`bamboo::ime::ImeConfig::load_from_env`) y
selecciona un backend del registro (`ImeBackendRegistry`: `ibus` real por
D-Bus/GIO, `xim` preparado, `fake`, `windows`/`macos` en su plataforma o
`none`), con fallback a `auto`/`none` registrado en log. El hilo worker de IBus
solo enlaza eventos en una cola y despierta el bucle con
`glfwPostEmptyEvent`; `ImeService::poll()` los despacha en el hilo de UI.

La integración con el host (`src/core/app.cpp`) mantiene el cliente IME
enfocado (`focus_client`/`blur_client`) al cambiar el foco editable o de
superficie, enruta las teclas antes de atajos globales/superficies/editores,
calcula `set_cursor_rect`/`set_surrounding_text`, y espeja el preedit en
`NodeImeState`. El renderer compone el preedit inline en nodos editables
(`src/render/renderer.cpp`) y el `code_editor` lo inserta como run en la línea
del caret. Los editables guardan su buffer/undo/redo en `ImeEditableState`
(`include/bamboo/ime/ImeText.hpp`). Detalle completo en
[Entrada IME](../guides/input-ime.md).

## Identidad de aplicación e icono

El arranque aplica la identidad de la app (`WindowOptions::app`, o la identidad
embebida generada por `bamboo_app_metadata` en `app_identity.generated.cpp`)
en dos momentos: antes de `glfwCreateWindow`, fijando los hints
`GLFW_X11_CLASS_NAME`, `GLFW_X11_INSTANCE_NAME` y `GLFW_WAYLAND_APP_ID`; y
después de crear la ventana, con el backend de plataforma
(`src/platform/desktop/{x11,wayland,win32}.cpp`, `macos.mm`), que escribe
`WM_CLASS`, `_GTK_APPLICATION_ID`, `_KDE_NET_WM_DESKTOP_FILE`, `_NET_WM_ICON`
multiescala, `WM_SETICON` o el icono del Dock según corresponda. El mismo
manifiesto `app.bamboo.json` alimenta `bamboo_iconpack`, que genera `.desktop`,
metainfo, iconos hicolor, `.ico`, `.icns`, `.rc` e `Info.plist`; la integración
de usuario (`App::install_desktop_integration`/`Ui::set_window_icon`) vive en
`src/platform/desktop/icon_theme.cpp` y `src/core/app.cpp`. Detalle, matriz de
plataformas y límites en
[Identidad de app e icono de ventana](../guides/app-icon-identity.md).

## Lo que corre en paralelo

El arranque solapa el worker de GPU (device, surface y pipelines de Dawn) con
el build+layout del hilo UI: por eso el snapshot de benchmark separa
`gpu_ms` (espera del hilo UI) de device/surface/pipelines (trabajo del
worker). En régimen, un frame sucio reconstruye; sin cambios no se presenta
ningún frame (la presentación es solo ante cambios, como declara
`WindowOptions`), y hover, caret, scroll eased, binding paint-only y
animación solo-paint no reconstruyen ni hacen layout.

## Principios de diseño

- **Core genérico, componentes como carpetas.** El core conoce manifiestos,
  props y builders; nunca un id concreto. Añadir un componente no toca el
  core (ver [Sistema de componentes](component-system.md)).
- **Datos, no código, para lo tunable.** Animaciones y manifiestos son JSON;
  el C++ solo conoce el vocabulario cerrado (easings, canales, tipos de prop).
- **Estado en el host.** Lo que debe sobrevivir a un rebuild o a un swap de
  módulo no vive en la vista (ver [Estado](../guides/state.md)).
- **Una librería compartida siempre.** libbamboo.so lleva Dawn, GLFW,
  HarfBuzz, la fuente y el atlas dentro: copiar la .so basta para correr.

## Límites declarados

- Orden de dibujo por capas de paint con instanciado por familia; el
  anti-aliasing es analítico (SDF), sin MSAA.
- La reconciliación retenida cubre paint/layout y ramas estructurales dentro
  de cajas fijas; un cambio estructural que cruza un contenedor auto-sized
  hace layout completo (fallback deliberado). Los frames con efectos de
  backdrop usan el snapshot clásico/full render. Los clips de estado que se
  muestrean en `build()` (switch/checkbox) siguen pidiendo rebuild mientras
  estén activos (límite conocido, no migrados en esta rama). Un cambio de
  layout disparado por binding hace `layout::compute()` completo.
- `bind_bounds` es override de geometría: no recalcula flex ni mueve hijos;
  debe quedar dentro de una caja fija compatible.
- El motor de bindings no hace tracking implícito de dependencias: las fuentes
  (`Signal`/claves de `State`) se declaran al adjuntar el binding.
- Las superficies GPU custom y los post-procesos tienen límites propios
  documentados en sus guías (HDR no soportado en shader surf, blend normal en
  Canvas2D, 8 luces/un pase en Scene3D, 12 pases por barrera de efecto).
- El paint-only manual (`set_paint_update`/`request_paint`) es un escape hatch
  avanzado para hot paths estáticos; no es el camino por defecto y no
  actualiza layout/hitboxes/foco/scroll/hijos.

## Siguientes pasos

- [Renderer](renderer.md) — pipelines, shaders y atlas.
- [Layout y texto](layout-and-text.md) — medir y colocar.
- [Sistema de componentes](component-system.md) — registro y descubrimiento.
