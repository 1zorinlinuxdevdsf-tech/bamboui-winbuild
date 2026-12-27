---
title: "Terminal (terminal)"
group: components
order: 41
summary: "Terminal real: PTY POSIX / ConPTY + libvterm 0.3.3 + grilla de celdas pintada con el text renderer normal en modo celdas. API, props, teclado, mouse, scrollback, selección y límites."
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

> 🌐 [Read in English](../../en/components/terminal.md)

# Terminal — `terminal`

Una terminal de verdad dentro de BamboUI: un proceso interactivo sobre un
**PTY POSIX** (o **ConPTY** en Windows 10 1809+), sus secuencias VT parseadas
por **libvterm 0.3.3** (la copia
MIT que también vendoriza InnertaEngine) y una **grilla de celdas** pintada por
el **mismo text renderer** del resto de la UI. No hay un renderer de terminal
paralelo: el core aprendió un modo celdas y el componente sólo aporta la
grilla, los fondos, el cursor y la geometría de box-drawing.

- Manifiesto: `components/terminal/data/component.json` (id `terminal`)
- API tipada: `include/bamboo/components/terminal/TerminalApi.hpp`
- Sesión del host: `include/bamboo/components/terminal/TerminalSession.hpp`
- Por registro: `create("terminal", ui, props)`

## Uso mínimo

```cpp
#include <bamboo/components/terminal/TerminalApi.hpp>

terminal::Props props;
props.name = "build_shell";   // identidad de la sesión (sobrevive rebuilds)
props.cwd = project_root;
props.font_size = 12.0f;
props.line_height = 1.25f;
props.padding = 8.0f;

Element term = terminal::build(ui, props);
```

La vista ocupa la caja que le da el layout y deriva `cols`/`rows` de su tamaño
real en el primer frame (el `on_layout` del core entrega el rect final). El
PTY recibe `TIOCSWINSZ` en POSIX y `ResizePseudoConsole` en Windows, así que
`vim`, `htop` y `less` ven el tamaño correcto en ambas plataformas.

## Props del manifiesto

| Prop | Tipo | Default | Qué hace |
| --- | --- | --- | --- |
| `name` | string | `"terminal"` | Identidad de la sesión/registro |
| `shell` | string | `""` | Vacío = `$SHELL` o `/bin/bash` |
| `command` | string | `""` | Se ejecuta como `shell -c command` |
| `cwd` | string | `""` | Directorio inicial (vacío = `$HOME`) |
| `font_family` | string | `"monospace"` | Obel Mono embebida por defecto |
| `font_size` | number | `13` | Tamaño del glifo y base de la celda |
| `line_height` | number | `1.3` | Alto de fila = `font_size * line_height` |
| `padding` | number | `0` | Margen interno de la vista |
| `radius` | number | `0` | Radio de las esquinas de la superficie del terminal, en px lógicos |
| `radius_tl` / `radius_tr` / `radius_br` / `radius_bl` | number | `-1` | Override por esquina; negativo hereda `radius`, `0` deja esa esquina cuadrada |
| `cols` / `rows` | number | `0` | `0` = automático desde el área layoutada |
| `scrollback` | number | `2000` | Líneas de historial |
| `cursor` | string | `"block"` | `block`, `bar` o `underline` |
| `copy_on_select` | boolean | `false` | Copia al soltar el arrastre |
| `mouse` | boolean | `true` | Reenvía mouse si la app lo pide |
| `keyboard` | boolean | `true` | Teclas, commit IME y atajos de pegado llegan al PTY |
| `pointer` | boolean | `true` | Interruptor maestro de puntero; `false` hace el terminal transparente al hit-test |
| `clicks` | boolean | `true` | Reporte de botones izquierdo/derecho/central/extra al CLI |
| `motion` | boolean | `true` | Movimiento del puntero se reporta al CLI si `mouse` está activo |
| `scroll` | boolean | `true` | Rueda reenviada al CLI y scrollback local |
| `selection` | boolean | `true` | Selección de texto arrastrando con el botón izquierdo (funciona aun con `clicks = false`) |
| `ime_enabled` | boolean | `true` | Acepta composición/commit del IME del host |

### Política de interacción

Todos los interruptores de interacción valen `true` por defecto, así que el
terminal se comporta normal. Cada categoría es independiente:

```cpp
terminal::Props output;
output.scroll = false;        // solo se desactiva la rueda; clicks/selección/teclas siguen

terminal::Props inert;
inert.keyboard = false;       // sin teclas/IME/pegado
inert.pointer = true;         // mantiene hit-test (p. ej. para permitir selección)
inert.clicks = false;         // sin press/release ni botones de mouse al CLI
inert.motion = false;         // sin reportes de movimiento
inert.scroll = false;
inert.selection = false;

terminal::Props click_through;
click_through.pointer = false; // sin clicks, rueda, hover, cursor ni captura de scroll
```

