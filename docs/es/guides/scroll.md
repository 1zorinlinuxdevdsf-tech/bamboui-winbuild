---
title: "Scroll"
group: guides
order: 60
summary: "Viewports con scroll suave que nunca paga layout: ScrollOptions, el componente scroll, base/containers con scroll, barras cápsula, auto_bottom y listas virtualizadas."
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

> 🌐 [Read in English](../../en/guides/scroll.md)

# Scroll

El scroll en BamboUI desplaza rects ya colocados: un gesto de rueda anima el
offset hacia su objetivo sin volver a medir ni a colocar nada
(`layout::step_scroll`). Por eso una lista larga puede hacer rueda a
60 fps aunque su contenido sea enorme: mover no es reconstruir.

## La opción única: ScrollOptions

Todo el comportamiento vive en `ScrollOptions`
(`include/bamboo/ui/scroll.hpp`):

| Campo | Default | Qué hace |
| --- | --- | --- |
| `enabled` | false en el struct; true vía componentes | Activa el viewport |
| `mode` | Auto | Auto (solo si desborda), Always, Hover o Hidden (rueda sin barra) |
| `mode_x` | Inherit | Override del modo de la barra horizontal (`Inherit` usa el mismo `mode` que la vertical). En registro se pasa como `scrollbar_x` |
| `side` | Right | Lado de la barra vertical (Left/Right) |
| `axis` | Vertical | Vertical, Horizontal o Both |
| `width` / `hover_width` | 4 / 8 | Barra cápsula fina que engorda al hover |
| `inset` / `radius` / `min_thumb` | 2 / cápsula / 20 | Separación, radio (-1 = cápsula completa) y tamaño mínimo del thumb |
| `reserve_space` | true | Reserva canal para la barra (el contenido nunca pasa por debajo) salvo overlay intencionado |
| `auto_bottom` | false | Pega el viewport al fondo al crecer (consolas/logs) |
| `reveal` | Inherit | Visible siempre o solo con el puntero sobre el contenedor |

El reveal global de la app se fija con
`scroll::set_reveal_on_container_hover_default(bool)`; un nodo concreto
lo sobrescribe con `scroll_reveal()` o `scroll_reveal_on_hover(bool)`.

## Tres maneras de obtener un viewport

```cpp
// 1. Un div cualquiera con el comportamiento puesto a mano.
Element panel = div().flex_col().scroll_enabled(true).scroll_key("panel");
panel.scroll_options(ScrollOptions{.enabled = true, .mode = ScrollbarMode::Auto});

// 2. El componente scroll: viewport fijo con tamaño propio.
Element list = ui.components().create("scroll", ui,
    Props{}.set("width", 220.0).set("height", 82.0)
           .set("scrollbar_side", "left").set("scrollbar_width", 3.0));

// 3. Superficies que ya scrollean: base y containers lo traen activo.
Element root = ui.components().create("base", ui, Props{}.set("padding", 32.0));
```

Los props planos del manifiesto (`scrollbar`, `scrollbar_side`,
`scrollbar_width`, `scroll_key`…) son la misma opción sin el prefijo
de struct: los tres componentes (`base`, `containers`, `scroll`)
comparten el parser `scroll::from_props()`.

## Eje horizontal y ambos ejes

`scroll_axis: "horizontal"` añade la barra inferior en contenedores de
columna, donde el eje cruzado es el ancho; `"both"` sirve las dos barras.
El prop `scroll_horizontal: true` es el atajo booleano para lo primero.

`scrollbar_x` (o `ScrollProps::mode_x`) permite un modo distinto para la
barra horizontal. El componente `input` lo usa para su comportamiento por
defecto: scroll horizontal automático siguiendo el caret con
`scrollbar_x: "hidden"`, y barra vertical real (`"auto"`) cuando el
contenido supera el alto del campo.

## auto_bottom: logs que siguen solos

