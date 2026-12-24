---
title: "Transiciones generales, eventos y timelines de scroll"
group: guides
order: 103
summary: "Transiciones CSS entre frames para cualquier propiedad, eventos de ciclo de vida con timestamps, y animaciones dirigidas por scroll()/view() con animation-range."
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

> 🌐 [Read in English](../../en/guides/css-timelines-events.md)

# Transiciones generales, eventos y timelines de scroll

## Transiciones generales

`Element::transition(css)` ya no se limita al hover. El motor
`CssTransitionRuntime` (`include/bamboo/anim/CssTransitionRuntime.hpp`,
`src/anim/css_transition_runtime.cpp`) mantiene una `TransitionRun` por clave
estable de nodo (`transition_node_key`: `Node::key` o path estructural). En
cada rebuild el host compara el estilo objetivo nuevo contra el último
objetivo conocido; si difiere en alguna propiedad animable arranca o
interrumpe la transición desde el valor mezclado actual, con duración, retardo
y timing propios por propiedad (`TransitionList`). En frames sin rebuild el
host muestrea el estilo mezclado y lo aplica sin reflow cuando sólo cambian
propiedades de pintura; si cambia una propiedad de layout marca el nodo sucio
y relaya el subárbol.

El hover mantiene su camino histórico (`hover_style` + `Element::transition`
en `advance_hover`), que sigue funcionando sin cambios. Los nodos con
`hover_style` se excluyen del runtime general para no duplicar mezclas.

## Eventos de ciclo de vida

`include/bamboo/anim/CssEvents.hpp` define `CssEventType`:

`animationstart`, `animationiteration`, `animationend`, `animationcancel`,
`transitionrun`, `transitionend`, `transitioncancel`.

Cada evento lleva `key`, `name` (clip o propiedad), `timestamp_ms` del reloj
del runtime (el reloj falso de `Anim::set_clock` en tests), `elapsed_ms` y
`iteration`. `CssEventTracker` es un estado POD por jugador que detecta cruces
de frontera una sola vez al muestrear: inicio del intervalo activo, cada
iteración y fin; `animationcancel` se emite cuando un target CSS se apaga
antes de terminar. Los timelines de scroll no emiten eventos de reloj.

Dos APIs de callback:

- `Anim::set_event_callback(fn)` para eventos globales de los jugadores CSS.
- `Element::on_animation_event(fn)` para recibir eventos en el nodo que tiene
  los slots de motion/transition.

## Scroll-driven timelines

El parser v2 y el convertidor aceptan:

- `animation-timeline: scroll()` / `scroll(nearest|root|self [block|inline])`.
- `animation-timeline: view([block|inline])`.
- `animation-range: <inicio> <fin>` con porcentajes o rangos nombrados
  básicos (`cover`, `contain`, `entry`, `exit`, `entry-crossing`,
  `exit-crossing`).

En JSON, `animation.timeline` puede ser un string CSS
(`"scroll(nearest block)"`, `"view()"`) o un objeto
`{"type":"scroll","scroller":"nearest","axis":"block"}`; `animation.range`
es un string y se normaliza a `range_start`/`range_end` en `AnimationSpec`
(junto con `TimelineSpec`).

El runtime `include/bamboo/anim/CssTimeline.hpp` /
`src/anim/css_timeline.cpp` resuelve el progreso por frame desde el estado de
scroll existente del `Frame`:

- `scroll(...)`: `progreso = scroll_offset / scroll_max` (o `offset_x /
  max_x` para `inline`) del contenedor de scroll elegido; con `max = 0` el
  progreso es 0.
- `view(...)`: visibilidad del rect del elemento dentro del viewport del
  contenedor de scroll: `(viewport_bottom - target_top) / (viewport_h +
  target_h)`.
- El progreso crudo se mapea linealmente a `[range_start, range_end]`.

`advance_motion` inyecta ese progreso en `CssLayer::timeline_driven` /
`timeline_progress`; `sample_css_layer` aplica los keyframes con ese progreso
en vez del reloj. No hay timers ni reloj involucrado: un `scrollTo` o
`layout::set_scroll_offset()` del host cambia el estilo en el siguiente
muestreo paint-only. El layout sampling de `CssLayout` respeta el mismo
override para animaciones de layout dirigidas por scroll.

Los rangos nombrados se aproximan a fracciones normalizadas (`cover` 0–1,
`contain` 0.25–0.75, `entry` 0–0.5, `exit` 0.5–1): no se implementa el modelo
completo de named ranges dependiente del tamaño del objetivo.

## Límites honestos

- Las transiciones generales se identifican por `Node::key` o por path
  estructural; si un componente reordena hijos sin claves estables, la
  transición puede reiniciarse.
- Un nodo con animación CSS de keyframes y transición general a la vez aplica
  primero la mezcla de transición y luego las capas CSS; el runtime general se
  omite en nodos con motion keys activos para no pisar la muestra paint-only.
- `animation-timeline: scroll(root)` elige el primer contenedor de scroll hijo
  de la raíz si la raíz no es scrollable.
- `view()` usa el rect actual (ya desplazado por `set_scroll_offset`) del nodo
  frente al rect del contenedor; no tiene en cuenta transforms paint-only.