`pointer = false` marca la vista como transparente al hit-test, así los eventos
de puntero pasan al padre o a los widgets de abajo. Con `pointer = true`, el
terminal replica las reglas de interacción del terminal de InnertaEngine: los
botones usan numeración xterm 1-based (izquierdo/central/derecho y extra 8..11)
con modificadores shift/alt/ctrl; press y release se ofrecen a libvterm si el
CLI activó mouse tracking, mientras el press izquierdo igual ancla la selección
local; el clic central pega la selección y el derecho la limpia; los deltas de
rueda se acumulan para emitir un press de rueda xterm por muesca (botón 4/5,
nunca release), reenviado solo si la app trackea el mouse; si no, el scrollback
local mueve tres líneas por muesca (omitido en pantalla alternativa).

La paleta ANSI16, el fg/bg, el cursor y el tinte de selección salen del tema
con `Palette::from_theme(ui.theme())`. Un host puede pasar su propia
`terminal::Palette` y `palette_from_theme = false`. Los callbacks
(`on_title`, `on_bell`, `on_exit`) van por la API tipada, no por el manifiesto.

## Qué añadió al core (y por qué)

| Pieza | Dónde | Para qué |
| --- | --- | --- |
| `Style::cell_width` + `Element::cell_grid(w)` + `TextProps::cell_width` | `include/bamboo/ui/style.hpp`, `element.hpp`, `components/text/TextTypes.hpp` | Layout de celdas: cada cluster cae en `columna * w`, anchos 1/2, sin ligaduras ni kerning. Sigue devolviendo `txt::Layout`, así que el renderer de siempre pinta los glifos. |
| `TextRun::background` + `background_radius` | `include/bamboo/ui/text_run.hpp` | Fondo rectangular por run (celda de terminal). El chip existente es redondeado y de altura de línea; no servía. |
| `Element::on_layout(fn(Rect))` | `core/frame.hpp`, `layout.cpp` | El terminal deriva `cols`/`rows` de la caja final, no de una suposición. |
| `Element::on_wheel(fn(dx, dy))` | `core/frame.hpp`, `core/app.cpp` | La rueda llega cruda: si la app activó mouse tracking se reenvía; si no, mueve el scrollback. Antes la rueda sólo iba a los scroll containers. |
| `txt::shape_cells` | `src/text/font_db.cpp` | Shaping con `liga/clig/calt` off: una terminal no puede colocar una ligadura `fi` en dos columnas. |

El modo celdas usa las mismas reglas de ancho que libvterm: combinantes,
VS15/VS16 y ZWJ son cero; East Asian Wide/Fullwidth y emoji de presentación
emoji son dos columnas; VS16 convierte una celda de 1 en 2 (TR51); el resto,
incluidos los ambiguos (`→ ─ ●`), ocupa una.

## Render

Cada fila visible es **un nodo de texto** con `cell_grid(cell_w)` y runs por
estilo. `cells::build_row` agrupa celdas contiguas con el mismo fg/bg/peso/
cursiva/subrayado/tachado en un solo `TextRun`; eso produce un fondo por tramo,
no por celda. Las celdas de continuación de un carácter ancho se saltan (el
glifo ancho ya cubre dos columnas).

- **Cursor**: la celda del cursor intercambia fg/bg dentro del run (bloque); en
  `bar`/`underline` se pinta un rect sobre la fila. Sólo con foco y sin
  scrollback desplazado.
- **Selección**: rects translúcidos por fila, con selección propia de grilla
  (arrastre). `Ctrl+Shift+C` copia sin espacios finales.
- **Box drawing** (`U+2500..U+257F`): se dibuja como geometría en los bordes
  exactos de la celda, no como glifo. Incluye esquinas redondeadas (`╭╮╰╯`)
  con arco real, líneas gruesas, dobles con sus dos raíles conectados en las
  esquinas y diagonales (`╱╲╳`). La grilla de celdas se redondea a píxel de
  dispositivo (como Innerta) para que no queden costuras.
- **Bloques y cuadrantes** (`U+2580..U+259F`, salvo los sombreados
  `░▒▓`): los rellena el motor con rectángulos exactos de la celda, no la
  fuente. Eso es lo que hace que los logos de bloques de las TUI queden
  sólidos y pegados; los sombreados siguen usando el glifo.
- **Scrollback**: `Shift+PageUp/Down`, rueda (cuando la app no captura mouse)
  y `Ctrl+Shift+Home/End`. El parser mezcla scrollback y pantalla en la misma
  grilla visible; no hay reflow al cambiar el ancho (igual que Innerta).
- **Alt screen**: `vim`/`htop` usan la pantalla alternativa; el scrollback no
  se contamina y el cursor se muestra normalmente.

## Teclado, mouse y portapapeles

- Mapa GLFW → `VTermKey`: Enter, Tab, Backspace, Escape, flechas, Insert,
  Delete, Home/End, PageUp/Down y F1–F12, con Shift/Alt/Ctrl.
- `Ctrl+letra` se envía como byte C0 (`Ctrl+C` = `0x03`), no como atajo de la
  UI. `Ctrl+Shift+C/V` son copiar/pegar.
