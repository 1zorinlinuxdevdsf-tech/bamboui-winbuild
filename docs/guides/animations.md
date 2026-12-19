---
title: "Animaciones"
group: guides
order: 100
summary: "Las animaciones son datos JSON, no código: clips declarados en animations/, qué consume cada forma (clips de estado y transiciones de hover), el runtime Anim y el lift genérico."
---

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
- `at` va en milisegundos. Sin `duration_ms`, la última key fija la duración; con él, toda la línea temporal se reescala conservando forma y easings.
- Easings conocidos (vocabulario cerrado en `src/anim/clip.cpp`): in_cubic, out_cubic, in_out_cubic, out_quint, in_out_sine, out_back. Cualquier otro nombre —incluido `linear`— cae al fallback identidad. El único canal que todo componente usa es `t` (la curva).
- Un clip también puede venir horneado como `channels` densos por canal (lo que exporta una herramienta); ambas formas autorales aterrizan en la misma tabla de frames ya eased a `tick_rate`.
- `loop` declara que el clip puede repetirse; nunca lo hace solo. Quien reproduce debe pedirlo también, y pedir loop sobre un clip que no lo declara avisa una vez y lo reproduce una sola vez.
- `paint_hz` (opcional, number, default `0`) fija la cadencia de muestreo de un clip **paint-only en loop**: `0` muestrea cada frame; un valor positivo como `30` limita la animación a 30 Hz para no gastar GPU/CPU en fondos o decoraciones que no necesitan 60 Hz. Solo aplica a players de `ui.anim().motion(...)` con `loop=true`; los clips de estado/hover no lo usan. El parser rechaza valores negativos.

El formato completo campo a campo está en la [referencia de manifiestos](../reference/manifests.md).

## Qué reproduce qué: dos formas, un runtime

1. **Clips de estado.** El manifiesto del componente los enlaza por rol (p. ej. el switch enlaza state a switch/state/thumb en su `component.json`). Cada vez que el componente pregunta, el clip viaja hacia un objetivo 0..1: un toggle a mitad de camino se redirige en el sitio, sin reiniciar. El progreso eased y los demás canales se muestrean en el mismo instante (el checkbox usa opacity y scale del mismo gesto).
2. **Paint de hover.** El core guarda el estilo de hover como estilo alternativo del nodo objetivo y lo aplica al entrar/salir. Ojo, estado actual del código: en `App::run` el cambio es un snap instantáneo a objetivo 0/1 (`begin_hover_transition` fija `hover_mix` y limpia el clip; `advance_hover` es no-op), así que el clip `global/feedback/hover` existe como dato pero esta ruta **no interpola** el hover frame a frame. El renderer sí sabe mezclar por un `hover_mix` intermedio si un host lo fijara entre 0 y 1.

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
```

Quién conduce los frames tampoco es magia: un clip de estado se muestrea mientras el componente se construye, así que para verlo moverse el árbol debe reconstruirse en cada frame del viaje. El host lo sabe: `ui.anim().active()` es true mientras algo viaja, y `App` marca el frame sucio mientras lo sea, reconstruyendo una última vez al llegar para aterrizar exacto en el objetivo. Un componente construido sin `Ui` se queda donde digan sus props, que es lo que los tests quieren.

Para el hover no hay avance por frames: entrar/salir fija la mezcla al instante y pide repaint, sin rebuild. El paint nunca paga layout por un hover. (El motion/lift sí se evalúa por frame y camina ancestros; ver la sección siguiente y [Eventos e input](events.md).)

Para animaciones declarativas de valores (contadores, barras de progreso, pills
que cambian de texto) el camino recomendado es actualizar un `Signal` y dejar que
los bindings retenidos del nodo lo reflejen sin rebuild ni layout cuando la
clasificación automática lo permite; ver [Actualizaciones retenidas y bindings](retained-updates.md). Los benchmarks `random_bench` y `deep_tree_bench` ya usan
ese camino por defecto. El paint-only manual (`set_paint_update`/`request_paint`)
queda como escape hatch avanzado para hot paths estáticos ya perfilados, no como
requisito; ver la [guía de decisión](paint-only-guide.md). Los clips de estado
que se muestrean en `build()` (switch/checkbox) siguen pidiendo rebuild mientras
están activos: es un límite conocido de esta rama.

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

Para cualquier otro gesto paint-only (por ejemplo el pulso del indicador «Thinking»), `ui.anim().motion(...)` devuelve un `AnimStep` que se engancha al nodo con `Element::motion(step)`. El core muestrea el clip cada frame —opacidad, offset y escala— sin marcar el árbol sucio ni reconstruirlo. Un clip en loop puede arrancar con desfase (`phase_offset`, 0..1) para que varios nodos con el mismo clip formen una ola escalonada; los clips sin nodo que los referencie dejan de despertar al host automáticamente.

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

## Hot reload de clips

`ui.anim().poll_assets()` corre desde el bucle de `App` como mucho cada 1 s (intervalo de poll en Anim::poll_assets): reescanea, compara un hash de contenido por fichero y reconstruye la librería solo si algo cambió. La recarga es transaccional — un JSON roto conserva la última versión buena de ese clip, y borrar un fichero vuelve a su copia embebida — y resetea todos los players para que nada se muestree de una tabla que ya no existe.

## Añadir un clip nuevo

1. Crea `animations/<scope>/<name>.json` (un solo fichero).
2. Enlázalo donde haga falta: el bloque `animations` del `component.json` del componente.
3. Recompila: la tabla se regenera y el clip entra en vigor.

Reglas para quien edita clips: un clip de scope switch/target switch solo puede sonar dentro del switch (todo lo demás lleva target asterisco); sin `duration_ms` la duración sale de los frames ((frames menos 1) dividido por tick_rate); y los ids son globales — si collides, renombra, no dupliques.

## Siguientes pasos

- [Referencia de manifiestos](../reference/manifests.md) — cada campo del clip.
- [Estado](state.md) — el viaje de ida y vuelta que un clip de estado necesita.
