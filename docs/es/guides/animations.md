---
title: "Animaciones"
group: guides
order: 100
summary: "Las animaciones son datos JSON, no código: clips declarados en animations/, qué consume cada forma (clips de estado y transiciones de hover), el runtime Anim y el lift genérico."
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

> 🌐 [Read in English](../../en/guides/animations.md)

# Animaciones

Principio del sistema: **ningún tiempo, curva ni valor vive en C++**. Todo clip es un JSON en `animations/<scope>/<name>.json`, validado al configurar (`cmake/BambooAnims.cmake`) y embebido en la librería. Retocar una animación es editar un fichero y recompilar (o ni eso: ver «Hot reload de clips»).

## El formato del clip

```json
{
  "schema": 1,
  "id": "switch/state/thumb",
  "scope": "switch",
  "target": "switch",
  "role": "state",
  "description": "Thumb travel.",
  "tick_rate": 120,
  "keys": [
    { "at": 0,   "values": { "t": 0 } },
    { "at": 170, "values": { "t": 1 }, "ease": "out_cubic" }
  ]
}
```

- `id` sigue la convención scope/role/name, y `scope` debe coincidir con su prefijo; `target` es quién puede reproducirlo (asterisco cualquiera, o el id de un solo componente).
- `trigger` (opcional en el parser, obligatorio en los clips del árbol) declara el disparador: `hover`, `press`, `click`, `toggle`, `loop`, `enter`, `exit`, `state` o `manual`. Las animaciones del manifiesto son solo datos: crear un componente nunca arranca un clip por sí solo. Llama explícitamente a la API del componente o de animación cuando quieras movimiento.
- `description` e `inspiration` son metadatos de datos: la galería y el catálogo los leen del JSON (sin listas de nombres en C++). `inspiration` guarda etiqueta y enlace de la fuente real que inspiró el clip.
- `at` va en milisegundos. Sin `duration_ms`, la última key fija la duración; con él, toda la línea temporal se reescala conservando forma y easings.
- **Vocabulario cerrado de easings** (`src/anim/clip.cpp`): `linear`; familias `in_quad`, `out_quad`, `in_out_quad`, `in_cubic`, `out_cubic`, `in_out_cubic`, `in_quart`, `out_quart`, `in_out_quart`, `in_quint`, `out_quint`, `in_out_quint`, `in_sine`, `out_sine`, `in_out_sine`, `in_expo`, `out_expo`, `in_out_expo`, `in_circ`, `out_circ`, `in_out_circ`, `in_back`, `out_back`, `in_out_back`, `in_elastic`, `out_elastic`, `in_out_elastic`, `in_bounce`, `out_bounce`, `in_out_bounce`; y dos muelles amortiguados normalizados `spring_soft` y `spring_snappy` (0 en u=0, 1 exacto en u=1, con overshoot intermedio). Cualquier nombre desconocido cae al fallback identidad. El canal `t` es la curva de progreso; `linear` ya es un nombre explícito.
- `direct` (boolean, default `false`): los clips *progress* (hover, press, toggle, state) tratan `offset_x`/`offset_y`/`scale` como valores finales multiplicados por `t` y muestrean `opacity` sobre el progreso; los clips *direct* (`"direct": true`) publican todos los canales absolutos sobre la fase, que es lo que necesitan entradas, salidas, loops y pulsos de click que empiezan y/o acaban en reposo.
- Un clip también puede venir horneado como `channels` densos por canal (lo que exporta una herramienta); ambas formas autorales aterrizan en la misma tabla de frames ya eased a `tick_rate`.
- `loop` declara que el clip puede repetirse; nunca lo hace solo. Quien reproduce debe pedirlo también, y pedir loop sobre un clip que no lo declara avisa una vez y lo reproduce una sola vez.
- `paint_hz` (opcional, number, default `0`) fija la cadencia de muestreo de un clip **paint-only en loop**: `0` muestrea cada frame; un valor positivo como `30` limita la animación a 30 Hz para no gastar GPU/CPU en fondos o decoraciones que no necesitan 60 Hz. Solo aplica a players de `ui.anim().motion(...)` con `loop=true`; los clips de estado/hover no lo usan. El parser rechaza valores negativos.

