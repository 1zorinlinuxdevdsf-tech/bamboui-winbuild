---
title: "Reglas de arquitectura"
group: dev
order: 20
summary: "Los invariantes que mantienen BamboUI genérico: el core no nombra componentes, un componente es una carpeta, el estado vive en el host y lo tunable es dato."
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

> 🌐 [Read in English](../../en/contributing/architecture-rules.md)

# Reglas de arquitectura

Estas reglas no son estilo: son lo que hace que el sistema siga siendo
simple tras años de componentes. Cada una se puede verificar con un grep.

## 1. El core es genérico

Si un id o una clave de componente aparece en `src/` o en
`include/bamboo/component/`, está mal puesta: pertenece a la carpeta del
componente. El core conoce manifiestos, props y builders; la lista de
componentes la genera CMake desde las carpetas.

## 2. Un componente es una carpeta, con un entry

`components/<id>/data/api/syntax/logic/ui/` es el contrato completo.
Exactamente un `BAMBOO_COMPONENT_ENTRY` por manifiesto. La cabecera
pública del componente vive en `include/bamboo/components/<id>/` y es la
única superficie por la que otros hablan con él.

## 3. Lo tunable es dato

Animaciones (clips JSON), defaults y bindings (manifiestos) no se escriben en
C++: se editan en ficheros, se validan en configuración y se recargan en
caliente cuando aplica. El único vocabulario cerrado en código es pequeño y
declarado (easings, canales t, tipos de prop, variantes de enums).

## 4. El estado vive en el host

La vista es una función: todo lo que debe sobrevivir a un rebuild o a un swap
de módulo va a `Ui::state()` o al modelo del host. Nada de statics de
módulo fingiendo memoria. Los controles son controlados: reportan el siguiente
valor y la vista lo refleja en el siguiente build.

## 5. Nunca recuperes handles entre frames

`Element` es un id en la arena del frame actual. Guardarlo para el
siguiente frame es un bug con síntomas aleatorios. Se reconstruye el árbol;
el frame se recicla.

## 6. Tema, no hardcode

Los componentes leen tokens de `Theme` (color, radios, espaciado,
sombra). Un hex literal en un componente es un preset forked que nadie
actualizará: si debe ser fijo, que sea un token del tema del ejemplo, no del
componente.

## 7. Nunca descartes en silencio

Patrón del porter y de los clips: un gap o un enlace inválido se nombra en el
informe y cae a un comportamiento seguro (valor final, último bueno), nunca a
un hueco mudo. Si algo no aplica, dilo en el log una vez.

## Siguientes pasos

- [Crear un componente](../components/creating-a-component.md) — el contrato aplicado.
- [Setup de desarrollo](setup.md) — build y tests.
