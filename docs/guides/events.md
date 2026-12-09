---
title: "Eventos e input"
group: guides
order: 50
summary: "Cómo entra el usuario: clicks, hover, drag, texto editable, Enter/Escape, atajos del core, foco y portapapeles. Todo se adjunta al Element y escribe antes del siguiente build."
---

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

- `on_text_change` recibe el buffer UTF-8 completo ya actualizado.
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
ui.cut_text(); ui.copy_text(); ui.paste_text();
ui.set_clipboard_text(ruta);         // texto arbitrario al portapapeles del sistema
```

Las superficies enfocables (`Element::focusable()` + `on_key`/`on_char`/`on_pointer_*`, ver la referencia de `Element`) reciben teclado antes que los campos del host; `request_focus`/`surface_focused` son su puerta desde `Ui`.

Un menú contextual de editor se construye con estas tres preguntas
`can_cut/copy/paste` para habilitar sus filas, y cada fila llama a la
acción homónima: menú y teclado nunca divergen.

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