El formato completo campo a campo está en la [referencia de manifiestos](../reference/manifests.md).

### Clips CSS v2 (schema 2)

Además del formato v1 (`keys`/`channels`), un clip puede declararse como CSS
con `"schema": 2`: `keyframes` con selectores `from`/`to`/porcentajes y
`animation` (objeto o shorthand CSS) con duración, delay, timing function,
iteraciones, dirección, fill, play-state y composición. Los dos formatos
conviven en la misma librería, el mismo runtime y los mismos roles de
manifiesto. El detalle completo (tabla de paridad, timing functions,
propiedades, composición, transiciones, convertidor CSS → JSON y límites del
renderer) está en [Animaciones y transiciones CSS](css-animations.md). La fase 2
añade layout animable, `auto`/`interpolate-size`, FLIP, transiciones generales,
eventos, timelines de scroll, transform 3D, cadenas de filtros, clip-path y
gradientes animables: ver [Animaciones de layout, auto y FLIP](css-layout-animations.md),
[Transiciones generales, eventos y timelines de scroll](css-timelines-events.md)
y [Efectos de renderer CSS](css-render-effects.md).

## Qué reproduce qué: dos formas, un runtime

1. **Clips de estado.** El manifiesto del componente los enlaza por rol (p. ej. el switch enlaza state a switch/state/thumb en su `component.json`). Cada vez que el componente pregunta, el clip viaja hacia un objetivo 0..1: un toggle a mitad de camino se redirige en el sitio, sin reiniciar. El progreso eased y los demás canales se muestrean en el mismo instante (el checkbox usa opacity y scale del mismo gesto).
2. **Paint de hover.** El core guarda el estilo de hover como estilo alternativo del nodo objetivo y lo aplica al entrar/salir. Por defecto el cambio es un snap instantáneo a objetivo 0/1 (sin lag, como antes). Un nodo puede **optar por la interpolación** con `Element::hover_transition(clip_id)`: entonces `begin_hover_transition` arranca `hover_from`/`hover_to`/`hover_start` y `advance_hover` mezcla `style` y `hover_style` frame a frame con la curva del clip vía `Anim::mix` (solo paint, sin rebuild ni layout). En los manifiestos se declara con el rol `hover_transition` o con un rol `hover` cuyo clip solo tenga canal `t`; el botón usa `global/transition/hover_soft` (140 ms, `out_cubic`). El renderer ya sabía mezclar por `hover_mix`; ahora el host lo mueve de verdad cuando el nodo lo pide.

Alcance y destino se hacen cumplir al reproducir: un clip de scope switch con target switch solo suena dentro del switch. Un enlace equivocado cae al valor final al instante y avisa una sola vez por pareja (componente, clip), para que un binding mal puesto nunca pinte un frame equivocado.

Un uso real de esta forma: el code editor enlaza los roles `caret` y
`caret_line` a `code_editor/state/caret` y `code_editor/state/caret_line`, y
les pasa la **x** y la **y absolutas** del caret como objetivos. La barra se
desliza en cualquier movimiento dentro de la misma línea (tipear, borrar,
flechas, click) y, si el host activa la animación de filas, también al cambiar
de línea. Ambos clips comparten duración (80 ms) y curva, así que un
movimiento que cambia fila y columna viaja en diagonal. Cada eje es un clip
independiente y `snap` se usa cuando el salto no debe animarse (primera
pintura, recarga del documento). Es el mismo runtime: no hay un timer ni una
duración en el componente.

## El runtime: Anim

`ui.anim()` es el objeto. En una ventana abierta vía `App` está vivo; en builds headless queda inerte y todo aterriza en su valor final, que es lo que hace deterministas los tests.

