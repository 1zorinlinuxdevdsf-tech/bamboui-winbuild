---
title: "CodeEditor (code_editor)"
group: components
order: 40
summary: "Editor completo como superficie enfocable: buffer piece-table, selección propia, gutter, scroll virtualizado, decoraciones tree-sitter modulares vía SyntaxProvider del host, modo solo lectura, visor diff integrado y posición reactiva del cursor para chrome del host."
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

> 🌐 [Read in English](../../en/components/code_editor.md)

# CodeEditor — `code_editor`

Un editor de código completo en un solo componente-superficie. No es un
campo de texto multilínea: posee su buffer (piece-table), su selección, su
historial, su scroll virtualizado y su sistema de decoraciones. La sintaxis
llega por una interfaz que el componente **pide** y el host implementa
(gramáticas + queries `.scm`); BamboUI no trae lenguajes compilados.

- Manifiesto: `components/code_editor/data/component.json` (id `code_editor`)
- API tipada: `bamboo::code_editor::build(ui, props)` en
  `include/bamboo/components/code_editor/CodeEditorApi.hpp`
- Por registro: `create("code_editor", ui, props)` (sin provider: texto plano)

## Uso

```cpp
bamboo::code_editor::CodeEditorProps props;
props.name = "code_editor_" + path;   // identidad del documento (clave de estado)
props.value = content;                // valor inicial / recarga externa
props.syntax = "python";              // id de lenguaje para el provider
props.syntax_provider = &my_provider; // host: gramáticas + .scm (o nullptr)
props.on_change = [](const std::string& text) { mark_dirty(); };

Element editor = bamboo::code_editor::build(ui, props);

// Al guardar / cerrar:
std::string text = bamboo::code_editor::buffer_text(props.name);
bamboo::code_editor::close_editor(props.name);
```

El estado sobrevive entre rebuilds bajo `props.name`. Si el host cambia
`value` mientras el buffer no tiene ediciones del usuario, el editor recarga
(consumo); si el usuario editó, el valor viejo del host se ignora.

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `value` | string | `""` |
| `size` | number | `14` |
| `syntax` | string | `"none"` (sin provider: plano) |
| `selectable` | boolean | `true` (legacy, ignorado) |
| `read_only` | boolean | `false` |
| `font_family` | string | `"monospace"` (Obel Mono embebido, ver abajo) |
| `selection_bezier` | boolean | `true` (selección Bézier estilo Monaco; `false` = bandas cuadradas) |
| `whitespace` | string | `"selection"` (puntos en la selección; `"all"` o `"none"`) |
| `caret_animation` | number | `0` (caret instantáneo; `1` = deslizamiento suave entre columnas) |
| `caret_line_animation` | number | `0` (salto de línea instantáneo; `1` = deslizamiento suave entre filas) |
| `radius` | number | `-1` (radio de input del tema; `0` = cuadrado) |
| `radius_tl` | number | `-1` (hereda `radius`) |
| `radius_tr` | number | `-1` (hereda `radius`) |
| `radius_br` | number | `-1` (hereda `radius`) |
| `radius_bl` | number | `-1` (hereda `radius`) |
| `auto_pair` | boolean | `true` (autopairing de brackets/comillas, ver abajo) |

## Fuente del editor (mono por defecto)

El editor **siempre** usa una fuente monoespaciada por defecto, definida por
el motor — no por el host ni por el tema de la app:

- **Obel Mono** viene embebida en `libbamboo.so` (la mono del editor de
  Innerta y de scrakk-web), con **Lilex** (Regular/Bold/Italic/BoldItalic)
  como cadena de fallback embebida. Sin archivos junto al ejecutable ni
  fuentes del sistema.
- La familia genérica `"monospace"` resuelve en este orden: Obel Mono →
  Lilex → JetBrains Mono → Fira Code → Cascadia Code → Source Code Pro →
  Roboto Mono → Ubuntu Mono → DejaVu Sans Mono → Liberation Mono → cualquier
  familia registrada con «mono» en el nombre.
- `CodeEditorProps.font_family` por defecto es `"monospace"`. Vacío también
  significa el default mono del motor. Otro valor es una familia explícita
  (debe estar registrada vía `txt::api::load_*`).

Para cambiarla está la API pública (`CodeEditorApi.hpp`):

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>

// Todas las instancias sin familia explícita:
bamboo::code_editor::set_default_editor_font_family("JetBrains Mono");

// Una sola instancia (por props.name):
bamboo::code_editor::set_editor_font_family("mi_editor", "Fira Code");
std::string actual = bamboo::code_editor::editor_font_family("mi_editor");

