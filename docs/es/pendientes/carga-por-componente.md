---
title: "Pendiente: carga por componente (dlopen)"
group: pendientes
order: 10
summary: "Escalón 2 de la carga eficiente: separar componentes en módulos cargables bajo demanda. Pendiente hasta medir si el ahorro de RSS justifica el coste."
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

> 🌐 [Read in English](../../en/pendientes/carga-por-componente.md)

# Pendiente: carga por componente (dlopen)

## Estado

**Pendiente. No implementar hasta medir.** Este documento deja el diseño listo para cuando la medición lo justifique.

## Contexto medido

Tras los dos primeros escalones (entry diferido al primer create, manifiesto parseado solo en su primer uso), el arranque de Scrakk Studio native quedó en **146–160 ms** al primer frame, con la fase components en **1,1–3,3 ms** (log de startup, 10 corridas). Es decir: el registro ya no es el cuello; lo siguiente no ahorraría milisegundos de arranque apreciables.

La ganancia restante sería de **RSS**: las páginas de código de componentes nunca creados pueden seguir residentes hoy porque todo vive en una sola `libbamboo.so` y el linker empaqueta código de componentes distintos en las mismas páginas de 4 KB.

## Propuesta (escalón 2)

1. **Partir por packs, no por componente suelto**: un módulo por pack con afinidad de uso (p. ej. editor+code_editor, media: gif/image/effects, chrome: overlay/tooltip/contextmenu). Componentes diminutos (base, text, button) se quedan en el core: separarlos no ahorra nada medible.
2. **Resolución bajo demanda**: la tabla generada mapea cada id a su json, módulo y entry. El primer `create(id)` resuelve el módulo, lo carga (dlopen vía el loader que ya existe en `src/hot/module.cpp`, con su chequeo de hash ABI) y de ahí en adelante se comporta como hoy.
3. **Degradación limpia**: módulo ausente o ABI incompatible → create devuelve elemento inválido y loguea el motivo una vez (mismo contrato que un id no registrado). Nunca crashear por un fichero que falta.
4. **Manifiestos y clips siguen siendo datos del core**: el JSON y los bindings de animación se resuelven sin cargar el módulo; solo el builder vive en el módulo.

## Beneficios esperados

- RSS file-backed de componentes no usados en el primer frame: fuera (el editor es el caso grande: en Scrakk el centro arranca en Welcome y el editor no se crea hasta abrir un fichero).
- La librería principal se achica y su tiempo de carga/relocación baja para todas las apps.
- Menú de coste por app: cada app enlaza solo los packs que usa.

## Costes y riesgos

- **Primer uso con hipo**: la carga del módulo y sus relocaciones ocurren en mitad de un frame (al abrir un modal, un editor…). Hay que medirlo; si se nota, precargar en idle tras el primer frame.
- **Empaquetado**: N ficheros que localizar junto a la librería (rutas de búsqueda, instalación, RPATH) y versionado ABI entre módulo y core (el hash de hot-reload ya resuelve el chequeo).
- **Interacción con hot-reload**: los módulos de componentes y los módulos de app recargables comparten infraestructura; hay que definir precedencia y descarga.
- **Dependencias cruzadas**: p. ej. el editor arrastra tree-sitter; el pack debe declararlo y fallar degradado si falta.

## Alternativa intermedia (sin dlopen)

Ordenar el enlace por componente con `-ffunction-sections` (ya activo): agrupar el código de cada componente en sus propias páginas para que tocar un builder no faulté páginas de otros. Gana parte del RSS sin cambiar el empaquetado. Medir antes de elegir.

## Puerta de decisión

No implementar hasta tener esta medición en Scrakk:

1. Qué componentes se crean antes del primer frame (instrumentar el primer create por id con timestamp — la traza de benchmarks ya da el sitio).
2. Qué páginas file-backed atribuibles a componentes **no** creados están residentes a los 10 s (smaps por fichero de la librería no separa por componente; haría falta comparar contra una build sin el pack sospechoso).
3. Umbral propuesto: si el ahorro estimado es menor de 3 MB de RSS o el hipo de primer uso supera el presupuesto de frame, quedarse con el escalón 1 y cerrar este pendiente.

## Relacionado

- [Sistema de componentes](../architecture/component-system.md) — registro perezoso actual (escalones de entry y parseo diferidos).
- [Crear un componente](../components/creating-a-component.md) — el contrato de carpeta no cambia con dlopen.
