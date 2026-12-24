---
title: "Estado"
group: guides
order: 40
summary: "Dos almacenes con trabajos distintos: Ui::state() del host (sobrevive al rebuild y al hot-reload) y Signal<T> para celdas reactivas locales. Más el patrón de controles controlados."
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

> 🌐 [Read in English](../../en/guides/state.md)

# Estado

La vista se reconstruye cuando algo pide rebuild, pero desde la escena retenida un rebuild que solo cambia pintura no vuelve a medir ni a colocar, y los bindings vivos actualizan nodos en sitio sin llamar a la vista. Cualquier cosa que deba sobrevivir vive fuera de la función vista. BamboUI te da dos sitios, y no son intercambiables:

| Almacén | Vive en | Sobrevive a un hot-reload | Cuándo |
| --- | --- | --- | --- |
| `Ui::state()` (`State`) | La ventana (`include/bamboo/core/state.hpp`) | Sí | sliders, filtros, textos, switches: todo lo que el usuario deja puesto |
| `Signal<T>` | Tu objeto | No (muere con tu módulo) | Una celda reactiva local cuyo cambio pide repaint |

## State: el almacén del host

`State` guarda datos planos por clave: float, int, bool y string. Es plano a propósito. Un almacén de plantillas hornearía cada instanciación en el módulo de la vista y haría depender el swap (hot-reload) de que el layout en memoria coincidiera entre generaciones. Cuatro accesores tipados mantienen la frontera en strings y números, como dice la cabecera.

```cpp
const float volume = ui.state().get_float("volume", 40.0f);
const bool compact = ui.state().get_bool("compact", false);
const std::string query = ui.state().get_string("search", "");
const int tab = ui.state().get_int("tab", 0);

ui.state().set_float("volume", next);
ui.state().set_bool("compact", true);
ui.state().set_string("search", texto);

bool existe = ui.state().has("volume");
ui.state().erase("volume");
```

Tres propiedades que importan en el día a día:

1. **Escribir repinta.** El host instala un hook de cambio (`State::on_change`) y cada escritura pide un rebuild. No necesitas llamar además a `request_repaint()` para que un cambio de estado se vea.
2. **Sobrevive al hot-reload.** El módulo de la vista se descarga y se vuelve a cargar; la ventana y su `State` no. Esto es exactamente por lo que el ejemplo de texto guarda la búsqueda, el volumen y cada switch en claves del host y no en variables del módulo.
3. **La clave es el contrato.** Lectura y escritura deben usar la misma clave y el mismo tipo (un `get_bool` sobre una clave guardada como float devuelve el fallback). No hay un registry de claves: la convención del ejemplo es nombre_con_guiones en minúsculas.

## Signal: celdas locales reactivas

`Signal<T>` (`include/bamboo/ui/signal.hpp`) es una celda mínima: leer nunca asigna, y escribir un valor distinto notifica al host con el puntero de la señal. Si la señal alimenta algún binding (`bind_text`, `bind_style`, `bind_bounds`), el host actualiza solo esos nodos retenidos; si no, se mantiene el repaint/rebuild clásico.

```cpp
Signal<int> counter{0};
int ahora = counter.get();
counter.set(1);
counter.update([](int v) { return v + 1; });
counter = 5;
```

Úsalo para estado que pertenece a un objeto tuyo vivo (un store, un modelo de documento), no para lo que la vista debe recordar tras un reload. Una señal capturada en un lambda del módulo muere con el módulo: guárdala en el host o conviértela a `State` si debe sobrevivir.

Detalle honesto de la cabecera: no hay todavía `Computed<T>`/`Effect` genéricos con tracking implícito; el vínculo fino se declara explícitamente al adjuntar un binding con `{&signal}`. El motor retenido ya usa esa fuente para clasificar paint/layout y actualizar nodos sin rebuild.

## Controles controlados: la regla de oro

Los controles interactivos de BamboUI son **controlados**: al activarlos reportan el siguiente valor por callback, pero no lo guardan. La siguiente build debe traer el valor ya actualizado. Sin ese viaje de ida y vuelta, el control se queda donde estaba — y, en el caso del switch y el checkbox, el clip de animación ni siquiera arranca, porque el objetivo no cambió.

```cpp
toggle::SwitchProps sw;
sw.checked = ui.state().get_bool("wifi", true);
sw.on_change = [&ui](bool next) { ui.state().set_bool("wifi", next); };
row.child(toggle::build(sw, ui));

slider::SliderProps vol;
vol.value = ui.state().get_float("volume", 40.0f);
vol.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
row.child(slider::build(vol));
```

Los inputs siguen la misma idea con texto: el campo edita un buffer del host y avisa con `on_text_change` antes del siguiente build, así que quien filtra (la búsqueda de la galería) reacciona con el valor fresco.

## IME y estado del host

El servicio IME (`bamboo::ime::ImeService`) y el buffer de edición viven en
`AppState` (`src/core/app.cpp`), no en la vista: sobreviven a rebuilds y a
hot-reload, y se consultan con `ui.ime()` (`Ui::ime()` devuelve `nullptr` en
hosts headless que no lo conectan). El texto en composición (preedit),
`composing()`, `active_client()`, `candidates()` y `capabilities()` salen del
servicio; el preedit visible se espeja en `Node::ime_state` para el renderer y
en el `code_editor` se lee con `ui.ime()->preedit_for(editor_name)`.

Los campos editables guardan texto, caret, selección, modo overwrite,
historial undo/redo (`ImeEditHistory`, con coalescing por token) y preedit en
`ime::ImeEditableState` (`include/bamboo/ime/ImeText.hpp`); las operaciones
`ime_editable_commit`, `ime_editable_delete_surrounding`,
`ime_editable_undo/redo` y `ime_editable_surrounding` son las mismas que usa
el host y las que se prueban headless. La configuración se carga al arrancar
(`ImeConfig::load_from_env`) y no depende del estado de la vista; las apps
pueden escuchar `ui.ime()->set_on_event`/`set_on_commit`/`set_on_preedit` para
volcar eventos a `State` o a su propio modelo. El detalle de arquitectura,
reglas de teclado y límites está en [Entrada IME](input-ime.md).

## Dónde NO guardar estado

- En un static o un global del fichero de la vista: muere o se reinicia con el módulo recargable, y es la causa número uno de «se me reseteó todo al guardar».
- En un `Element` guardado entre frames: el handle apunta a la arena del frame viejo.
- En el propio control: no tiene memoria entre builds más allá de lo que tú le pases.

## Bindings vivos

Para valores que cambian a menudo (contadores, progreso, texto de estado) el
camino recomendado —y el que usan las apps normales— es dejar de leerlos en
`build()` y adjuntarlos al nodo con `bind_text`, `bind_style`/`bind_bg` o
`bind_bounds`. El binding recibe su fuente (`Signal` o clave de `State`) y el
motor decide automáticamente si basta un repaint o hace falta layout. Ejemplo
completo, reglas de clasificación y límites en
[Actualizaciones retenidas y bindings](retained-updates.md); la comparación
entre default automático, paint-only manual y legacy rebuild está en la
[Guía de decisión](paint-only-guide.md).

## Siguientes pasos

- [Eventos e input](events.md) — escribir estado desde gestos.
- [Tu primera app](../getting-started/your-first-app.md) — el patrón completo.