// Volver al default embebido (Obel Mono):
bamboo::code_editor::set_default_editor_font_family("");
```

Precedencia: override por instancia > `props.font_family` explícito >
default del motor. La fuente por defecto de la UI
(`txt::api::set_default_family`, p. ej. la que aplica un tema) **no** llega
al editor: si una app quiere que su tema mande también en el editor, llama
explícitamente a `set_default_editor_font_family()` al activar el tema.

## Zoom y shortcuts registrables

El zoom es una escala por instancia sobre `props.size` (1.0 = 100%, rango
`kEditorMinZoom`..`kEditorMaxZoom`), aplicada en cada build del editor. Al
cambiarla se reescala el offset de scroll (mismo contenido anclado) y se
marca el árbol para reconstruir de inmediato: el cambio se ve al instante,
sin necesidad de otro gesto.

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
using namespace bamboo::code_editor;

zoom_editor_in(ui, "mi_editor");            // x1.1
zoom_editor_out(ui, "mi_editor");           // /1.1
reset_editor_zoom(ui, "mi_editor");         // 1.0
set_editor_zoom(ui, "mi_editor", 1.5f);     // escala exacta (clamp)
float z = editor_zoom("mi_editor");
global_default_zoom: set_default_editor_zoom(1.25f); // instancias nuevas
```

Las teclas que disparan el zoom viven en un **registro de shortcuts del
componente** (global a todas las instancias, reasignable por la app):

| Acción | Combos por defecto |
| --- | --- |
| `ZoomIn` | Ctrl+=, Ctrl+KP_Add, Ctrl+RightBracket |
| `ZoomOut` | Ctrl+-, Ctrl+KP_Subtract, Ctrl+Slash |
| `ZoomReset` | Ctrl+0, Ctrl+KP_0 |

GLFW identifica las teclas por posición US, así que en layouts donde `+`/`-`
están en otra posición llegan como RightBracket/Slash (p. ej. latam: la
tecla física `+` se reporta como RightBracket); por eso los defaults cubren
ambas. Mantener la tecla repite (zoom continuo).

```cpp
using namespace bamboo::code_editor;
// Reemplazar, agregar o quitar bindings (se aplican a todas las instancias):
set_editor_shortcuts(EditorShortcutAction::ZoomIn,
                     {{GLFW_KEY_EQUAL, kShortcutModControl}});
add_editor_shortcut(EditorShortcutAction::ZoomOut,
                    {GLFW_KEY_KP_SUBTRACT, kShortcutModControl});
clear_editor_shortcuts(EditorShortcutAction::ZoomReset);
auto combos = editor_shortcuts(EditorShortcutAction::ZoomIn); // consultar
```

Un combo es `{key, mods}`: `key` = código GLFW (`GLFW_KEY_*`) y `mods` =
bits requeridos (`kShortcutModShift/Control/Alt/Super`, mismos valores que
`GLFW_MOD_*`). Coincide si la tecla es exacta y todos los bits están
presentes en el evento; conviene incluir modificadores para no pisar la
escritura.

## Autopairing

Al tipear un carácter de apertura se inserta su cierre con el caret en el
medio; tipear el cierre cuando ya es el siguiente carácter lo saltea;
Backspace entre el par borra ambos; Enter entre el par lo expande
(apertura, línea nueva indentada, cierre en su propia línea). La lógica
vive en `logic/autopairing/` como engine por datos con una carpeta
por tipo de par (`brackets/`, `quotes/`, `angle/`, `comment/`, cada una
con su `logic.cpp`) agregadas por `registry.*` (`AutopairRule
{open, close}` como strings, así que valen reglas multi-carácter), no en
los comandos de input: agregar un par es agregar una regla.

Defaults por carpeta de tipo (`brackets/`, `quotes/`, `markdown/`,
`comment/`): `()`, `[]`, `{}`, fullwidth/CJK, comillas rectas y curvas
(`"`, `'`, backtick, `“”`, `‘’`, `«»`), `**`, `__`, `~~`, `/*...*/` y
`<!--...-->`; más `tags/` dinámico: `>` tras `<name ...>` inserta
`</name>` (sin disparar en comparaciones `a<b` ni auto-cerrados `<br/>`). Las comillas
simétricas nunca se auto-cierran tras un carácter de palabra (apóstrofos
como en `don't` quedan planos). Con selección activa nunca hay pairing
(tipear reemplaza, como siempre).

Por host, por instancia: `set_editor_autopairs` reemplaza la tabla,
`add_editor_autopair` agrega/reemplaza por apertura,
`clear_editor_autopairs` la vacía, y `set_editor_autopair_enabled` es el
interruptor maestro (por encima de `props.auto_pair`, que solo siembra
el estado inicial). La selección Bézier se controla aparte con
`set_editor_selection_bezier`.

## Animación del caret

