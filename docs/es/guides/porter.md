---
title: "Porter (HTML/CSS a C++)"
group: guides
order: 140
summary: "El proyecto bui traduce una página web a código Element de BamboUI: registro de equivalencias por ID, informe de gaps sin silencio y dos modos de emisión. Traduce UI, no comportamiento JS."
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

> 🌐 [Read in English](../../en/guides/porter.md)

# Porter (HTML/CSS a C++)

El porter vive en `port/` y es un proyecto separado dentro de BamboUI:
no toca, enlaza ni incluye desde el core; el único fichero compartido es el
lector JSON sin dependencias (`src/json/json.hpp`). Traduce
**solo la UI**: el comportamiento (JS) se escribe a mano en C++ después.

```text
HTML + CSS ──▶ cascada ──▶ IR ──▶ codegen ──▶ *.cpp
                 │           │
                 └── registro de equivalencias (IDs) ──┘
```

## Compilar y portar

```bash
cmake -S port -B port/build
cmake --build port/build

# Una página con su <link rel=stylesheet> se porta sola, con su CSS:
port/build/bui --port --web --to --native port/examples/button/index.html
# → escribe port/examples/button/index_port.cpp
```

Opciones del CLI (tal cual las declara `port/README.md`):

| Flag | Qué hace |
| --- | --- |
| `-o out.cpp` | Fichero de salida (default: junto a la página, sufijo `_port`) |
| `--css <file>` | Hoja extra a empaquetar (repetible); solo para CSS que el markup no referencia |
| `--assets <dir>` | Mapea URLs remotas de imagen a ficheros locales del mismo nombre en ese dir |
| `--viewport WxH` | Tamaño para evaluar `@media` (default 1280x800) |
| `--registry <dir>` | Directorio del registro de equivalencias |
| `--components` | Emitir componentes nativos en vez de elementos |
| `--name <fn>` | Nombre de la función generada (default: build_port) |
| `--print` | Escribir el código a stdout en vez de a un fichero |
| `--from/--to <web|native>` | Selectores de modo (la invocación habitual es `--port --web --to --native`) |
| `--select` | Elegir interactivamente los ficheros HTML/CSS |
| `--dir <path>` | Directorio a escanear en modo `--select` (default: .) |
| `-h, --help` | Muestra la ayuda del CLI |

El porter nunca toca la red. Para imágenes remotas, descárgalas primero con
el helper incluido y mapea la carpeta: `port/scripts/fetch-assets.sh
page.html assets/`.

## Qué genera

El fichero declara una función que recibe el nodo raíz ya creado por el host
y lo rellena:

```cpp
Element build_port(Ui& ui, Element root);
```

En modo elementos, `ui` no se usa; en modo componentes sí (crea los
componentes nativos). Para ver el resultado necesitas una ventana: el script
`port/examples/run-1.sh --run` porta, compila contra la librería ya
construida y abre la ventana; sin `--run` solo deja el binario de demo.

## El registro: la equivalencia es un ID, no un string

Cada propiedad CSS tiene un ID numérico estable, y ambas direcciones del
porte resuelven a través de ese ID, nunca una contra otra:

```text
css "border-radius" ──┐
                      ├──▶ PropEntry #37 ──▶ Style::radius ──▶ .rounded()
Element::rounded() ───┘
```

| Fichero | Contenido |
| --- | --- |
| `registry/properties.json` | Propiedad CSS → ID → mutador de Element o prop de componente, o motivo de gap |
| `registry/values.json` | Keyword CSS → miembro de enum BamboUI (Justify, Align, FontWeight, TextAlign) y string de manifiesto |
| `registry/tags.json` | Equivalencia HTML: roles por etiqueta, componente nativo + prop de contenido, mapa atributo→prop, envoltorios markdown inline |
| `registry/gaps.json` | Catálogo de gaps conocidos y su estrategia de degradación |

Añadir una propiedad es un cambio de datos: una fila en properties.json (más
los mapeos de valor si lleva keywords). Ningún código del motor cambia.

## Nunca descarta en silencio

Cada corrida informa cobertura:

```text
mapped  19 declarations
states  2
gaps    0
```

Un gap significa «esto lo tiene la web y BamboUI todavía no»: el informe nombra
la propiedad y el motivo, y gaps.json registra la degradación planeada. Los
ejemplos del árbol lo ilustran: la página de ejemplo completa reporta 451
declaraciones con 18 gaps nombrados, frente a 0 gaps de la card simple. El
estado detallado (custom properties, calc, @media por ancho, float, grid de
una columna, balance, SVG inline…) vive en la tabla de estado de
`port/README.md` y esta guía no la duplica.

## Inferencia de layout

BamboUI no tiene flujo HTML, así que el pipeline lo aproxima, solo en el IR:

- html/body (sintetizado si falta) → raíz portada, con fondo, tinta y overflow vivos.
- La raíz del documento siempre habilita scroll: una página larga se alcanza.
- Contenedores block → columna flex; runs inline → una fila con wrap.
- Marcado inline (strong, em, code, a) → runs de markdown sobre un nodo text.
- float izquierda/derecha → fila con columna fija y spacer() empujando.
- linear-gradient → bg_gradient; listas con viñetas o números salvo list-style none.
- Selectores: *, :root, descendente, hijo, hermanos, :not(), first/last-child y :hover como estado de paint.

## Tests

```bash
port/tests/run.sh
```

Incluye diff dorado contra la salida esperada y chequeo de sintaxis del C++
generado contra las cabeceras reales, en ambos modos de emisión.

## Siguientes pasos

- Empieza por el ejemplo `port/examples/button/`: es el hola mundo del porter.
- Estado completo de cobertura: `port/README.md` en el repo.
