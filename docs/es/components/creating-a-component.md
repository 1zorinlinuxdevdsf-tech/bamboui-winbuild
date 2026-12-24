---
title: "Crear un componente"
group: components
order: 5
summary: "El contrato completo: carpeta data/api/syntax/logic/ui, manifiesto component.json, entry C único, descubrimiento en CMake y las reglas que mantienen el core genérico."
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

> 🌐 [Read in English](../../en/components/creating-a-component.md)

# Crear un componente

Un componente es una carpeta autocontenida en `components/`. El core
lo descubre por su `data/component.json`, lee su metadata y llama a un
único entry point en C. Ningún fichero del core incluye una cabecera de
componente ni nombra un id: esa es la propiedad que hace que añadir un
componente no toque el core.

```text
components/<id>/
  data/component.json      manifiesto: id, name, version, entry, props, animaciones
  api/                     superficie imperativa para otros componentes
  syntax/                  ayudantes fluidos/de estilo de este componente
  logic/                   estado puro, sin GPU, testeable
  ui/                      construye el árbol Element y exporta el entry point
```

Las cabeceras públicas viven en
`include/bamboo/components/<id>/`. Otro código puede hablar con un
componente solo a través de su `Api` (y sus `Types`); `ui/`,
`logic/` y `syntax/` son privados de la carpeta.

## El manifiesto

`data/component.json` es el contrato entre la carpeta y el core. Se
embebe literal en el build y lo parsea `bamboo::parse_manifest`.

```json
{
  "id": "button",
  "name": "Button",
  "version": "0.1.0",
  "entry": "button",
  "description": "Clickable action.",
  "props": {
    "label": { "type": "string", "default": "Continue" },
    "size": { "type": "number", "default": 14 },
    "disabled": { "type": "boolean", "default": false }
  }
}
```

| Campo | Significado |
| --- | --- |
| `id` | Único. Debe coincidir con el nombre de la carpeta y con el patrón [a-z][a-z0-9_]* |
| `name` | Nombre legible, para logs. Default: el id |
| `version` | Versión del manifiesto. Default: 0.0.0 |
| `entry` | Sufijo de entry. Debe coincidir con el id; el símbolo C deriva de él |
| `description` | Opcional, informativo |
| `props` | Esquema de los datos que acepta el componente |
| `animations` | Opcional: rol → id de clip (binding de animaciones) |

Cada prop declara `type` (string, number, boolean), un `default`
opcional y un `required` opcional. El core aplica los defaults, superpone
lo del llamante y avisa de los required ausentes; nunca interpreta una clave.

El campo a campo completo (incluido el clip) está en la
[referencia de manifiestos](../reference/manifests.md).

## El entry point

`ui/ui.cpp` mapea la bolsa genérica `Props` a las props tipadas del
componente y exporta el entry C que registra el builder:

```cpp
#include <bamboo/component/entry.hpp>

namespace {
bamboo::Element build_button(bamboo::Ui& ui, const bamboo::Props& props) {
    // Lee props.string("label"), props.number("size"), props.boolean("disabled")
}
} // namespace

BAMBOO_COMPONENT_ENTRY(button, build_button)
```

El macro expande a la declaración del símbolo C que llama a
`registry.register_builder("button", build_button)`. Un componente
registra exactamente un builder para exactamente un id de manifiesto.

## Descubrimiento y distribución

`cmake/BambooComponents.cmake` busca
`components/*/data/component.json`, valida que cada componente tenga
`data/ api/ syntax/ logic/ ui/` y que id == carpeta, y genera la tabla
de registro en el build. En tiempo de ejecución, `App` posee un
`ComponentRegistry`, carga la tabla, y la ventana construye con
`ui.components().create(id, ui, props)`. El registro:

1. registra id + JSON + entry **sin parsear el manifiesto ni llamar al entry C** (el parseo ocurre en el primer uso del manifiesto),
2. en el primer `create(id)`, llama al entry C para obtener el builder (carga perezosa: el parseo de manifiestos restantes ocurre tras cargar la app, en idle vía `preload_parsed()`; un componente nunca creado nunca registra su builder),
3. rellena los defaults del manifiesto (avisando de los required ausentes),
4. superpone las props del llamante e invoca el builder.

El manifiesto es datos: con la ventana abierta, la app lo relee del disco
cuando cambia y el siguiente build recoge defaults y bindings nuevos sin
recompilar. La identidad no es dato: añadir o quitar un componente sigue
pidiendo rebuild, y una edición malformada o cuyo id ya no casa con su
carpeta conserva el último manifiesto bueno.

## Anatomía de las capas

| Capa | Qué va ahí | Qué no va |
| --- | --- | --- |
| `data/` | El manifiesto (único fichero de contrato) | Código |
| `api/` | La superficie tipada pública (`build(props)` y congéneres) | Pintura directa |
| `syntax/` | Cómo aplicar estilo/props a un `Element` existente | Estado con dueño |
| `logic/` | Resolución pura de valores (clamps, defaults derivados) | GPU, ventana, frames |
| `ui/` | Construcción del árbol y el entry C | Lógica reusable por otros |