El caret tiene dos movimientos opcionales e **independientes**, cada uno con su
tipo `1: deslizamiento`. En vez de saltar, la barra recorre la distancia con
una curva corta:

- **Columnas** (`caret_animation`): borrar un carácter desplaza el caret
  suavemente a la izquierda en lugar de cortar.
- **Filas** (`caret_line_animation`): al cambiar de línea (flechas, Home/End,
  click) el caret viaja verticalmente hasta la fila destino.

El tiempo y la curva **no viven en C++**: están en los clips
`animations/code_editor/caret.json` y `animations/code_editor/caret_line.json`,
enlazados por el manifiesto del componente:

```json
"animations": {
  "caret": "code_editor/state/caret",
  "caret_line": "code_editor/state/caret_line"
}
```

Son clips de estado normales: el componente les pasa la **x** y la **y
absolutas** del caret como objetivos y el runtime interpola desde el valor
anterior. La y se mide en espacio de documento, así que el desplazamiento sigue
siendo correcto si el viewport hace scroll durante el viaje. Los dos clips
duran lo mismo (80 ms, como el `transition: all 80ms` de VS Code) y comparten
curva, de modo que un cambio de línea **y** columna a la vez viaja en
diagonal. Retocar duración, easing o `tick_rate` es editar el JSON (con
recarga en caliente). No hay ningún tiempo hardcodeado en el editor.

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
using namespace bamboo::code_editor;