- El texto comprometido (incluido IME) llega por `on_char` y va a
  `vterm_keyboard_unichar`.
- Pegar usa `vterm_keyboard_start_paste`/`end_paste`: respeta el bracketed
  paste que haya activado el shell.
- Mouse: si la aplicación pidió tracking, los botones/rueda/movimiento se
  reenvían por libvterm y se escriben al PTY; si no, la rueda mueve el
  scrollback y el arrastre selecciona.

## Sesiones del host (builds, tests)

```cpp
terminal::SessionOptions options;
options.shell = "/bin/bash";
options.command = "cargo test";
options.cwd = root;

auto session = terminal::Session::spawn(options);
session->on_output = [](std::string_view bytes) { log(bytes); };
session->on_exit = [](int code) { mark_failed(code != 0); };

terminal::Props props;
props.name = "test_output";
props.session = session;  // la vista se ata al proceso del host
Element view = terminal::build(ui, props);
```

`Session` es un pimpl: el parser y el PTY no aparecen en la cabecera pública.
La sesión sigue viva al cerrar la vista (`terminal::close` sólo borra el
registro; el host conserva su `shared_ptr`).

## API de control

```cpp
terminal::write(ui, "build_shell", bytes);       // stdin
terminal::resize(ui, "build_shell", cols, rows); // grilla + TIOCSWINSZ
terminal::close("build_shell");                  // cierra PTY y olvida la sesión
std::string screen = terminal::screen_text("build_shell", /*scrollback=*/false);
std::string all    = terminal::screen_text("build_shell", /*scrollback=*/true);
std::string sel    = terminal::selected_text("build_shell");
auto live          = terminal::session("build_shell");
```

## Arquitectura

```
components/terminal/
  data/component.json
  api/api.cpp                  entrada del componente + API pública
  syntax/syntax.{hpp,cpp}      Props del manifiesto -> terminal::Props
  logic/pty/                   PtySession POSIX + ConPTY (Windows)
  logic/parser/                VtParser sobre libvterm 0.3.3
  logic/session/               sesión, registro, pump, selección, resize
  logic/cells/                 grid -> runs, box/block geometry
  ui/ui.cpp                    filas, cursor, selección, punteros, teclado
  ui/theme.cpp                 ANSI16 + fg/bg/cursor/selección del tema
include/bamboo/components/terminal/
  TerminalApi.hpp
  TerminalTypes.hpp
  TerminalSession.hpp
third_party/libvterm/          libvterm 0.3.3 vendorizado (MIT)
```

## Ejemplo

`examples/text/cards/terminal.cpp` abre una shell real en la tarjeta
“Terminal” del ejemplo de texto. Se enfoca con clic, se escribe directamente,
`Ctrl+Shift+C/V` copia y pega, y `Shift+PageUp/Down` recorre el historial.

## Pruebas manuales

- `ls --color`, `git log --color`, `printf` con SGR/truecolor.
- `vim`, `htop`, `less`, `tmux`, `mc`: alt screen, resize, mouse.
- `cargo build` / `npm test` en una sesión del host, con `on_exit`.
- CJK/emoji/VS16/combinantes: las columnas no se corren.
- Box drawing (`tree`, `htop`) une entre celdas.
- Pegar multilínea, `Ctrl+C` a un proceso, `Ctrl+Shift+Home/End`.

Automático: `tests/terminal_test.cpp` (target `bamboo_terminal_tests`, ctest
`terminal`) cubre el layout de celdas (ASCII, CJK, VS16, combinantes,
ligaduras), grid → runs, box drawing como geometría, spawn de PTY, colores
ANSI, texto de pantalla, resize y selección.

## Límites conocidos

- Sin reflow del scrollback al cambiar el ancho (la pantalla sí la maneja
  libvterm).
- Sin links OSC 8, OSC 52 (portapapeles remoto), OSC 7 ni OSC 133 todavía; el
  tap OSC queda como fase siguiente. Título (OSC 0/2) y BEL sí.
- Sin cursor parpadeante ni barra de scroll del historial.
- En Windows el backend es ConPTY: las funciones `CreatePseudoConsole`,
  `ResizePseudoConsole` y `ClosePseudoConsole` se cargan dinámicamente desde
  `kernel32`, así que el DLL compila con SDKs viejos y falla con un mensaje
  claro en sistemas anteriores a Windows 10 1809.
- La paleta se resuelve al entrar cada celda: cambiar de tema en caliente no
  recolorea el scrollback ya acumulado.
- Sin preedit de IME: el texto comprometido llega por `on_char`, pero la
  composición en curso no se dibuja.
- Sin lector de pantalla; el texto no participa de la selección global del
  core (el terminal tiene la suya).

## Animaciones enlazadas

- Rol `enter` → clip `terminal/enter/boot_fade` (cableado automático por el registro).
- Rol `loop` → clip `terminal/loop/cursor_glow` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).