`auto_bottom: true` pega el viewport al fondo cuando el contenido crece.
Es el comportamiento de una consola: líneas nuevas abajo sin que nadie haga
scroll. Apágalo si tu log debe respetar que el usuario esté leyendo arriba.

## Botón central: autoscroll

Cualquier viewport que cree el layout —el de `scroll` o `base`, una lista, una
card, el editor o un documento markdown— admite autoscroll con el **botón
central** del ratón:

1. Un clic central sobre el viewport lo activa y fija el **ancla** en el
   puntero.
2. Alejarse hacia abajo o arriba desplaza en esa dirección. La distancia fija
   la velocidad (hasta 6000 px/s), así que cuanto más lejos, más rápido.
3. Otro clic central, un clic izquierdo o derecho, la rueda o `Esc` lo
   detienen. Perder el foco de la ventana también.

Mientras está activo, el puntero usa el cursor **vertical de resize del tema
real del sistema** (`GLFW_VRESIZE_CURSOR`), no un icono dibujado por la app. El
movimiento reutiliza el mismo bucle suave que la rueda: no hay rebuild ni
layout por frame, salvo que el viewport sea `virtualized`, que remonta su
ventana como con cualquier otro scroll.

Es comportamiento del host, no una prop: cualquier `scroll_enabled(true)` del
árbol lo hereda sin tocar el componente.

## Listas largas: virtualizar

Desplazar es barato; construir diez mil nodos, no. Para eso está el modo
virtualizado: el host marca el viewport y la vista pinta solo la ventana
visible, consultando el offset actual con `ui.scroll_offset(key)`.

```cpp
Element feed = div().flex_col().scroll_enabled(true).scroll_key("feed")
                    .virtualized(true).virtual_row_height(28.0f);
const float off = ui.scroll_offset("feed"); // px de contenido ya desplazados
```

Con `virtualized` activo la rueda tampoco reconstruye por evento: el gesto
sigue desplazando rects y el host reconstruye la ventana solo cuando el
offset **actual** del viewport sale del span de filas ya construido
(`virtual_row_height * virtual_overscan_rows`). Los eventos de rueda no
deben marcar el árbol sucio ni adelantar ese rebuild comparando contra el
target lejano; la ventana se refresca cuando el offset real cruza el borde,
no en cada notch. `virtual_overscan_rows` debe coincidir con las filas de
overscan que la vista construye a cada lado: el editor usa 24, el explorer
de Scrakk usa 12.

Durante un glide el rebuild de esa ventana ocurre dentro del intervalo del
frame: la rama de scroll hace el build/layout y deja que el mismo frame
programado pinte la nueva ventana, sin presentar un frame extra entre dos
pasos. El reloj del glide (`m_scroll_next_time`) avanza a cadencia de
pantalla y no se reinicia por callbacks; solo un retraso real (>1.6
intervalos) ajusta `dt`. Así se evitan los frames dobles de 2–8 ms y los
saltos de pacing que aparecían cuando una ventana virtualizada se
reconstruía entre pasos.

Mientras un deslizamiento está activo, el host aplaza las reconstrucciones
pendientes (por ejemplo repaints de streaming o animaciones) hasta que el
scroll se asienta; solo una ventana virtualizada que sale de su rango fuerza
un rebuild durante el glide. Así una app que pide repaint cada frame no
puede dejar la rueda sin respuesta. Para diagnosticar esto están
`BAMBOO_SCROLL_TRACE` (wheel/smooth/frame draw) y `BAMBOO_REBUILD_TRACE`
(tiempos de build/layout y si el rebuild fue durante scroll).

## Límites

- La barra solo aparece si el contenido desborda de verdad (modo Auto): un
  viewport que cabe no muestra canal vacío, aunque `reserve_space` esté en true.
- El offset persistido por `scroll_key` sobrevive a rebuilds; sin clave,
  el host deriva una ruta estructural, que puede cambiar si reordenas el árbol.

## Siguientes pasos

- [Sombras](shadows.md) — elevar el panel que scrollea.
- Página del componente: [scroll](../components/scroll.md).