Componentes de referencia para copiar la forma sin copiar el contenido:
`components/base/` (la superficie de ventana) y `components/text/`
(texto con markdown; ver su página). Cada uno documenta su reparto de capas
en su `api/` y `ui/`.

## Reglas

1. **El core es genérico.** Si una clave o un id aparece en `src/` o en
   `include/bamboo/component/`, pertenece a la carpeta del componente.
2. **Los tipos son POD.** Nada de recursos con dueño en la superficie de
   tipos; un string para texto y el resto numérico.
3. **Logic es headless.** Si necesita GPU o ventana, va en `ui/` o en el
   renderer del core.
4. **Syntax escribe a través del frame.** Los mutadores de `Element`
   guardan en la arena del frame actual; no conserves un `Style&` entre frames.
5. **Tema, no hardcode.** Lee `Theme::current()` para colores, radios y
   tokens de espaciado.
6. **Una carpeta, un entry.** Exactamente un builder registrado por manifiesto.

## Checklist para públicar uno nuevo

1. Crea `components/<id>/data/api/syntax/logic/ui/` con el manifiesto.
2. Escribe el entry C con `BAMBOO_COMPONENT_ENTRY`.
3. Reconfigura y compila: CMake descubre la carpeta sin tocar ningún fichero.
4. Añade su cabecera pública bajo `include/bamboo/components/<id>/`.
5. Crea su página en `docs/es/components/<id>.md` con la tabla de props
   generada del manifiesto y enlázala desde el índice.

## Componentes que son apps completas

Algunos componentes no son widgets: son superficies con estado, buffer e
input propios (un editor de código, una terminal, un canvas). El contrato
sigue siendo el mismo (una carpeta, un entry), pero por dentro se
organizan como una mini-aplicación. El editor (`components/code_editor/`)
es el ejemplo canónico; lo que el core pone a su disposición:

### Superficie enfocable

`Element::focusable()` marca un nodo como superficie con teclado propio.
Al presionarlo (o a un descendiente) toma el foco por su `key()`; los
eventos llegan en este orden:

1. `on_key(key, action, mods)` — GLFW `GLFW_KEY_*`/`GLFW_MOD_*`. Devolver
   `true` consume: ni los campos editables ni los atajos de ventana lo ven.
2. `on_char(codepoint)` — texto confirmado (incluye `\t`).
3. `on_pointer_down/move/up(x, y)` — px locales, con captura hasta soltar.

El foco sobrevive rebuilds por clave (`sync` en el host, igual que el foco
de edición). `Ui::request_focus(key)` lo pide desde la app;
`Ui::surface_focused(key)` lo consulta (p. ej. para pintar el caret solo
cuando la superficie tiene el foco). Un press fuera de la superficie lo
suelta, y enfocar un campo editable lo reemplaza.

### Estado que sobrevive rebuilds

Los componentes son funciones de build sin estado: el estado vive en un
registry del componente indexado por `name` (objetos C++ estables tras un
`unique_ptr`), nunca en el árbol. El host sincroniza su valor inicial contra
una copia «último valor aceptado»: si el buffer diverge, manda el buffer.
`bamboo::code_editor::buffer_text(name)` / `close_editor(name)` son el
patrón de lectura y baja.

### Pintado sin rebuild

Keystrokes, caret y decoraciones no reconstruyen la app entera: se expresan
como datos del nodo (`LineDecor`: runs, rects, líneas verticales, sufijos de
gutter) que el viewport convierte a Elements ya recortados por el clip del
layout. Un cambio de estado se anuncia tocando un slot de `ui.state()`
(el host ya marca dirty al cambiar state), y el siguiente build pinta el
resultado completo y consistente — sin parpadeos entre capas.

### Virtualización de contenido largo

Para documentos/listas enormes: construye solo la ventana visible (con
overscan generoso) entre dos spacers de altura exacta, marca el viewport
con `virtualized(true)` + `virtual_row_height(h)`, y lee el offset con
`ui.scroll_offset(key)` / `scroll_offset_x(key)` en cada build. El scroll
suave desplaza rects sin rebuild; el host reconstruye la ventana al salir
de ±12 filas del offset construido.

### Sintaxis y decoraciones (contrato con el host)

El componente define la interfaz que **pide**; el host la implementa desde
sus fuentes (gramáticas, paquetes de extensión, WASM…). En el editor:
`SyntaxProvider` (`grammar_for` / `query_for(kind)` / `config_for`). Cada
capacidad es una decoración independiente en su propia carpeta, instanciada
por un registry solo si el provider la alimenta. Añadir un lenguaje es
trabajo del host; añadir una decoración, un folder nuevo en el componente.

## Siguientes pasos

- [Índice de componentes](README.md) — los 25 que ya existen.
- [Arquitectura: sistema de componentes](../architecture/component-system.md) — el registro por dentro.
