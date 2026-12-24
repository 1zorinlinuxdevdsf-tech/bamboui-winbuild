---
title: "Arrastrar y soltar"
group: guides
order: 90
summary: "Mover items entre contenedores: cualquier nodo puede ser origen, destino o ambos; las claves viajan como strings, los grupos viajan juntos y DropEvent dice en qué mitad cayó la suelta."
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

> 🌐 [Read in English](../../en/guides/drag-and-drop.md)

# Arrastrar y soltar

Arrastrar un valor (un slider) y arrastrar un item (una pestaña, una fila, una card) son gestos distintos. El segundo es el sistema de esta guía: la pieza que se agarra conserva su identidad por clave aunque el árbol se reconstruya a mitad de gesto, porque el gesto vive en el host y no en el frame.

## Los tres roles de un nodo

`Element` puede marcar cualquier nodo como item, como destino, o como ambos a la vez (A puede descansar sobre B y B sobre A):

```cpp
chip.drag_item("diseno");
chip.drag_item("adjuntos", "lote");
chip.drag_axis(DragAxis::Horizontal);
lane.drag_bounds(true);

lane.drop_target("*", [](const DropEvent& e) { });
lane.drop_target("lote,diseno", handler);
```

Los controles que viven dentro de una superficie arrastrable (el botón de
menú o el selector de proyecto de la titlebar, por ejemplo) se excluyen del
hit test de drag con `ignore_drag()`. El nodo y su subárbol siguen recibiendo
clics, hover y foco con normalidad; simplemente no inician el arrastre del
ancestro:

```cpp
Element menu = button("menu");
menu.ignore_drag();          // el press no se convierte en window drag
menu.child(icon("menu"));    // el icono tampoco, hereda la exclusión
```

El componente `dragdrop` pone el mismo comportamiento (más una caja transparente) con props: `mode` (drag, drop o both), `key`, `group` y `accepts`. Sobre un nodo que ya existe, la API tipada es la vía limpia, como hace la card de lanes del ejemplo:

```cpp
dragdrop::DragDropProps target;
target.mode = "drop";
target.accepts = "*";
dragdrop::apply(lane, target);
lane.key("pending");

lane.on_drop([&ui](const DropEvent& e) {
    for (const std::string& moved : e.items) {
        ui.state().set_string("dd_lane_" + moved, "pending");
    }
});
```

## Qué recibe el destino: DropEvent

`DropEvent` (`include/bamboo/core/dragdrop.hpp`) viaja en strings, nunca en NodeIds: el árbol se reconstruye entre frames y el gesto sobrevive a todos esos builds.

| Campo | Qué es |
| --- | --- |
| `item` | Clave del item agarrado |
| `group` | Su grupo (vacío si viaja solo) |
| `items` | Todas las claves del gesto, agarrado incluido: soltar el grupo lo mueve entero |
| `target` | key del nodo destino que aceptó (vacío si no tiene) |
| `x/y/dx/dy` | Punto de suelta en ventana y el desplazamiento desde el press |
| `side` | Mitad del destino bajo el puntero: None, Before o After |

`side` es lo que permite insertar antes o después de una pestaña: el destino se parte por la mitad y el evento dice en cuál cayó la suelta.

El callback corre antes del siguiente build, así que puede reescribir el estado (la lane de cada item, como arriba) y el frame siguiente ya pinta el nuevo orden. Nunca necesitas un flag de «recién soltado».

## Pintar el gesto en curso

Mientras arrastras, cualquiera que construya elementos puede preguntar cómo va el gesto y pintar en consecuencia (la lane se ilumina, el chip agarrado se atenúa). Todo es de solo lectura y seguro sin ventana (inerte en headless):

```cpp
bool enEstaLane = dragdrop::target() == "pending";
bool arrastrando = dragdrop::moving("diseno");
float dx = dragdrop::dx();
if (dragdrop::active()) { }
```

Grupos comparten destino: dos items con el mismo group se agarran juntos, y la condición de aceptación se evalúa contra el grupo igual que contra una clave. Un token terminado en asterisco acepta un espacio de claves (por ejemplo, el prefijo tab_ seguido de asterisco acepta todo lo que empieza por tab_), dejando que otros arrastres caigan al destino inferior en vez de ser tragados por la tira.

Detalle de baremo: un press no se convierte en arrastre hasta recorrer `DragSession::kThreshold` (4 px), para que una card arrastrable siga siendo clickable.

## Eje y límites en tiras de pestañas

Un pill de pestaña usa `DragAxis::Horizontal` dentro de un ancestro marcado `drag_bounds`: el punto agarrado se mantiene bajo el cursor mientras se desliza, y la tira lo frena en sus extremos aunque un reorder en vivo mueva su hueco de layout.

## Siguientes pasos

- [Eventos e input](events.md) — arrastrar valores (sliders, pads 2D).
- Página del componente: [dragdrop](../components/dragdrop.md).