```cpp
AnimStep s = ui.anim().step("switch", "state", checked ? 1.0f : 0.0f);
AnimStep p = ui.anim().play("button", "feedback", "global/feedback/lift", lifted ? 1.0f : 0.0f);
AnimStep h = ui.anim().hold("button", "feedback", "global/feedback/lift");
ui.anim().set_target(h.key(), 1.0f);
ui.anim().toggle_target(h.key());
ui.anim().snap(h.key(), 0.0f); // salta al valor sin easing
AnimStep m = ui.anim().motion("button", "feedback", "global/feedback/lift");
// Clip CSS schema 2 por nombre, con seek, timing override y loop opcionales:
AnimStep c = ui.anim().play_css("button", "css", "global/css/fade_in_up");
```

Quién conduce los frames tampoco es magia: un clip de estado se muestrea mientras el componente se construye, así que para verlo moverse el árbol debe reconstruirse en cada frame del viaje. El host lo sabe: `ui.anim().active()` es true mientras algo viaja, y `App` marca el frame sucio mientras lo sea, reconstruyendo una última vez al llegar para aterrizar exacto en el objetivo. Un componente construido sin `Ui` se queda donde digan sus props, que es lo que los tests quieren.

Por defecto el hover no avanza por frames: entrar/salir fija la mezcla al instante y pide repaint, sin rebuild (el paint nunca paga layout por un hover). Si el nodo declara `hover_transition(clip)`, `advance_hover` sí interpola `hover_mix` por frame con la curva del clip, también solo-paint. El motion/lift se evalúa igualmente por frame y camina ancestros; ver la sección siguiente y [Eventos e input](events.md).

Para animaciones declarativas de valores (contadores, barras de progreso, pills
que cambian de texto) el camino recomendado es actualizar un `Signal` y dejar que
los bindings retenidos del nodo lo reflejen sin rebuild ni layout cuando la
clasificación automática lo permite; ver [Actualizaciones retenidas y bindings](retained-updates.md). Los benchmarks `random_bench` y `deep_tree_bench` ya usan
ese camino por defecto. El paint-only manual (`set_paint_update`/`request_paint`)
queda como escape hatch avanzado para hot paths estáticos ya perfilados, no como
requisito; ver la [guía de decisión](paint-only-guide.md). Los clips de estado
que se muestrean en `build()` (switch/checkbox) siguen pidiendo rebuild mientras
están activos: es un límite conocido de esta rama.

## Roles de manifiesto y opt-in explícito

`component.json` solo asocia roles con ids de clips; no arranca nada. Crear un
componente con `ComponentRegistry::create()` (o con cualquier builder tipado)
nunca engancha clips `enter`, `loop`, `hover`, `press`, `click` ni `toggle`
por su cuenta. El texto no hace fade-rise ni respira, los inputs no se
deslizan al entrar y los botones conservan su estilo hover estático salvo que
la app pida movimiento mediante la API de animación.

Para reproducir un rol del manifiesto de forma explícita, resuelve el clip con
`ui.components().animation(componente, rol)` y llama a los helpers públicos de
`<bamboo/anim/Motion.hpp>` (o a `ui.anim()` directamente):

```cpp
const std::string enter_clip(ui.components().animation("input", "enter"));
anim::motion_enter(ui, field, "input", "enter", enter_clip);

const std::string hover_clip(ui.components().animation("input", "hover"));
anim::motion_hover(ui, field, "input", "hover", hover_clip);
```

- `motion_hover` → slot primario de paint; sigue al puntero sobre el nodo.
- `motion_press` → slot de press (activo mientras el puntero está pulsado
  sobre el nodo o un ancestro/descendiente, o arrastrando un splitter).
- `motion_click` → pulso de un click (pasa `toggle = true` para alternar).
- `motion_loop` / `motion_enter` → movimiento paint-only en loop o una pasada
  0→1; un nodo puede llevar un clip general y además slots hover/press/click.