CodeEditorProps props;
props.name = "mi_editor";
props.value = "...";
props.caret_animation = CaretAnimation::Slide;          // columnas, tipo 1
props.caret_line_animation = CaretLineAnimation::Slide; // filas, tipo 1
```

| Tipo | Valor | Qué hace |
| --- | --- | --- |
| `Off` | `0` | El caret se pinta exacto en la posición del texto (default). |
| `Slide` | `1` | Anima ese eje con el clip enlazado a su rol. |

Con la animación de filas activa, un cambio de línea anima también la x (aunque
la animación de columnas esté desactivada) si al mismo tiempo cambia de
columna: es el viaje diagonal. Con solo la de columnas, el cambio de fila hace
*snap* horizontal. En la misma línea, la animación de columnas cubre cualquier
movimiento del caret (tipear, Backspace, flechas, click), como el smooth caret
de VS Code. La animación no toca el parpadeo: el caret sigue leyendo
`ui.caret_visible()` y el player se detiene al llegar.

También se puede cambiar por instancia desde la API, con la misma
precedencia que `whitespace` (el setter gana sobre la prop):

```cpp
set_editor_caret_animation(ui, "mi_editor", CaretAnimation::Slide);
set_editor_caret_line_animation(ui, "mi_editor", CaretLineAnimation::Slide);
CaretAnimation eje_x = editor_caret_animation("mi_editor");
CaretLineAnimation eje_y = editor_caret_line_animation("mi_editor");
// Desactivar solo el salto de línea, dejando el de columnas:
set_editor_caret_line_animation(ui, "mi_editor", CaretLineAnimation::Off);
```

Para añadir otro tipo en el futuro: un valor nuevo en el enum, su rol en
`animations` y el clip JSON correspondiente. El pintor no cambia.

## Scroll automático del caret

Independientemente de las animaciones, tras cada movimiento o edición el
editor comprueba el caret contra el viewport de scroll y ajusta los offsets
si quedó fuera (Enter al final del viewport, flechas, PageDown, pegar, undo…).
El cálculo usa las métricas del último frame ya colocado, así que no
necesita esperar a otro build ni que el host llame a `reveal_offset`.

**Eje horizontal:** cuando una línea desborda el ancho visible, el mismo
reveal hace pan horizontal siguiendo el caret al escribir, al hacer clic,
con flechas y con Home/End (incluido Ctrl+Home/End), sin depender de que la
barra horizontal esté visible. El contenido mantiene su ancho natural
(intrínseco) para que el viewport calcule `scroll_max_x` real; las líneas
largas también aceptan Shift+rueda / trackpad horizontal.

Al **cambiar de línea** (flechas verticales, PageUp/PageDown, clic en otra
fila, etc.) el offset horizontal vuelve a la izquierda: se elige el menor
pan válido para mostrar el caret. Si la nueva línea es normal, el scroll
queda en 0; si el caret está realmente lejos por sangría anidada (`{ }`) o
una línea muy larga, panea solo lo necesario para que el caret entre en el
viewport.

El ámbito horizontal usa el mismo viewport y la misma barra de BambooUI que
el vertical (mismo ancho, hover, radio, thumb proporcional, drag y lane
hit-testable, ahora rotada abajo en lugar de a la derecha). Se configura con
`CodeEditorProps::scroll` / `set_editor_scroll_options()` igual que la
vertical; `mode_x = ScrollbarMode::Hidden` (o `scrollbar_x: "hidden"` en el
manifiesto) oculta solo la barra horizontal manteniendo el pan automático
del caret.

El ancho de scroll horizontal cubre el **documento completo** (cacheado por
revisión del buffer + tamaño/familia de fuente), no solo las filas de la
ventana virtualizada: al scrollear verticalmente la barra horizontal mantiene
su thumb y su rango aunque entren o salgan líneas más largas o más cortas en
la ventana construida.

El contenido reserva además **ocho líneas en blanco por debajo de la última
línea**, como cualquier editor: se puede seguir desplazando bastante más y el
caret nunca queda pegado al borde inferior. Cuando el caret entra en esa zona,
el reveal va directo al máximo del scroll, de modo que el bloque en blanco se
mantiene entero en vez de consumirse línea a línea al pulsar Enter.

## Radio

`CodeEditorProps::radius` (prop `radius` en el manifiesto) redondea la
superficie completa del editor **y** su viewport interno:

| Valor | Efecto |
| --- | --- |
| `-1` (default) | Usa `Theme::radius_input` |
| `0` | Esquinas cuadradas |
| `> 0` | Radio explícito en px lógicos |

Cada esquina se puede sobrescribir con `radius_tl`, `radius_tr`,
`radius_br` y `radius_bl`: `-1` hereda `radius` y `0` deja esa esquina
cuadrada. Por ejemplo, un editor que vive debajo de una barra de breadcrumbs:

```cpp
p.radius = 10.0f;
p.radius_tl = 0.0f;   // arriba cuadrado
p.radius_tr = 0.0f;
// abajo conserva 10
```

Para que el editor quede a ras del contenedor, pasale el mismo radio que la
card/panel que lo contiene:

```cpp
code_editor::CodeEditorProps p;
p.name = "editor";
p.value = source;
p.radius = 12.0f;                 // el radio del contenedor
container.child(code_editor::build(ui, p));
```

Se redondean tanto la raíz como el fondo del viewport de scroll, así que no
queda una esquina cuadrada tapando el radio. El gutter, las líneas y la
scrollbar quedan dentro. La card **Code editor** del ejemplo usa `8` abajo y `0` arriba para
coincidir con el host. El contenido del scroll deja un margen inferior y otro
a la derecha del tamaño de la esquina, para que las líneas no pinten encima
del radio al scrollear.

## Espacios y tabs

Los espacios y tabs se pintan como una **decoración** del editor
(`WhitespaceDecoration`, en `logic/decorations/whitespace/`), no como un caso
especial del pintor de líneas. La decoración emite `LineDecor::Marker` (x,
ancho, color y si es tab) y el viewport los dibuja: un punto para cada espacio
y una flecha a lo ancho de cada tab.

| Modo (`WhitespaceMode`) | Qué muestra |
| --- | --- |
| `Selection` (default) | Solo los espacios y tabs dentro de la selección actual |
| `All` | Todos los espacios y tabs de las líneas visibles |
| `None` | Ninguno |

Por props tipadas:

```cpp
code_editor::CodeEditorProps p;
p.name = "editor";
p.whitespace = code_editor::WhitespaceMode::All;   // Selection / None
```

Por el registro, el manifiesto acepta el string:

```cpp
Props{}.set("whitespace", "all")   // "selection" (default) o "none"
```

En runtime, por editor, el override gana sobre la prop:

```cpp
code_editor::set_editor_whitespace(ui, "editor",
                                   code_editor::WhitespaceMode::Selection);
