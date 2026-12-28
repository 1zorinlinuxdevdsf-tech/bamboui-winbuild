---
title: "Pendientes"
group: pendientes
order: 0
summary: "Trabajo futuro decidido pero no implementado todavía, con su justificación y su puerta de decisión."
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

> 🌐 [Read in English](../../en/pendientes/README.md)

# Pendientes

Cosas investigadas y **decididas a medias a propósito**: hay plan, falta la evidencia o el momento para construirlas. Nada de aquí se promete como disponible hoy.

| Documento | Estado |
| --- | --- |
| [Carga por componente (dlopen)](carga-por-componente.md) | Pendiente — el escalón 1 (parseo + entry diferidos) ya está hecho; este es el escalón 2, bloqueado hasta medir si compensa. |
| [Liquid glass](liquid-glass.md) | Implementado — port del camino de una lente con mips reales, mirror, luz de cursor y hover; quedan cohesión, gotas, bends radial/bezel y formas no rectangulares. |
| [Markdown nivel Obsidian / NSH](markdown.md) | Implementadas fases 0–3 y 5; fase 4 entregada con edición/Live Preview por bloque, ids estables y transacciones. Quedan el conceal dentro del nodo y el alto variable en `code_editor`. |
| [Efectos de apps: roadmap](effects-roadmap.md) | Investigación + prioridades: vibrancy/materials, grano/dither, shimmer, border beam, inner shadow, glow, edge fade, spotlight, mesh gradients y el resto. Sin código. |

## Ya hecho en esta línea

La carga eficiente de componentes ya tiene dos escalones en el core:

1. El entry C de cada componente solo se llama en su primer `create(id)`.
2. El manifiesto JSON tampoco se parsea en `install`: se parsea en su primer uso.
3. El resto de manifiestos se pre-parsea tras cargar la app (`preload_parsed()` programado tras el primer frame), fuera del camino de arranque.

El documento enlazado describe el tercer escalón posible (módulos cargables) y por qué no se hace todavía.
