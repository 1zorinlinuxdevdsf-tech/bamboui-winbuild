---
title: "Devtools"
group: guides
order: 150
summary: "El inspector es una segunda ventana BamboUI que corre como proceso propio: árbol colocado, picker en la ventana de la app, overlay opcional de rects/overflow, consola espejo y un protocolo de una línea por mensaje."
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

> 🌐 [Read in English](../../en/guides/devtools.md)

# Devtools

El inspector es una segunda ventana, construida con BamboUI, que corre como
su propio proceso. Muestra el árbol que la app realmente colocó — ids,
rectángulos, dirección, padding, gap, texto y tipo de forma — más el modo de
update del frame (`global`, `structural`, `layout-incremental`,
`paint(bindings)` o `manual`) y una consola que espeja la salida `BAMBOO_*` de
la app.

Nada en la app necesita saber cómo viajan los datos: el core publica el frame
tras el layout y el inspector lo lee por un socket loopback.

```cpp
#include <bamboo/devtools/devtools.hpp>

devtools::open();        // levanta la ventana del inspector y empieza a publicar
devtools::toggle();      // F12 lo hace por ti dentro de App::run
devtools::close();       // deja de publicar y cierra la ventana
devtools::attached();    // ¿está abierta?
devtools::port();        // puerto loopback, o 0 si está cerrada
```

Arrancar con `BAMBOO_DEVTOOLS=1` abre el inspector al inicio, así que
una configuración de ejecución puede pedirlo sin tocar código. `App::run`
lee esa flag, y el core llama a `devtools::publish()` en cada frame;
llamar a `open()` a mano solo hace falta en hosts que dibujan por su cuenta.

## Picker de elementos

El gesto es el de un inspector de navegador: lo armas en la ventana del
inspector, mueves el puntero sobre la app y el elemento bajo el cursor se
contornea en su sitio con su etiqueta y tamaño. Un click lo selecciona; Esc
sale del modo.

```cpp
devtools::picking();        // ¿está armado el picker?
devtools::set_picking(on);
devtools::selected();       // NodeId seleccionado, o kInvalidNode
devtools::select(id);       // seleccionar desde código de la app
```

Mientras el picker está armado, los clicks pertenecen al inspector: botones,
campos y enlaces de la app no los ven. El contorno es chrome del core pintado
en la capa superior con las primitivas base, marcado para que el hit-testing
y el snapshot publicado lo salten.

La selección sobrevive a rebuilds: el core guarda la ruta del elemento en el
árbol, no el NodeId por frame, y ambas ventanas la muestran. Elegir una fila
en el árbol del inspector selecciona el mismo elemento en la app.

## Overlay de layout y overflow

Además del picker, devtools puede pintar un **overlay de layout** en la app:
un contorno por cada caja colocada (color `primary` del tema) y, para los
hijos cuyo rect se sale del rect de su padre, contorno y badge en `danger` con
el exceso en px. Es chrome del core (`inspector_chrome`), no entra en el
hit-test ni en el snapshot publicado. Está apagado por defecto y se controla de
tres formas:

```cpp
devtools::layout_overlay();          // estado actual
devtools::set_layout_overlay(true);  // API de la app
```

- Botón **Recuadros** en la cabecera del inspector: manda el comando
  `overlay\tmode=1/0` por el socket (el mismo formato que `pick`/`sel`).
- Variable `BAMBOO_DEVTOOLS_LAYOUT_OVERLAY=1` al abrir devtools.
- El canal de datos viaja también en el snapshot: el mensaje `frame` lleva
  `overlay=0/1` y cada `node` lleva `overflow=0/1` y `overflow_px=<exceso>`
  (máximo sobre los cuatro lados, con tolerancia
  `kLayoutOverflowEpsilon = 0.5` px). El canvas del inspector pinta esos nodos
  en `danger` y la cabecera/leyenda muestra el conteo y el exceso; el árbol
  marca las filas con `!`.
- El dump textual (`inspect_tree`, `BAMBOO_INSPECT`) añade ` overflow=+N` en
  las líneas con desborde real.