code_editor::WhitespaceMode actual = code_editor::editor_whitespace("editor");
```

El color sale de `theme.fg_muted` con alpha: no hay un gris hardcodeado. La
decoración solo lee el buffer y la selección, así que los offsets, el caret y
el copiado no cambian. En `Selection` sin selección no se emite nada; en `All`
recorre solo la ventana visible (el editor ya está virtualizado), con un
early-out por línea sin espacios.

En el ejemplo: card **Code editor** de `bamboo_text_example`, con botones
**Off / Selection / All** que llaman a la API.

## API para el host

`include/bamboo/components/code_editor/CodeEditorApi.hpp` — lo que el
componente expone a la app dueña. Todo se direcciona por `props.name` (un
nombre desconocido devuelve valores vacíos o el default, sin crashear):

| Función | Qué hace |
| --- | --- |
| `build(ui, props)` | Construye la superficie del editor completa |
| `buffer_text(name)` | Texto actual del buffer, con las ediciones del usuario |
| `close_editor(name)` | Descarta el estado de la instancia (al cerrar su tab/documento) |
| `document_symbols(name)` | Símbolos planos del documento: `{kind, name, start_offset, end_offset, line, end_line}` (líneas 0-based, `end_line` inclusivo), en orden de documento |
| `breadcrumb_trail(name)` | Cadena de símbolos que contiene el caret, de afuera hacia adentro: `{kind, name, offset}` |
| `caret_offset(name)` / `caret_line(name)` | Offset y línea (0-based) del caret |
| `cursor_position(name)` | Snapshot `EditorCursorPosition`: offset, `line`/`column` 1-based para mostrar, coordenadas 0-based/bytes y rango de selección |
| `cursor_position_signal(name)` | Señal reactiva del cursor para enlazar cualquier binding retenido (`bind_text`, `bind_style`, `bind_bounds`) sin polling ni rebuild |
| `bind_cursor_text(el, name, formatter)` | Atajo: registra `bind_text` sobre `el` usando la señal del cursor y un formateador del host |
| `reveal_offset(ui, name, offset)` | Coloca el caret en un offset, enfoca el editor y lo desplaza hasta que la línea queda a la vista |
| `set_editor_zoom` / `editor_zoom` / `zoom_editor_in` / `zoom_editor_out` / `reset_editor_zoom` | Zoom por instancia (ver sección anterior) |
| `set_editor_shortcuts` / `add_editor_shortcut` / `clear_editor_shortcuts` / `editor_shortcuts` | Registro de shortcuts reasignable (ZoomIn/ZoomOut/ZoomReset) |
| `set_editor_autopairs` / `add_editor_autopair` / `clear_editor_autopairs` / `editor_autopairs` / `set_editor_autopair_enabled` / `editor_autopair_enabled` | Tabla de reglas de autopairing por instancia (ver sección siguiente) |
| `set_editor_selection_bezier` / `editor_selection_bezier` | Forma de la selección: polígono Bézier (Monaco) o bandas cuadradas |
| `set_editor_underlines(ui, name, spans)` / `clear_editor_underlines(ui, name)` / `editor_underlines(name)` | Reemplaza los subrayados de diagnóstico de la instancia (`EditorUnderline`), o los limpia |
| `syntax_issues(name)` | Nodos `ERROR`/`MISSING` del último parse tree-sitter (`SyntaxIssue`) |
| `editor_undo(ui, name)` / `editor_redo(ui, name)` | Deshacer/rehacer la última edición (respeta `read_only` y notifica `on_change`) |
| `editor_cut(ui, name)` / `editor_copy(ui, name)` / `editor_paste(ui, name)` | Cortar/copiar/pegar usando la selección propia del editor y el portapapeles del host |
| `editor_select_all(ui, name)` | Selecciona todo el documento |
| `editor_has_selection(name)` / `editor_can_undo(name)` / `editor_can_redo(name)` / `editor_read_only(name)` | Estado para habilitar filas de menú |

- `document_symbols` sale de la query `tags.scm` del provider (`@definition.*`
  + `@name`); sin tags para el lenguaje, el motor cae a un recorrido genérico
  de nodos con campo `name` de tipo declarativo (class/struct/function/
  method/enum/…). Se cachea por revisión del buffer.
- `breadcrumb_trail` es la cadena contenedora ya resuelta: el host solo
  pinta las migas. La navegación al click es `reveal_offset` sobre el offset
  del símbolo.
- Consumidor típico: breadcrumbs y outline leen `document_symbols` +
  `caret_line` en cada frame y navegan con `reveal_offset` (ejemplo:
  `features/breadcrumbs/` en Scrakk Studio native).
- La fuente se cambia con `set_default_editor_font_family` /
  `set_editor_font_family` / `editor_font_family` (sección anterior).

### Posición del cursor para status bar

`cursor_position(name)` devuelve un `EditorCursorPosition` con `line` y
`column` 1-based listos para mostrar, más offset, coordenadas 0-based/bytes y
selección. Para que un indicador siga al caret sin reconstruir la vista, usá
la señal reactiva o el atajo de texto:

```cpp
Element pos = text("");
code_editor::bind_cursor_text(pos, editor_name,
    [](const code_editor::EditorCursorPosition& c) {
        return "Ln " + std::to_string(c.line) + ", Col " +
               std::to_string(c.column);
    });
statusbar.child(pos);
```

El formato, las etiquetas, los colores y la ubicación son del host: BamboUI
solo entrega los datos y actualiza los bindings enlazados a
`cursor_position_signal(name)` (también sirve para `bind_style`/`bind_bounds`).
Ver la guía [Cursor del editor para status bars](../guides/editor-cursor-statusbar.md).

## Subrayados y diagnósticos

El editor no inventa diagnósticos: el host los calcula y los empuja. Dos APIs
independientes cubren el caso local (tree-sitter) y el caso genérico (LSP,
búsqueda, extensiones):

```cpp
std::vector<bamboo::code_editor::EditorUnderline> spans;
spans.push_back({.start_line = 4, .start_column = 8,
                 .end_line = 4, .end_column = 13,
                 .color = red, .style = bamboo::code_editor::UnderlineStyle::Wavy,
                 .message = "unexpected ';'"});