- `anim().step` / `anim().play` → clips de estado o custom muestreados por el
  componente en cada rebuild.
- `anim().play_css` / `motion_manual` → clips CSS v2 o reproducción dirigida
  por el host.

Algunos componentes usan esa misma API internamente para su estado funcional:
el slider mueve su thumb con `slider/state/thumb_glide`, checkbox y switch
recorren sus clips de estado con `anim().step`, el code editor mueve el caret
con `code_editor/state/caret` y lo pulsa con `code_editor/loop/caret_pulse`,
select despliega su panel con `select/enter/menu_drop`, resize interpola sus
puntos con `resize/feedback/hover`, y titlebar aplica
`titlebar/feedback/btn_hover` a sus botones de ventana. Se ejecutan porque el
código del componente lo pidió, no porque un manifiesto lo declarara. Los
clips globales sin rol en manifiesto (`global/enter/fade_up`,
`global/feedback/shake`, `global/loop/breathe`…) se reproducen desde código o
desde la galería.

El catálogo completo de los 116 clips (13 históricos + 66 nuevos + 37 clips CSS
v2), con disparador, canales o propiedades CSS, componente que los reproduce e
inspiración enlazada, está en [Catálogo de animaciones](animations-catalog.md).

## Lift: el levantamiento genérico

`animations/global/lift.json` levanta cualquier elemento con una transformación solo-paint. El clip guarda el offset_y final (y scale u offset_x opcionales); `t` es la curva, así que el mismo clip sube al entrar y baja al salir:

```cpp
Element button = ui.components().create("button", ui, props);
lift(ui, button, {.component = "button", .trigger = LiftTrigger::Hover});
lift(ui, chip, {.component = "button", .trigger = LiftTrigger::Click});
LiftHandle handle = lift(ui, manual, {.trigger = LiftTrigger::Manual});
handle.set(true); handle.toggle(); bool up = handle.lifted();
```

- `Hover` sigue el puntero sobre el nodo (el core lo reevalúa contra el árbol colocado, así que un rebuild no se traga el leave). Es además la única superficie de hover que **camina ancestros**: un lift en un ancestro se activa sobre un descendiente, y viceversa (ver la semántica completa en [Eventos e input](events.md)).
- `Click` alterna al pulsar y conserva el click propio del componente.
- `Manual` no adjunta nada: el `LiftHandle` devuelto se usa desde cualquier callback.

Solo cambia la pintura: layout e hit-testing se quedan donde está el elemento. `LiftOptions::component` es opcional; déjalo vacío solo para clips globales.

Para cualquier otro gesto paint-only (por ejemplo el pulso del indicador «Thinking»), `ui.anim().motion(...)` devuelve un `AnimStep` que se engancha al nodo con `Element::motion(step)` (o con los helpers de `Motion.hpp`). El core muestrea el clip cada frame —`offset_x`, `offset_y`, `scale` y `opacity`— sin marcar el árbol sucio ni reconstruirlo. En modo *progress* los offsets se suman y escalas se multiplican por `t`, y `opacity` se muestrea sobre `t`; en modo *direct* cada canal se lee en la fase cruda. Los slots `motion_key` (primario), `motion_alt_key` (segundo general), `motion_press_key` y `motion_click_key` se combinan en el mismo nodo. Un clip en loop puede arrancar con desfase (`phase_offset`, 0..1) para que varios nodos con el mismo clip formen una ola escalonada; los clips sin nodo que los referencie dejan de despertar al host automáticamente.

`ui.anim().clips()` devuelve todos los clips cargados (ordenados por id) para
galerías y tests; `ui.anim().set_clock(fn)` permite inyectar un reloj falso y
avanzar todos los players de forma determinista sin dormir. `global/enter/stagger_up`
está pensado para listas: cada ítem usa `motion_enter`/`motion_loop` con
`phase_offset` creciente (0, 0.08, 0.16…) o el clip `global/enter/stagger_up`
para una cascada de 320 ms.