Para el aviso de overflow del propio motor (`[overflow]` por stderr) usá
`BAMBOO_LAYOUT_DEBUG` (ver [Layout](layout.md) y
[Variables de entorno](../reference/environment-variables.md)).

## Cómo conecta

```text
app process                                 devtools process
App                  layout::compute        bamboo_devtools --port=N
publish ───────────── 127.0.0.1:N ───▶ snapshot + logs
set_log_sink ──────── frames/logs ────  view (BamboUI)
```

- La app enlaza un puerto loopback **efímero**; no hay puerto fijo ni fichero
  PID. El puerto viaja al inspector en su línea de comandos.
- El binario del inspector se busca junto al ejecutable de la app, o donde
  apunte `BAMBOO_DEVTOOLS_BIN`. El hijo nace detached (setsid) y limpia
  `BAMBOO_DEVTOOLS` para que un inspector nunca abra otro inspector.
- Un inspector a la vez: una ventana nueva reemplaza a la vieja.

## Formato de cable

Un mensaje por línea, campos separados por tabuladores, pares clave=valor:

| Mensaje | Campos |
| --- | --- |
| frame | seq w h scale title hover sel update overlay |
| node | id parent kind x y w h dir gap pad shape caret focused overflow [overflow_px] key text |
| end | cierra un frame |
| log | level text |
| bye | el inspector se está cerrando |
| overlay | comando ventana→app: `mode=1/0` activa el overlay de layout |
| pick | comando ventana→app: `mode=1/0` arma el picker |

Los frames se estrangulan a ~25 por segundo: un inspector lee un árbol, no
una tasa de frames, y publicar más lento que el paint mantiene la
serialización fuera del camino caliente. Los frames no leídos se reemplazan,
no se encolan; las líneas de log sí se encolan (con cota). El campo `update`
del mensaje `frame` es aditivo y los campos previos conservan su orden; el
valor sale de `Frame::update_mode()` y se muestra en la cabecera del canvas.

## La ventana

- **Inspector** — izquierda: cada nodo, indentado por profundidad, con su
  clave o texto; derecha: el viewport de la app escalado para caber, con un
  rectángulo por nodo dibujado por el componente shapes (los que exceden a su
  padre en `danger` y con `!` en el árbol). El nodo seleccionado se contornea
  en color de acento. La cabecera tiene el botón `Recuadros` para el overlay
  en la app. La leyenda del layout incluye
  `update=<modo>` para ver si el frame salió del default automático, de un
  relayout incremental, de un rebuild global/estructural o del escape hatch
  manual; los nombres y su significado están en la
  [guía de decisión](paint-only-guide.md).
- **Consola** — las líneas de log de la app, coloreadas por nivel, las más
  nuevas abajo.

## Sin ventana: el inspector textual

Para tests y capturas CI existe la lectura pura del frame
(`include/bamboo/core/inspector.hpp`), sin ventana ni GPU:

```cpp
std::string dump = inspect_tree(frame);          // una línea por nodo, indentado
auto path = inspect_path_at(frame, x, y);        // ruta raíz→hoja bajo un punto
std::string mode = inspect_update_mode(frame);   // "update=global" / ...
InspectOptions opts;
opts.show_update_mode = true;
std::string with_mode = inspect_tree(frame, opts); // antepone update=<modo>
```

El dump de `BAMBOO_INSPECT` en modo embebido ya antepone `update=<modo>`. El
modo de update también aparece en la línea `[dmg]` con `BAMBOO_DAMAGE_DEBUG=1`.

## Límites

- Solo se espeja el sink de log de BamboUI; un printf de tu código se queda en
  la terminal.
- El árbol se capa a 400 filas y la consola a 600 líneas para mantener el
  panel responsivo.
- La selección es solo del lado inspector: no conduce la app.
- El spawn de procesos está implementado para POSIX; en otras plataformas
  puedes arrancar `bamboo_devtools --port=N` tú mismo y llamar a
  `open()` para publicar.

## Siguientes pasos

- [Benchmarks](benchmarks.md) — medir sin el inspector delante.
- [Variables de entorno](../reference/environment-variables.md) — flags de devtools y diagnóstico.