bamboo::code_editor::set_editor_underlines(ui, props.name, std::move(spans));
```

- Líneas y columnas son 0-based y las columnas son **bytes** dentro de la
  línea, igual que el buffer y los `TSPoint` de tree-sitter.
- Un rango vacío se pinta con un ancho mínimo para que siga siendo visible.
  Un span que cruza líneas se recorta al tramo de cada línea.
- `UnderlineStyle` ofrece `Wavy` (error/warning), `Straight`, `Dotted`
  (hints) y `Double`. El color lo elige el host desde su tema.
- `set_editor_underlines` compara contra el set actual y solo repinta cuando
  cambió; llamarlo cada frame es barato. `clear_editor_underlines` es el
  atajo para vaciarlo.
- `syntax_issues(name)` expone lo que el parser ya encontró al editar: los
  nodos `ERROR`/`MISSING` con offsets, línea/columna de inicio y fin y un
  mensaje (`Syntax error` o `Missing 'x'`). Los problemas de una misma línea
  se fusionan para que un typo no genere decenas de filas.
- El host decide qué hacer con ambos: pintar `EditorUnderline`, listarlos en
  un panel de Problems, contarlos en la status bar, etc. BamboUI solo pinta
  los spans que recibe.
- El trazo es **una sola instancia SDF por span**: el patrón (onda, puntos,
  doble línea) sale del ancho de la caja en el shader, no de un nodo por
  punto. Un subrayado de 200 000 px cuesta lo mismo que uno de 2 px, y el
  texto que se mide para calcular el ancho está acotado para líneas enormes
  (archivos minificados de una sola línea).

### Menú contextual del host

`CodeEditorProps::on_context_menu` permite que la app pinte su menú global
(Scrakk usa el mismo `context_menu` que el resto del IDE). Si el callback está
presente, el editor:

- coloca el caret en el punto del click (si cae fuera de la selección actual),
- le da foco a la instancia,
- y llama al host con `EditorContextMenuRequest`:

```cpp
struct EditorContextMenuRequest {
    std::string editor;
    float x, y;                 // ventana, px lógicos
    bool has_selection;
    bool can_undo, can_redo;
    bool read_only;
};
```

El host arma las filas con `editor_undo`/`editor_redo`, `editor_cut`/`copy`/
`paste`, `editor_select_all` y los getters de estado. Sin callback, el click
sigue subiendo al menú genérico que la app tenga en la raíz. Detalle de las
acciones en la tabla anterior.

## La interfaz del provider (la pide BamboUI)

`include/bamboo/components/code_editor/SyntaxProvider.hpp`:

```cpp
class SyntaxProvider {
  virtual GrammarHandle grammar_for(std::string_view lang_id) const = 0;
  virtual std::optional<std::string> query_for(std::string_view lang_id,
                                               std::string_view kind) const = 0;
  virtual LangConfig config_for(std::string_view lang_id) const;
};
```

- `grammar_for` devuelve un handle opaco del host (p. ej. `const TSLanguage*`
  de una gramática tree-sitter cargada con dlopen). El motor nunca compila
  gramáticas: cada app decide qué lenguajes trae y cómo.
- `query_for(kind)` devuelve el texto `.scm`: `highlights`, `indent`,
  `folds`, `injections`… Sin query de un tipo, su decoración no existe.
- `config_for` aporta comentarios, brackets e indent unit.

En Scrakk Studio la implementación vive tras su sistema de extensiones
(type `langs`, paquetes `.sef` builtin y de usuario con `parser.so` +
`queries/*.scm`): el editor pide, la app responde. QUÉ lenguajes existen es
decisión del host; CÓMO se piden es contrato del componente.

## Solo lectura

Además de `CodeEditorProps::read_only`, una instancia existente se puede
bloquear o desbloquear en caliente:

```cpp
bamboo::code_editor::set_editor_read_only(ui, "mi_editor", true);
bool ro = bamboo::code_editor::editor_read_only("mi_editor"); // true
bamboo::code_editor::clear_editor_read_only(ui, "mi_editor"); // vuelve a props.read_only
```

En solo lectura el buffer no acepta teclado, pegado, corte, undo/redo ni
`set_editor_text` / `insert_editor_text` / `replace_editor_range`; el caret,
scroll, copia y selección siguen disponibles. El modo diff fuerza
`read_only` siempre, por encima de cualquier override del host.

## Visor diff

El componente `code_editor` puede presentar un documento diff en lugar del
buffer editable. No hay contenido hardcodeado: todo llega por tipos de datos
y APIs en `CodeEditorApi.hpp`.

### Datos y construcción del diff

`CodeDiff` contiene `files` (`CodeDiffFile`). Cada
archivo lleva ruta, ruta vieja para renombres, `status` (Modified / Added /
Deleted / Renamed / Copied), `binary`, `hunks` y los textos completos
`old_text`/`new_text` cuando el diff es source-backed (permite desplegar
contexto sin cambios). Cada `CodeDiffHunk` tiene cabecera unificada
(`old_start`, `old_count`, `new_start`, `new_count`, `section`) y líneas
`CodeDiffLine` con `kind` (Context / Added / Removed), números de línea
opcionales, texto, rangos de cambio intra-línea y marca `no_newline`.

Dos constructores cubren los casos habituales:

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>

// 1. Dos textos completos -> un archivo con hunks, emparejamiento y
//    resaltado de palabras intra-línea.
auto file = bamboo::code_editor::diff_file_from_texts(
    "src/net/backoff.rs", old_text, new_text, /*context_lines=*/3);

