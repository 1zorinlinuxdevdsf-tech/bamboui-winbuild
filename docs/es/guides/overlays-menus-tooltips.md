---
title: "Overlays, menús y tooltips"
group: guides
order: 80
summary: "Capas por encima del árbol: el scrim modal de overlay, el panel de menú contextual con filas-botón, el select que lo despliega y el tooltip flotante con retardo y Ui::show_overlay."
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

> 🌐 [Read in English](../../en/guides/overlays-menus-tooltips.md)

# Overlays, menús y tooltips

Todo lo que flota comparte una idea: vive en una capa de paint por encima del árbol base (`index`), gana el hit-test contra lo que hay debajo, y su visibilidad es estado del host, no memoria del componente.

## El overlay de ventana: Ui::show_overlay

Para lo que no pertenece al flujo (un tooltip global, un popup anclado a coordenadas), el host ofrece un único overlay activo:

```cpp
ui.show_overlay("tooltip", Props{}.set("value", "Hola"), x, y);
ui.hide_overlay();
```

(x, y) es la esquina superior izquierda en píxeles lógicos de ventana. El overlay se reconstruye con el resto del frame: si lees estado al construirlo, se mantiene fresco sin suscripciones.

## Modal con scrim: el componente overlay

Un modal son dos piezas: un scrim que atenúa la ventana y un panel centrado encima. El componente `overlay` construye ambas y las deja como capas distintas (scrim en 1000, panel en 1001 si lo sacas de él):

```cpp
Element root = div().flex_col().size_full();
root.child(page);

if (overlay::open(ui, "confirm_demo")) {
    overlay::OverlayProps scrim;
    scrim.opacity = 0.62f;
    scrim.padding = 32.0f;
    scrim.state_key = "confirm_demo";
    Element modal = overlay::build(scrim);

    Element panel = ui.components().create("containers", ui,
        Props{}.set("width", 420.0).set("padding", 22.0)
               .set("background", "#131313").set("radius", 16.0)
               .set("scroll", false));
    panel.child(titulo).child(texto).child(acciones);

    overlay::dismiss_on_outside(panel, ui, "confirm_demo");
    modal.child(panel);
    root.child(modal);
}
return root;
```

Tres detalles que hacen que funcione:

1. **El scrim va en la raíz.** Un scrim solo es tan grande como la caja que lo posee: dentro de una card atenuaría la card. El ejemplo lo añade como hermano de la superficie raíz de la ventana.
2. **La atenuación no es opacity del panel.** `OverlayProps::opacity` multiplica solo el fondo; el panel interior queda totalmente opaco.
3. **Cerrar desde fuera sin tragar el click.** `dismiss_on_outside` cierra si el press cae fuera del panel (scrim incluido) y no cierra si cae en blanco del propio panel. Los botones hacen `overlay::hide(ui, key)` escribiendo la misma clave de `State` que `open()` lee.

Los helpers `overlay::show/hide/toggle/set_open` escriben esa única bool en el host; por eso el modal sobrevive a un hot-reload con la ventana abierta.

## Menú contextual

`menu::build(ContextMenuProps)` construye el panel; cada fila es un botón real, así que admite SVG en cualquier posición, separadores y filas de peligro:

```cpp
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>

menu::ContextMenuProps panel;
panel.width = 196.0f;
panel.radius = 7.0f;
panel.item_height = 30.0f;

menu::MenuItem nuevo;
nuevo.label = "Nuevo archivo";
nuevo.value = "new";
nuevo.icon = icons::read_svg(icons::proicons::folder.path);
nuevo.on_select = [&ui] { ui.state().set_string("last", "new"); ui.state().set_bool("open", false); };
panel.items.push_back(nuevo);

menu::MenuItem favorito;
favorito.label = "Favorito";
favorito.icon_position = "end";
panel.items.push_back(favorito);

menu::MenuItem sep; sep.separator = true; panel.items.push_back(sep);

menu::MenuItem borrar;
borrar.label = "Eliminar"; borrar.danger = true; borrar.enabled = false;
panel.items.push_back(borrar);

Element menu = menu::build(panel);
menu.absolute().left(x).top(y).index(kOverlayIndex);
menu.on_click_outside([&ui] { ui.state().set_bool("open", false); });
zone.child(menu);
```

El hit-test desciende hacia hijos en flujo cuando un descendiente absoluto (el panel del menú) cubre el punto, aunque el contenedor intermedio no lo contenga: un menú que cuelga por debajo de una fila baja sigue recibiendo hover y clicks en toda su superficie. Los bounds por subárbol del índice de entrada incluyen los rects de los descendientes absolutos con ese propósito.

El patrón de apertura es el de la card de menú del ejemplo: la zona escucha `on_right_click`, guarda la posición local y la bool de apertura en estado, y el panel se coloca absoluto recortado para no salirse de la zona. La chrome del panel (borde, radios por esquina, sombra) y la de las filas (altura, padding, hover) se configuran en el mismo struct.

## Select: el mismo menú tras un botón

`select::build(ui, SelectProps)` es un botón que despliega ese mismo panel bajo sí mismo. La bandera de apertura vive en el host bajo la clave name.open, así que sobrevive a rebuilds sin que lleves un bool a mano, y `select::close(ui, props)` la cierra desde cualquier sitio (un atajo global, p. ej.).

```cpp
select::SelectProps picker;
picker.name = "preset";
picker.value = ui.state().get_string("preset", "home");
picker.placeholder = "Elige un preset";
picker.width = 236.0f;
picker.chevron = icons::read_svg(icons::proicons::chevron_down.path);
picker.menu.width = 236.0f;
picker.on_change = [&ui](std::string v) { ui.state().set_string("preset", v); };
card.child(select::build(ui, picker));
```

Aviso de la API: construido desde el registro (solo Props), un select abre un panel vacío, porque las opciones son datos C++ tipados (menu.items), no props del manifiesto. El select útil se construye con la API tipada y un `Ui`.

## Tooltip

```cpp
tooltip::attach(ui, button, tip, 0.0f, 8.0f);
tooltip::show(ui, tip, x, y);
tooltip::hide(ui);
```

El tooltip respeta su `delay` (0.4 s por defecto) antes de aparecer: pasar de largo no deja un parpadeo. `attach` espera un `Ui` porque usa el overlay de ventana y el temporizador del host.

## Límites

- Un solo overlay de ventana a la vez (`show_overlay`): un segundo reemplaza al primero. Los menús anclados al árbol no tienen esa limitación porque son nodos con índice alto.
- El panel de un select abierto desde el registro sale vacío por diseño (ver arriba).

## Siguientes pasos

- [Arrastrar y soltar](drag-and-drop.md) — otra capa flotante, la del gesto.
- Páginas: [overlay](../components/overlay.md) · [contextmenu](../components/contextmenu.md) · [select](../components/select.md) · [tooltip](../components/tooltip.md)
