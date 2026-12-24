---
title: "Sistema de componentes"
group: architecture
order: 40
summary: "Cómo nace un componente: descubrimiento por carpetas en CMake, tabla generada con manifiesto embebido, entry C por componente y un registro genérico que aplica defaults sin conocer ningún id."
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

> 🌐 [Read in English](../../en/architecture/component-system.md)

# Sistema de componentes

El sistema de componentes es la pieza que ordena el resto del árbol. Su
premisa: **el core no sabe que existen componentes concretos**. Conoce
manifiestos (datos), una bolsa de props sin significado y un builder générico
por id. Todo lo demás — ids, nombres, props, animaciones — vive en carpetas.

## Descubrimiento en tiempo de configuración

`cmake/BambooComponents.cmake` (función `bamboo_scan_components`) es
la única puerta de entrada:

1. Busca `components/*/data/component.json` (con CONFIGURE_DEPENDS, así
   que editar un manifiesto regenera la tabla al reconfigurar).
2. Valida por componente: existen `data/ api/ syntax/ logic/ ui/`, el id
   casa con el patrón [a-z][a-z0-9_]* y con el nombre de la carpeta, y el entry
   (si viene) coincide con el id. Cualquier fallo aborta la configuración
   nombrando al componente.
3. Recopila los .cpp de api/, syntax/, logic/ y ui/ como fuentes del
   componente.
4. Genera la tabla de registro en el build: por cada componente, el manifiesto
   embebido literal como string crudo más la declaración de su entry C.

Las animaciones siguen el mismo patrón en
`cmake/BambooAnims.cmake`: valida id y schema de cada clip, rechaza
ids duplicados y embebe la tabla de clips.

## Registro en tiempo de ejecución

`load_components()` (la función que genera la tabla) instala cada
componente en el `ComponentRegistry` de la ventana:

```cpp
registry.install(R"BAMBOO_text({...manifiesto...})BAMBOO_text",
                 &bamboo_component_entry_text);
```

Cada entry C (exportado por el macro `BAMBOO_COMPONENT_ENTRY` en la
carpeta del componente) llama a `register_builder(id, fn)` — pero solo
cuando el componente se crea por primera vez, y el manifiesto tampoco
se parsea hasta su primer uso: `install` guarda solo id + JSON + entry.
Un componente que la app nunca toca no paga ni el parseo ni el registro.
Tras el primer frame presentado, el host parsea el resto de manifiestos
en idle (`preload_parsed()`, programado por `App::run` y por Embedded tras
su primer render): el análisis de qué hay disponible se paga con la app ya
cargada, no en el arranque — y los builders siguen sin ejecutarse hasta su
primer uso.
Las consultas por manifiesto (`has`, `manifest`, `defaults`, bindings de
animación) disparan el parseo de ese manifiesto (no el entry). A partir de
ahí, crear es siempre lo mismo:

```cpp
Element create(id, ui, props):
    merge defaults del manifiesto; avisa de required ausentes
    props del llamante ganan sobre los defaults
    builder(ui, propsResultantes)
```

El registro expone además los bindings de animación por rol
(`animation(id, rol)`) y los defaults como bolsa de props para
introspección. Nunca incluye una cabecera de componente ni nombra un id.

## Recarga sin recompilar: manifiestos y clips

Lo que es dato se recarga en caliente con la ventana abierta:

- **Manifiestos**: el vigilante de `src/component/watch.cpp` relee el
  component.json cuando cambia; una edición válida reemplaza el manifiesto
  conservando el builder (defaults y bindings nuevos en el siguiente build),
  y una edición rota o con id distinto conserva la última buena y avisa.
  Añadir o quitar un componente no es dato: sigue pidiendo rebuild, porque
  hace falta su código compilado y su fila en la tabla.
- **Clips**: `Anim::poll_assets()` reescanea las raíces de animación cada
  1 s como máximo (su intervalo de poll) y reconstruye transaccionalmente (ver la
  [guía de animaciones](../guides/animations.md)).

El código, en cambio, se recarga por el sistema de hot-reload de módulos
(ver [Hot-reload](../guides/hot-reload.md)): el contrato de símbolos que el
core resuelve en el módulo recargable incluye la instalación de componentes
propios cuando un módulo trae los suyos.

## Por qué todo esto importa al diseñar

- **Añadir un componente = crear una carpeta.** Sin tocar CMakeLists, App ni
  ninguna cabecera del core. El coste de una pieza nueva es su carpeta y su
  página de doc.
- **El registrador es la API estable.** Los hosts hablan manifiesto y props;
  la API tipada de cada componente es conveniencia C++ sobre el mismo builder.
- **Los defaults son visibles.** El manifiesto es la única fuente de defaults:
  esta documentación genera sus tablas desde ahí, así que doc y código no
  pueden divergir en silencio.

## Siguientes pasos

- [Crear un componente](../components/creating-a-component.md) — el contrato paso a paso.
- [Referencia de manifiestos](../reference/manifests.md) — cada campo.