// 2. Un parche unificado / git diff -> lista de archivos.
std::vector<bamboo::code_editor::CodeDiffFile> files =
    bamboo::code_editor::parse_diff_patch(patch_text);

bamboo::code_editor::CodeDiff doc;
doc.files.push_back(std::move(file));
```

### API de estado

```cpp
bamboo::code_editor::set_editor_diff(ui, "diff_editor", std::move(doc));
bool active = bamboo::code_editor::editor_has_diff("diff_editor");

bamboo::code_editor::set_editor_diff_mode(
    ui, "diff_editor", bamboo::code_editor::DiffViewMode::Split);
auto mode = bamboo::code_editor::editor_diff_mode("diff_editor");

bamboo::code_editor::clear_editor_diff(ui, "diff_editor");
```

`set_editor_diff` cambia la instancia a modo revisión y la deja read-only.
`clear_editor_diff` vuelve al editor normal conservando el override de
read-only o `props.read_only`.

### Modo de vista sin chrome propio

El visor no pinta barra superior, título ni botones de modo: ocupa todo el
alto disponible. El layout Unified/Split se controla desde el chrome del
host con `set_editor_diff_mode` / `editor_diff_mode`, por ejemplo como
opciones del menú contextual de la tab que aloja el diff (en Scrakk la tab
de diff usa el `context_menu` global con las opciones Unificado / Dividido y
un check en la activa). El modo por defecto es **Unified** (botón
`Unificado` en el menú).

### Resumen para cualquier componente

La API expone los totales calculados (sin números hardcodeados) para que
tabs, badges, status bars u otro chrome de la app los pinten como quieran:

```cpp
bamboo::code_editor::DiffSummary total =
    bamboo::code_editor::diff_summary(doc);          // antes de set_editor_diff
bamboo::code_editor::DiffSummary live =
    bamboo::code_editor::editor_diff_summary("diff_editor"); // estado vivo
std::vector<bamboo::code_editor::DiffFileSummary> per_file =
    bamboo::code_editor::editor_diff_files("diff_editor");
