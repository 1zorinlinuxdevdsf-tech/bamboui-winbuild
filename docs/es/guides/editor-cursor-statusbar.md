---
title: "Cursor del editor para status bars"
group: guides
order: 65
summary: "El code_editor entrega la posición del caret y la selección como snapshot y como señal reactiva enlazable; el host decide formato, etiquetas, tema y ubicación sin hardcodear datos ni reconstruir la vista."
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

> 🌐 [Read in English](../../en/guides/editor-cursor-statusbar.md)

# Cursor del editor para status bars

El `code_editor` de BamboUI expone la posición viva del caret para que la app
arme su propio chrome (status bar, inspector, indicador flotante, etc.). La
librería **solo entrega los datos**; el texto, las etiquetas, el idioma, los
colores y el lugar donde se muestran son decisión del host.

## Qué entrega

`EditorCursorPosition` (`include/bamboo/components/code_editor/CodeEditorTypes.hpp`):

| Campo | Unidad | Uso |
| --- | --- | --- |
| `offset` | byte en el buffer | offset exacto del caret (`focus`) |
| `line` | 1-based | número de línea para mostrar (p. ej. `Ln 8`) |
| `column` | 1-based, caracteres Unicode | columna para mostrar (p. ej. `Col 10`); un carácter multi-byte cuenta 1, un tab cuenta 1 |
| `line_index` | 0-based | línea para índices/syntax (`caret_line`) |
| `column_bytes` | 0-based, bytes dentro de la línea | columna para decoraciones/tree-sitter/`SyntaxIssue` |
| `has_selection` | bool | hay selección no vacía |
| `selection_start` / `selection_end` | bytes | rango de la selección (inicio inclusivo, fin exclusivo) |

`line`/`column` son las coordenadas humanas listas para formatear; los campos
0-based/bytes evitan conversiones cuando el host ya trabaja en el espacio del
buffer. No hay ningún texto `"Ln"`/`"Col"` ni formato fijo en BamboUI.

## Snapshot bajo demanda

```cpp
#include <bamboo/components/code_editor/CodeEditorApi.hpp>
using namespace bamboo::code_editor;

EditorCursorPosition pos = cursor_position("code_editor_" + path);
uint32_t offset = pos.offset;
uint32_t line = pos.line;       // 1-based
uint32_t column = pos.column;   // 1-based
```

`cursor_position(name)` devuelve el estado actual aunque el editor todavía no
haya pintado un frame. Las funciones históricas `caret_offset(name)` y
`caret_line(name)` siguen disponibles (offsets y línea 0-based).

## Señal reactiva y binding

Para que el indicador siga al caret sin polling ni lógica en `view()`, el
editor mantiene una celda `Signal<EditorCursorPosition>` por instancia:

```cpp
const Signal<EditorCursorPosition>& sig = cursor_position_signal("editor");
```

La señal se actualiza en cada movimiento de caret, click/drag, edición,
undo/redo y acción de la API del editor (`reveal_offset`, `set_editor_text`,
`insert_editor_text`, `replace_editor_range`, `editor_select_all`, etc.).
Como cualquier `Signal`, se puede usar con cualquier binding retenido
(`bind_text`, `bind_style`, `bind_bounds`) o leer con `sig.get()`.

Atajo para texto con formato del host:

```cpp
Element pos = text("");
bind_cursor_text(pos, "editor", [](const EditorCursorPosition& c) {
    return "Ln " + std::to_string(c.line) + ", Col " + std::to_string(c.column);
});
statusbar.child(pos);
```

`bind_cursor_text` registra un `bind_text` dependiente de la señal: cuando el
caret se mueve solo se re-evalúa el nodo ligado (y se repinta su daño) sin que
la app tenga que guardar estado ni reconstruir la status bar. La señal conserva
su puntero al cerrar y reabrir el editor; si el documento se cierra, el host
decide ocultar el chip o mostrar un placeholder.

## Ejemplo: chip de status bar al estilo BorealChat

La presentación se arma en el host con tokens del tema y el formato que elija
(acá `Ln X, Col Y` con ambos números 1-based):

```cpp
Element chip = div().flex().items_center().gap(4.0f).h(px(22.0f)).px(8.0f)
                   .rounded(ui.theme().radius_sm).bg(colors::transparent);
Element text_pos = text("");
bind_cursor_text(text_pos, editor_name, [](const EditorCursorPosition& c) {
    return "Ln " + std::to_string(c.line) + ", Col " + std::to_string(c.column);
});
text_pos.text_color(ui.theme().fg_muted).font_family("monospace").font_size(12.0f);
chip.child(text_pos);
```

Para estados sin cursor (por ejemplo archivos abiertos pero todavía sin un
editor construido), el host puede guardar un placeholder o combinar la señal
con su propio estado; BamboUI no impone ese comportamiento.

## Semántica y límites

- Línea y columna mostradas son **1-based**; el primer carácter de la primera
  línea es `Ln 1, Col 1`.
- `column` cuenta caracteres Unicode (code points UTF-8) dentro de la línea,
  no columnas visuales de tabuladores ni grapheme clusters. Si el host necesita
  otra unidad, tiene `column_bytes`, `offset`, `selection_start/end` y puede
  convertir con su propia lógica.
- La señal no guarda un historial: siempre refleja el caret actual del editor.
- Los formateadores y etiquetas viven en el host, así que el mismo editor sirve
  para cualquier idioma o estilo de status bar.
