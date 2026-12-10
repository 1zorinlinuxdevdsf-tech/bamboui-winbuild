---
title: "Pendientes"
group: pendientes
order: 0
summary: "Trabajo futuro decidido pero no implementado todavía, con su justificación y su puerta de decisión."
---

# Pendientes

Cosas investigadas y **decididas a medias a propósito**: hay plan, falta la evidencia o el momento para construirlas. Nada de aquí se promete como disponible hoy.

| Documento | Estado |
| --- | --- |
| [Carga por componente (dlopen)](carga-por-componente.md) | Pendiente — el escalón 1 (parseo + entry diferidos) ya está hecho; este es el escalón 2, bloqueado hasta medir si compensa. |

## Ya hecho en esta línea

La carga eficiente de componentes ya tiene dos escalones en el core:

1. El entry C de cada componente solo se llama en su primer `create(id)`.
2. El manifiesto JSON tampoco se parsea en `install`: se parsea en su primer uso.
3. El resto de manifiestos se pre-parsea tras cargar la app (`preload_parsed()` programado tras el primer frame), fuera del camino de arranque.

El documento enlazado describe el tercer escalón posible (módulos cargables) y por qué no se hace todavía.
