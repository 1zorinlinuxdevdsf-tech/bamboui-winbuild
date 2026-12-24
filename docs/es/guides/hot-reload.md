---
title: "Hot-reload"
group: guides
order: 130
summary: "Editar y ver el cambio con la ventana abierta: BAMBOO_HOT construye la vista como módulo compartido, el REPL en proceso re-compila solo lo cambiado, y el estado del host sobrevive a cada swap."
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

> 🌐 [Read in English](../../en/guides/hot-reload.md)

# Hot-reload

Una app BamboUI es un programa normal: llama a `App::run()` y no menciona
la recarga en ninguna línea. Con `BAMBOO_HOT` activo (default ON), el
helper de CMake construye además la vista como módulo compartido y vigila sus
fuentes: guardar un fichero recompila solo lo cambiado, intercambia el módulo
en caliente y la ventana abierta ya pinta la nueva vista. El estado (ver
[Estado](state.md)) no se pierde, porque vive en la ventana y no en el módulo.

## Activarlo: una línea en tu CMake

```cmake
bamboo_hot_enable(my_app
    VIEW_SOURCES main.cpp view.cpp cards/panel.cpp
    VIEW_FUNCTION bamboo_app_view      # opcional; default bamboo_app_view
    PCH_HEADERS <bamboo/bamboo.hpp>)   # opcional; headers pesados precompilados
```

Esto genera, dentro del propio target de la app, todo lo que el core necesita
(rutas, target de build, raíces a vigilar) sin escribir paths a mano, y
construye el módulo de la vista con visibilidad por defecto para que el REPL
en proceso pueda enlazar contra él.

## Cómo viaja un guardado hasta la pantalla

Por fases, cada una medida y visible en el estado de recarga:

1. **Detect** — el vigilante ve el cambio y espera el periodo de silencio
   (`debounce_ms`, 25 ms por defecto vía `BAMBOO_HOT_DEBOUNCE_MS`).
2. **Build** — dos motores posibles (abajo).
3. **Swap** — staging, dlopen y chequeo de contrato ABI: si el módulo nuevo no
   habla el mismo ABI que el core (headers públicos distintos, otro
   compilador), se rechaza en vez de cruzar un layout roto.
4. **Live** — la ventana llama a la nueva vista en el siguiente frame. Si la
   app describe su ventana y su tema con `bamboo_app_window()` /
   `bamboo_app_theme()` (funciones débiles opcionales), el host los relee
   tras el swap: editar el título, el tamaño o un token en main.cpp se aplica
   a la ventana ya abierta, sin reiniciar.

Tiempos por fase: detect, compile, link, build, swap y total, más
generación, unidades y chunks re-parseados. Un reload solo es tan rápido como
su fase más lenta, y la herramienta lo dice por fase, no como un número único.

## Los dos motores

| Motor | Qué hace al guardar | Requiere |
| --- | --- | --- |
| `build` (default) | Corre la build del módulo y lo intercambia con dlopen | Solo el toolchain normal |
| `repl` | Compila dentro del proceso con el intérprete de Clang y reemplaza solo las funciones que cambiaron: un cambio de declaración en una card no paga un link entero | Ficheros de desarrollo de Clang/LLVM (`BAMBOO_CLANG_ROOT`); sin ellos el reload sigue por la vía build, más lento |

Opt-outs: `BAMBOO_HOT=OFF` desactiva el módulo entero (la app corre como
binario plano) y `BAMBOO_HOT_REPL=OFF` apaga solo la vía en proceso. El
precompilado de headers pesados (`PCH_HEADERS`) es lo que más recorta el
coste por guardado en apps con paquetes de iconos generados.

En Windows nativo (MSVC) el vigilante sondea los mtime de archivos en vez de
inotify, y solo está disponible el motor `build`: el REPL con Clang en proceso
es solo Linux. Como MSVC no tiene símbolos débiles, las apps que usan
`bamboo_hot_enable` en Windows deben definir `bamboo_app_window()` y
`bamboo_app_theme()` (como hace `examples/text/main.cpp`); el provider generado
se exporta desde el ejecutable y se resuelve con `GetProcAddress`.

## El contrato con el core

El módulo exporta símbolos por nombre que el core resuelve sin enlazar contra
él: ABI, frame (para comprobar que comparte el mismo core), install de
componentes propios si los trae, build de la vista, y ventana/tema opcionales
(`include/bamboo/core/hot_module.hpp`). Un módulo que enlazara una copia
privada del core construiría nodos en un frame que el host nunca coloca: el
chequeo de frame lo detecta antes de intercambiar.

## Qué sobrevive y qué no

- **Sobrevive:** el estado del host (`State`), los offsets de scroll con
  clave, los ratios de split persistidos y la ventana.
- **No sobrevive:** nada que la vista guardara en statics, globales o captures
  del módulo. Si «se reseteó todo al guardar», el dato vivía en el módulo:
  muévelo a `State`.
- **Rollback:** un guardado a medias o con error de compilación conserva la
  generación anterior viva. El swap nunca deja un hueco.

## Siguientes pasos

- [Setup de desarrollo](../contributing/setup.md) — flag y pruebas del sistema.
- [Arquitectura: sistema de componentes](../architecture/component-system.md) — qué se recarga sin recompilar (manifiestos y clips).