```json
{
  "schema": 1,
  "id": "global/lab/drift",
  "scope": "global",
  "target": "*",
  "role": "loop",
  "loop": true,
  "paint_hz": 30,
  "duration_ms": 6000,
  "channels": { "t": { "frames": [0.0, 0.5, 1.0] } }
}
```

Con `paint_hz: 30` un fondo animado en loop actualiza su transform paint-only
a 30 Hz mientras el resto de la UI sigue a la cadencia de pantalla: es lo que
usan `animations/global/lab_drift.json` y `lab_drift_small.json` en
`examples/effects_lab`. El `Anim::next_wake()` del runtime respeta esa
cadencia, así el loop no despierta frames de más.

## Clip propio de texto con gradiente

El brillo de `shiny_text` ya no usa un clip CSS: replica el componente React Bits original animando por C++/JS un gradiente de 14 paradas (`TextGradientStops`, hasta 16 en `shaders/text.wgsl`) mediante un timer de 60 Hz y `bind_style` sin rebuild ni layout. Los gradientes de texto siguen disponibles para clips CSS paint-only con `background-image`.

## Hot reload de clips

`ui.anim().poll_assets()` corre desde el bucle de `App` como mucho cada 1 s (intervalo de poll en Anim::poll_assets): reescanea, compara un hash de contenido por fichero y reconstruye la librería solo si algo cambió. La recarga es transaccional — un JSON roto conserva la última versión buena de ese clip, y borrar un fichero vuelve a su copia embebida — y resetea todos los players para que nada se muestree de una tabla que ya no existe.

## Añadir un clip nuevo

1. Crea `animations/<scope>/<name>.json` (un solo fichero) con `id`, `schema`, `scope`, `target`, `role`, `trigger`, `description`, `inspiration`, `tick_rate` y `keys`/`channels` (v1), o `"schema": 2` con `keyframes` + `animation` (v2, ver [css-animations.md](css-animations.md); también puedes generar el JSON con `bamboo_anim_css2json`). Si es loop, marca `"loop": true` (y opcionalmente `paint_hz`); si es entrada/salida/pulso/loop directo en v1, `"direct": true`.
2. Enlázalo donde haga falta: el bloque `animations` del `component.json` del componente. Nada se reproduce automáticamente; lee el rol con `ui.components().animation()` y dispáralo desde el componente o la app con `<bamboo/anim/Motion.hpp>` o `ui.anim()`.
3. Recompila: la tabla se regenera y el clip entra en vigor. `cmake/BambooAnims.cmake` valida id único, prefijo de scope, trigger conocido, descripción no vacía y presencia de `keys`/`channels` en schema 1 o `keyframes` (objeto no vacío) + `animation` (objeto o string) en schema 2; `tests/anim_test.cpp` valida parseo, manifests, catálogo y reproducción, y `tests/anim_css_test.cpp` cubre timing functions, keyframes, composición, transiciones, convertidor, clips embebidos y runtime CSS.

La galería `examples/anim_gallery/` (`bamboo_anim_gallery_example`) recorre
`ui.anim().clips()` y muestra cada clip sobre **el componente real de su
ámbito**: `build_real_component()` en `examples/anim_gallery/view.cpp`
instancia el componente del registro o la API tipada que lo requiere
(select/contextmenu con filas reales, dynamicimage con textura viva, etc.)
con props y contenido de ejemplo (checkbox/switch/slider con estado
controlado, input/multiline editables, code_editor con caret/caret_line,
terminal con comando real, imagecontainer/gifviewer con assets del repo,
icon/shapes/titlebar/scroll/markdown/effects/containers/overlay/tooltip
reales). Un clip nuevo en `animations/<scope>/` usa automáticamente el
componente real de su scope sin tocar C++; para `global` se elige un
componente real representativo según `role`/`trigger`/canales.

