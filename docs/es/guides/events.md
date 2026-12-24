---
title: "Eventos e input"
group: guides
order: 50
summary: "Cómo entra el usuario: clicks, hover, control del cursor por nodo, drag, texto editable, Enter/Escape, atajos del core, foco y portapapeles. Todo se adjunta al Element y escribe antes del siguiente build."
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

> 🌐 [Read in English](../../en/guides/events.md)

# Eventos e input

Los eventos se adjuntan al nodo con métodos fluidos de `Element` y se
disparan en el hilo de UI. La regla que ordena todo lo demás: **un callback
corre antes del siguiente build**, así que dentro de él puedes escribir
estado con seguridad y la vista ya lo verá al reconstruirse.

## Click y hover

```cpp
Element save = ui.components().create("button", ui, Props{}.set("value", "Guardar"));
save.on_click([&ui] { ui.state().set_bool("saved", true); });

// Botón derecho: recibe la posición local del press (x, y).
zone.on_right_click([&ui](float x, float y) {
    ui.state().set_float("menu_x", x);
    ui.state().set_float("menu_y", y);
    ui.state().set_bool("menu_open", true);
});

// Press fuera de este subárbol: cómo se cierra un menú o un popover.
panel.on_click_outside([&ui] {
    ui.state().set_bool("menu_open", false);
    ui.request_repaint();
});

target.on_hover_enter([&ui] { ui.state().set_bool("over", true); });
target.on_hover_leave([&ui] { ui.state().set_bool("over", false); });
```

`on_click_outside` no consume el press: la pulsación sigue llegando a
lo que haya debajo del puntero. Por eso un menú puede cerrarse y abrir otra
cosa con el mismo click.

Para el hover visual no necesitas un callback: los componentes con estilo de
hover (botón, filas de menú) aplican su `hover_style` solos. Los callbacks de
hover-enter/leave son para cuando el hover debe cambiar *estado*.

### Botón central