// total.files, total.additions, total.deletions
```

En Scrakk la tab de archivo usa `editor_diff_summary` para mostrar
`+N` en verde y `−M` en rojo junto al nombre, y el resto de componentes
puede consultar `diff_summary` / `editor_diff_summary` sin depender del
visor.

### Comportamiento del visor

- **Sin barra superior:** el visor no pinta contenedor de título ("Changes"),
  totales ni botones; las filas del diff empiezan en el borde superior.
- **Unified / Split:** `set_editor_diff_mode` cambia el layout por filas; los
  archivos añadidos o borrados usan una sola columna a ancho completo en
  Split. El cambio conserva los datos del documento y reconstruye las filas.
- **Cabecera de archivo:** en documentos con varios archivos hay cabecera por
  archivo con ruta, estado y `+N / −M`; no es colapsable. En un documento de
  un solo archivo no se pinta cabecera repetida: el nombre vive en la tab,
  evitando duplicar el nombre dentro del diff.
- **Resaltado:** sintaxis por `SyntaxProvider` (capturas cacheadas por lado
  old/new, spans multilínea incluidos) y cambios intra-línea emparejando
  líneas borradas/agregadas con diff de tokens; fondos de línea, gutter,
  barra lateral de 3 px y números de línea coloreados derivados del
  `Theme` activo (rojo/verde con los roles del tema).
- **Contexto plegado:** los rangos sin cambios entre hunks se pliegan con
  `N unmodified lines`; los botones de gutter despliegan 20 líneas
  (arriba/abajo o ambos extremos) o todo el rango, y el texto también
  despliega. Sin textos completos (parche patch-only) el rango se muestra
  pero no se puede desplegar.
- **Selección y copia:** arrastrar sobre el texto del código selecciona texto
  real entre líneas y `Ctrl+C` copia esa selección (o la línea seleccionada
  por número con click en el gutter). `↑`/`↓` mueven la selección de
  línea y `Esc` la limpia. La selección de texto usa el modelo nativo de
  BamboUI: los nodos de código son `text_selectable(true)` y el texto se
  extrae con los runs de sintaxis incluidos.
- **Virtualización:** las filas se construyen en una ventana alrededor del
  offset de scroll con overscan de 24 filas; el viewport se marca
  `virtualized(virtual_row_height = línea)` para reconstruir la ventana
  cuando el scroll sale del span. El scroll horizontal recorre las líneas
  largas con barra propia.
- **Solo lectura:** en modo diff no se adjuntan los handlers de teclado/
  puntero del editor editable; `set_editor_text`, undo/redo, cut/paste y
  cualquier API de edición devuelven falso.

## Anatomía interna (componente-app)

```text
logic/buffer/        piece-table (original + add buffer, undo por inversión)
                     line-index incremental, revision + rango sucio por edit
logic/selection/     selección propia (anchor/focus, multi-cursor futuro)
logic/movement/      motions: palabra/línea/página con goal column
logic/history/       undo/redo con coalescing de tecleo y borrado
logic/syntax_client/ tree-sitter incremental (ts_tree_edit + reparse)
logic/diff/          modelo de datos, motor LCS/tokens, parser de parches,
                     estado de filas/piegues y resaltado por lado
logic/decorations/   contrato común + registry + una carpeta por decoración
  highlight/         highlights.scm -> runs por línea (captura -> token de tema)
  indent_guides/     modelo whitespace (estilo Innerta): columna visual del
                     prefijo real medida en la fuente del editor (tab = unidad
                     renderizada, espacios = unidad inferida del archivo),
                     líneas en blanco heredan el mínimo vecino; conteo
                     ceil(columna/unidad), guías en columnas múltiplo de la unidad
  folds/             folds.scm (@fold) -> chevron en el gutter
  bracket_match/     pareja de brackets del config alrededor del caret
  word_highlight/    ocurrencias de la palabra bajo el caret en la ventana
ui/viewport/         líneas visibles + gutter + spacers (virtualización)
ui/diff/             visor diff: filas virtualizadas, gutter, cabeceras,
                     pliegues y selección
ui/input/            teclado/char/puntero → comandos del buffer
```

Reglas que hacen esto eficiente y mantenible:

- **Una decoración = un folder = una query (o config) + un painter de datos.**
  El registry solo instancia las que el provider alimenta. Añadir una es un
  folder nuevo y una línea en el registry; nada más la conoce. Las
  decoraciones pintan como datos (`LineDecor`: runs, rects, vlines, sufijo de
  gutter) y el viewport las convierte a Elements recortados por su clip.
- **Invalidación incremental**: cada edit bumpa la revision y declara su
  rango sucio; el árbol se re-parsea con `ts_tree_edit` y cada decoración
  solo recalcula si su rango cacheado se solapa.
- **Selección propia, no global**: anchor/focus por documento, bandas
  recortadas al viewport de la tab por construcción del layout. Nada de
  selección del frame: sin parpadeo ni escapes del contenedor.
- **Virtualización**: solo se construyen las líneas de la ventana
  (±40 de overscan, 140 máx.) con spacers de altura exacta; el host del
  scroll reconstruye la ventana al salir del overscan declarado
  (`virtual_overscan_rows`, 24 en el editor; default 12 en el motor).

## Foco y eventos

La raíz del editor es una **superficie enfocable** (`Element::focusable()`):
un press le da el foco de teclado (por `key()`), y key/char/puntero llegan a
sus handlers antes que a los campos de texto del host. Ver la guía
[Crear un componente](creating-a-component.md) §«Componentes que son apps
completas».

## Animaciones enlazadas

- Rol `caret` → clip `code_editor/state/caret` (consumido por el componente/host con `ui.components().animation()`).
- Rol `caret_line` → clip `code_editor/state/caret_line` (consumido por el componente/host con `ui.components().animation()`).
- Rol `caret_loop` → clip `code_editor/loop/caret_pulse` (consumido por el componente/host con `ui.components().animation()`).
- Rol `enter` → clip `code_editor/enter/editor_reveal` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
- [Superficies y foco](../guides/events.md)