La galería usa un **tema local monocromo** (`anim_gallery::theme()`, con la
paleta negra y grises en constantes nombradas de `view.hpp`) sin tocar el
tema global de BamboUI, y una grilla de tres columnas con tarjetas de altura
fija (escenario de 156 px, descripción de cuatro líneas, inspiración y pie
con metadatos + «Reproducir»). Cada tarjeta aplica el clip del JSON con los
helpers de `Motion.hpp` sobre una capa wrapper, o lo consume internamente
cuando el componente ya lo cablea (estado de checkbox/switch/slider, caret
del editor, dots/cápsula de resize, botones de titlebar, panel de select).
Los clips de salida, hover de estilo y demo interno hacen ida y vuelta para
que «Reproducir» y el auto-play no dejen poses pegadas; el auto-play usa una
sola cadena de ticks con generación. Las pestañas por ámbito van en una sola
fila desplazable con flechas y barra horizontal, y el panel superior
compacto muestra componentes reales interactivos (button, checkbox, switch,
slider, input y code_editor). Las capturas de evidencia viven en
`examples/anim_gallery/screenshots/` (incluidas `19_css_global_top.png`,
`20_css_global_phases.png` y `21_css_global_alt_phase.png` para los clips CSS
schema 2 en distintas fases).

Reglas para quien edita clips: un clip de scope switch/target switch solo puede sonar dentro del switch (todo lo demás lleva target asterisco); en v1 sin `duration_ms` la duración sale de los frames ((frames menos 1) dividido por tick_rate); en v2 la duración sale de `animation.duration_ms`/`duration`; y los ids son globales — si colisionan, renombra, no dupliques.

## Rendimiento en la galería

La galería `examples/anim_gallery` activa los clips `loop` visibles de forma
perezosa: al hacer scroll entran y salen del viewport y sus players se
pausan/reanudan (`paint_visibility.hpp` + callbacks `on_layout`/`on_scroll`).
Los clips CSS pesados (detectados por sus propiedades: `filter`,
`backdrop-filter` o canales de layout) sólo corren en hover o al pulsar
«Reproducir» y declaran `paint_hz: 30`; los ligeros declaran `paint_hz: 60`.
En reposo sobre «Todos» no queda ningún loop visible y no se fuerzan frames.

- «Reproducir» en un loop pesado reproduce **una sola pasada** de la duración
  del clip y apaga el target solo (`schedule_after`), sin dejar el
  backdrop-filter encendido hasta cambiar de pestaña.
- Los hovers de estilo (`hover_transition`/`hover_soft`) y los hovers de
  movimiento usan el camino paint-only: `advance_hover` avanza `hover_mix` por
  deadline sin reconstruir la galería. Antes un `play()` no paint-only dejaba
  el árbol reconstruyéndose en cada frame del hover.
- El auto-play sólo dispara reproducciones paint-only por tarjeta (hover,
  press, click, toggle, enter y hovers de estilo). Las tarjetas de estado real
  (checkbox/switch/slider/editor/select/timeline) no se conmutan en cada tick
  automático; si el usuario las activa, su rebuild queda acotado a su propia
  animación y no a un tick global.
- Los loops ligeros se reinician con `Anim::restart()` (mantiene `looping` y
  no necesita rebuild ni incrementar una nonce de estado).
- En reposo sobre «Todos», con el puntero dentro de la ventana y sin input:
  0 frames renderizados / 3 s y ~2 % de CPU; un loop ligero visible se queda
  en ~60 fps (antes 323 fps / 90 % CPU); un clip `paint_hz: 30` produce ~30
  actualizaciones/s; el hover de una tarjeta pesada se queda en 30 fps.

## Siguientes pasos

- [Catálogo de animaciones](animations-catalog.md) — los 116 clips con trigger, canales o propiedades CSS, componente e inspiración.
- [Animaciones y transiciones CSS](css-animations.md) — schema 2, timing functions, composición, transiciones, convertidor y paridad honesta.
- [Referencia de manifiestos](../reference/manifests.md) — cada campo del clip.
- [Estado](state.md) — el viaje de ida y vuelta que un clip de estado necesita.