Sobre cualquier viewport de scroll, el botón central activa autoscroll:
alejar el puntero del ancla sube o baja a velocidad proporcional; otro clic
central, `Esc`, la rueda o perder el foco lo paran. Detalle y límites en
[Scroll](scroll.md#botón-central-autoscroll).

### Semántica de hover: un solo objetivo, el más profundo

No hay hover de ancestro estilo CSS. El hit-test (`hoverable_recursive` en
`src/input/input.cpp`) devuelve **un único nodo**: el hoverable más profundo
bajo el puntero (el que declara `hover_style`, `on_hover_enter/leave` o
motion-on-hover). Consecuencias prácticas:

- El `hover_style` y los callbacks de una **tarjeta no se disparan cuando el
  puntero está sobre una fila hoverable dentro de ella** — solo se dispara la
  fila. La tarjeta sí recibe hover cuando el puntero está sobre su propia
  superficie (fuera de todo descendiente hoverable).
- Un editable bajo el puntero secuestra el objetivo aunque no declare hover
  (para que nada de lo pintado debajo se ilumine a través de un campo).
- El cambio de pintura es **instantáneo**: al entrar, el host fija la mezcla
  al objetivo de una vez (snap en `begin_hover_transition`); no hay
  interpolación temporal del hover en `App::run`.

La única excepción que camina ancestros es el **motion/lift**: la evaluación
de motion-on-hover sube por los padres en ambos sentidos, así que un lift
puesto en un ancestro se activa con el puntero sobre un descendiente, y un
lift en un hijo se activa con el puntero sobre su ancestro. Si necesitas
«hover de fila ilumina la tarjeta», modela la tarjeta entera como objetivo
de lift/motion, no como `hover_style` de ancestro.

## Cursor del puntero

El host elige el cursor según lo que hay bajo el puntero: mano sobre lo
clicable y los enlaces, I-beam sobre texto seleccionable, campos editables y
superficies enfocables, flechas de resize sobre grips y splitters, y la flecha
normal en el resto. Cada nodo puede cambiar esa elección para **todo su
subárbol** (`include/bamboo/ui/cursor.hpp`):

| Llamada | Efecto |
| --- | --- |
| `cursor(Cursor::Hand)` | Fuerza una forma. Gana el ancestro más cercano que fuerza una. `Cursor::Auto` devuelve la elección al host. |
| `disable_cursor(Cursor::IBeam)` | Prohíbe una forma: donde el host la pondría, se ve la flecha. |
| `disable_cursors({Cursor::IBeam, Cursor::Hand})` | Prohíbe varias a la vez (`CursorSet`). |
| `disable_all_cursors()` | Prohíbe todas las formas: el puntero se oculta sobre el subárbol. |

Formas: `Arrow`, `Hand`, `IBeam`, `ResizeH`, `ResizeV`, `ResizeNWSE`,
`ResizeNESW`, `Crosshair` y `Hidden` (oculta el puntero).

Reglas de resolución (`input::resolve_cursor`, sobre el nodo más profundo
bajo el puntero):

1. El ancestro más cercano con forma forzada reemplaza la elección del host.
2. Las formas prohibidas se **acumulan** hacia abajo: lo que prohíbe un
   ancestro vale para todos sus descendientes, y también se aplica a una
   forma forzada.
3. Una forma prohibida cae a la flecha; si la flecha también está prohibida,
   el puntero se oculta.

```cpp
// Un párrafo que no muestra el I-beam (y no deja seleccionar).
Element note = text("Solo lectura").text_selectable(false).disable_cursor(Cursor::IBeam);

// Una tarjeta clicable entera con mano, aunque tenga texto dentro.
card.cursor(Cursor::Hand);

// Un lienzo propio que dibuja su cursor: ocultar el del sistema.
canvas.disable_all_cursors();   // o canvas.cursor(Cursor::Hidden)

// Una barra lateral sin manos ni I-beams, solo la flecha.
sidebar.disable_cursors({Cursor::Hand, Cursor::IBeam});
```

`text_selectable(false)` sigue controlando la **selección**; el cursor es
independiente. Los bordes de resize de una ventana sin titlebar nativo y el
selector de devtools conservan su cursor: son del host, no del árbol.

## Modificadores en gestos de puntero

`Ui::held_modifiers()` devuelve el bitmask `KeyMod` de los modificadores
mantenidos en este momento (Shift/Control/Alt/Super). Sirve para gestos que no
son teclas: un `Ctrl+clic` en una lista o un arrastre aditivo. El mapa de
modificadores a acciones sigue siendo del host (por ejemplo el sistema de
keybindings de la app), no del componente:

```cpp
ui.add_global_key_handler([&ui](const GlobalKeyEvent&) { /* atajos */ });

// Dentro de on_click / on_pointer_*:
const int held = ui.held_modifiers();
const bool additive = (held & int(KeyMod::Control)) != 0;
```

En una superficie `focusable()`, un press sobre un ancestro con
`on_pointer_down` se observa sin capturar el clic; solo el nodo focusable que
es a su vez la superficie más profunda captura el puntero hasta el release.
Eso permite distinguir «clic en una fila» de «arrastre en el área vacía»
teniendo ambos handlers en el mismo árbol.
## Arrastrar un control

`on_drag` entrega una coordenada normalizada (0..1) sobre el nodo; es
lo que usa un slider. `on_drag_xy` entrega (x, y) en 2D para superficies
como el cuadrado del selector de color. El press inicial también llega por
esta vía, así que un pad 2D puede saltar al punto pulsado.

```cpp
pad.on_drag_xy([&ui](float nx, float ny) {
    ui.state().set_float("pad_x", nx);
    ui.state().set_float("pad_y", ny);
});
```

Arrastrar *items entre contenedores* (no un valor continuo) es otro sistema:
ver [Arrastrar y soltar](drag-and-drop.md).

## Enlaces en texto

Un `TextRun` con `link = true` se vuelve una caja de hit tras el layout
(`LinkRegion`, con el nodo dueño). El clic se resuelve de dentro hacia fuera:

1. `Element::on_link` del nodo de texto más cercano que tenga uno.
2. Sus ancestros, hasta la raíz.
3. Si nadie lo consume, `platform::open_url(href)`.

```cpp
doc.on_link([](std::string_view href) {
    if (href.starts_with("wiki:")) { open_note(href.substr(5)); return true; }
    return false;   // el resto lo abre el sistema
});
```

El componente [markdown](../components/markdown.md) lo usa para sus enlaces
wiki, tags, anclas y footnotes.

## Texto editable

Un nodo editable (`editable()`, o los componentes `input` /
`multilineinput` / `code_editor`) mantiene su buffer en el host.
Tres callbacks cubren casi todo:

```cpp
Element field = ui.components().create(
    "input", ui, Props{}.set("name", "search").set("placeholder", "Buscar…"));
field.on_text_change([&ui](const std::string& value) {
    ui.state().set_string("search", value);   // filtrar con el valor fresco
});
field.on_enter([&ui] { submit(ui); });        // Enter consume, no inserta salto
field.on_escape([&ui] { ui.state().set_string("search", ""); });
```

- `on_text_change` recibe el buffer UTF-8 completo ya actualizado. Si el
  campo es un componente compuesto (`input`, `multilineinput`), el evento
  sube desde el nodo editable interno hasta el `Element` que devuelve el
  builder, así que adjuntarlo a ese `Element` funciona igual.
- `on_enter` corre cuando Enter se pulsa con foco en este nodo o en un
  descendiente suyo (el editor de un campo, por ejemplo).
- `on_escape` corre con Escape y foco aquí: el host lo ofrece al nodo
  antes de cerrar nada.

## Atajos de edición

El core maneja cuatro atajos (`Shortcut` en
`include/bamboo/core/shortcuts.hpp`): seleccionar todo, copiar, cortar y
pegar. Se pueden desactivar en dos capas, y ambas deben permitirlo:

```cpp
shortcuts::set_enabled(Shortcut::Paste, false);       // global, toda la app
field.disable_shortcut(Shortcut::SelectAll);          // solo este nodo
field.shortcuts_enabled(false);                       // los cuatro, en este nodo
```

Los componentes de campo exponen la misma política como props
(`enable_select_all`, `enable_copy`, `enable_cut`,
`enable_paste`).

Para atajos de **aplicación** (Ctrl+S, abrir una paleta, toggles de layout) el
core expone un hook global de teclado en fase de captura:
[Atajos globales](global-shortcuts.md).

## Foco, selección y portapapeles vía Ui

`Ui` (`include/bamboo/core/app.hpp`) es también la puerta a las
acciones de texto del host, las mismas que disparan los atajos:

```cpp
ui.focus_edit("composer_key");       // enfoca el editable con esa clave
ui.request_focus("editor_key");      // enfoca una superficie focusable (Element::focusable)
bool foc = ui.surface_focused("editor_key"); // ¿tiene el foco esa superficie?
std::string clip = ui.get_clipboard_text();  // texto actual del portapapeles (fuente de paste)
auto picked = ui.pick_file("Imagen", "*.png"); // diálogo nativo; nullopt = cancelado/sin toolkit
std::string sel = ui.selected_text(); // selección del editable activo (o vacío)
bool can_cut = ui.can_cut_text();    // habilita filas de menú contextual
bool caret = ui.caret_visible();     // fase del caret (para caret propio)
ui.cut_text(); ui.copy_text(); ui.paste_text();
ui.set_clipboard_text(ruta);         // texto arbitrario al portapapeles del sistema
```

`ui.caret_visible()` cambia cada 500 ms mientras un editable o una superficie
enfocable tiene el foco. Los componentes que dibujan su propio cursor usan
ese valor; no necesitan un timer propio.

Las superficies enfocables (`Element::focusable()` + `on_key`/`on_char`/`on_pointer_*`, ver la referencia de `Element`) reciben teclado antes que los campos del host; `request_focus`/`surface_focused` son su puerta desde `Ui`.

Un menú contextual de editor se construye con estas tres preguntas
`can_cut/copy/paste` para habilitar sus filas, y cada fila llama a la
acción homónima: menú y teclado nunca divergen.

## Entrada IME durante el teclado

`App::run` arranca el `bamboo::ime::ImeService` (`Ui::ime()` lo expone);
la configuración sale de `BAMBOO_IME_CONFIG`/`BAMBOO_IME*` (ver
[Entrada IME](input-ime.md) y [Variables de entorno](../reference/environment-variables.md)).
Cuando un campo editable o una superficie enfocable con `ime_enabled` tiene
el foco:

- Las teclas pasan primero por `ImeService::process_key_event`, **antes** de
  los hooks globales de teclado, de las superficies y del editor. Si el
  backend IME consume la tecla, se descarta el carácter crudo de GLFW y no se
  disparan atajos.
- Durante una composición (`composing()`), `Escape` cancela y se consume sin
  quitar el foco; un carácter imprimible que el motor no maneje se descarta;
  `Backspace`/flechas/`Home`/`End`/`Enter`/`Tab` que el motor no consuma
  cancelan la composición y siguen su camino normal al editor.
- Al confirmar (`CommitText`), el texto entra por el callback del campo o de
  la superficie (`on_ime_commit`), no por `glfwSetCharCallback`.
- Al cambiar de campo, hacer blur, cerrar/abrir foco de ventana o cancelar,
  el servicio hace `Reset`/`FocusOut`, limpia el preedit y actualiza
  `set_surrounding_text`/`set_cursor_rect`.

Los componentes editables exponen `ime_enabled` (prop booleano y
`Element::ime_enabled(bool)`); `false` deja el camino normal intacto. Las
superficies personalizadas usan `on_ime_commit`, `on_ime_delete_surrounding`,
`on_ime_reset`, `on_ime_cursor_rect`, `on_ime_surrounding_text` y
`Element::ime_preedit()`/`clear_ime_preedit()` (ver
[API de Element](../reference/element-api.md)). Los callbacks de app son
`ui.ime()->set_on_event/set_on_commit/set_on_preedit/set_on_candidates` y la
consulta de estado `composing()`, `preedit()`, `preedit_for()`, `candidates()`.

## Temporizadores

`Ui::schedule_after(seconds, callback)` ejecuta un callback en el hilo
de UI tras unos segundos y devuelve un id cancelable con
`cancel_scheduled(id)`. Es el mecanismo tras el retardo de un tooltip
(`delay` por defecto 0.4 s) y sirve para cualquier «muestra esto un
rato» sin montar tu propio bucle.

## Pedir un repaint

`ui.request_repaint()` marca la ventana para el siguiente frame. Lo
necesitas cuando cambias algo que el host no ve por sí solo (un hover, un
valor que solo existe en tu modelo); si escribes en `State`, el repaint
ya viene incluido.

## Tipos crudos del core

Para hosts embebidos que conducen su propio input, el core expone
`PointerEvent` / `KeyEvent`
(`include/bamboo/core/events.hpp`): acción y botón de puntero con
posición y desplazamiento, modificadores, y tecla con codepoint. Y un método
de utilidad para hosts sin ventana:

```cpp
// En modo offscreen (ver Embebido) estos tres alimentan el gesto:
embedded->set_pointer(x, y);
embedded->set_mouse_down(true);
embedded->set_wheel(delta);
```

## Siguientes pasos

- [Scroll](scroll.md) — el gesto continuo que no paga layout.
- [Arrastrar y soltar](drag-and-drop.md) — mover items, no valores.
