---
title: "Entrada IME (Input Method Editor)"
group: guides
order: 52
summary: "Soporte IME modular y data-driven en BamboUI: servicio de composición, contrato ImeBackend, backend IBus real (D-Bus/GIO) y preparados XIM/Windows/macOS, preedit inline con tokens del tema, integración con input/multilineinput/code_editor/terminal, configuración JSON/env y pruebas."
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

> 🌐 [Read in English](../../en/guides/input-ime.md)

# Entrada IME (Input Method Editor)

BamboUI trae un subsistema IME (`bamboo::ime`) para escribir con métodos de
entrada que componen texto antes de confirmarlo: chino, japonés, coreano,
vietnamita, teclados muertos, emoji, etc. La regla de diseño es la misma que
en el resto del toolkit:

- **El núcleo no conoce protocolos de plataforma.** Los backends traducen
  IBus/XIM/IMM32/`NSTextInputClient` a un contrato común (`ImeBackend`) y a
  eventos `ImeEvent`; el servicio (`ImeService`) y los componentes solo ven
  esos tipos.
- **Todo es data-driven.** Backend, tiempos, cliente IBus, orden de
  auto-detección y opciones de preedit salen de `ImeConfig` (JSON y/o
  variables `BAMBOO_IME*`). Los colores y estilos de composición salen de
  tokens de `Theme`.
- **Sin composición, el tecleo normal es idéntico a siempre.** El servicio
  solo intercepta cuando hay un cliente IME enfocado y el backend declara
  consumir la tecla; `ime.enabled = false` o el backend `none` dejan el
  camino de teclado intacto.

## Arquitectura

| Pieza | Fichero | Responsabilidad |
| --- | --- | --- |
| Tipos y contratos | `include/bamboo/ime/ImeTypes.hpp` | `ImeEvent`, `ImeEventType`, `ImePreedit`, `ImeSurroundingText`, `ImeRect`, `ImeKeyEvent`, `ImeKeyResult`, `ImeCandidateList`, `ImeCapabilities`, `ImeBackendState`. |
| Configuración | `include/bamboo/ime/ImeConfig.hpp`, `src/ime/config.cpp` | `ImeConfig` con defaults nombrados en `bamboo::ime::defaults`, parser JSON estricto, overrides de entorno y `validate()`. |
| Contrato de backend | `include/bamboo/ime/ImeBackend.hpp` | Interfaz `ImeBackend` y registro/fábrica `ImeBackendRegistry` (`register_backend`, `create`, `resolve`). |
| IBus (Linux, D-Bus/GIO) | `include/bamboo/ime/IbusImeBackend.hpp`, `src/ime/ibus_backend.cpp` | Cliente real de `org.freedesktop.IBus`: conexión al bus privado, `InputContext`, señales y métodos; compilación opcional con `gio-2.0`. |
| XIM (X11, preparado) | `include/bamboo/ime/XimImeBackend.hpp`, `src/ime/xim_backend.cpp` | `XOpenIM`/`XCreateIC` por símbolos dinámicos de Xlib; hook `filter_x11_event`/`lookup_utf8` para hosts que posean el bucle X11. |
| Windows / macOS | `src/ime/windows_backend.cpp`, `src/ime/macos_backend.mm` | IMM32 y `NSTextInputClient`, detrás de `#ifdef` y añadidos a CMake solo en su plataforma. |
| Fake determinista | `include/bamboo/ime/FakeImeBackend.hpp`, `src/ime/fake_backend.cpp` | Backend en proceso para tests y demos headless (inyección de preedit/commit/candidatos y contadores de llamadas). |
| Servicio | `include/bamboo/ime/ImeService.hpp`, `src/ime/service.cpp` | Máquina de estados de composición, foco entre clientes, reglas de teclado, callbacks de app/cliente, candidatos y contexto. |
| Texto/edición | `include/bamboo/ime/ImeText.hpp`, `src/ime/text.cpp` | UTF-8, `ImeEditableState`, commit/delete_surrounding, undo/redo con coalescing, `ImeEditHistory`, aplicación al nodo del frame. |
| Teclado | `include/bamboo/ime/ImeKeyMap.hpp`, `src/ime/keymap.cpp` | GLFW key → keysym X11 (tabla + `XkbKeycodeToKeysym` si hay `Display*`), mods GLFW → máscara IBus. |
| Host | `src/core/app.cpp` | `Ui::ime()`, enrutado de teclas/caracteres antes de atajos globales, foco de editables/superficies, rect del caret y texto circundante, `poll()` del servicio. |
| Render | `src/render/renderer.cpp`, `components/code_editor/ui/viewport/viewport.cpp` | Preedit inline: el renderer compone el texto del nodo editable; el editor de código inserta el run de preedit en la línea del caret. |
| Tema | `include/bamboo/ui/theme.hpp`, `src/ui/theme.cpp` | Tokens `ime_preedit`, `ime_preedit_underline`, `ime_preedit_background`, `ime_preedit_selection`, `ime_candidate_*`. |

### Flujo de eventos

```text
 GLFW key/char/focus  ──▶ AppState (src/core/app.cpp)
      │  key                    │  focus_editable / focus_surface
      │                         ▼
      │                  ImeService::focus_client(id, callbacks)
      │                         │ FocusIn / FocusOut / Reset
      │                         ▼
      │                  ImeBackend (IBus / XIM / fake / none)
      │                         │  hilo worker GDBus (IBus) → cola mutex
      │                         │  wake callback (glfwPostEmptyEvent)
      ▼                         ▼
 ImeService::process_key_event   ImeService::poll()
      │  backend->ProcessKeyEvent      │ dispatch_event(ImeEvent)
      │  true → handled + suppress     ├─ PreeditUpdate/Clear → callbacks cliente/app
      │  false → host normal           ├─ Commit → cliente (inserta en buffer) + app
      │  composing: Escape cancela     ├─ DeleteSurroundingText → cliente
      │  printable no manejado se tira ├─ ForwardKeyEvent / Reset
      │  nav/edit no manejado → cancela└─ Candidates → estado + callback app
      ▼
 Render: preedit inline (nodo editable o run del code_editor) con tokens del tema
```

El hilo worker de IBus solo hace I/O GDBus, decodifica señales y empuja
`ImeEvent` a una cola protegida por mutex; llama al `wake` del host (en
`App::run`, `glfwPostEmptyEvent`) para que el bucle despierte. Las llamadas
D-Bus (`ProcessKeyEvent`, `FocusIn`, `SetCursorLocation`,
`SetSurroundingText`, `Reset`, `Destroy`) se hacen síncronas con timeout
configurable (`ime.ibus.call_timeout_ms`), de modo que `ProcessKeyEvent`
devuelve sincrónicamente si el motor consumió la tecla. `poll()` drena la cola
sin bloquear en el hilo de UI.

## API pública

```cpp
#include <bamboo/ime/ImeService.hpp>
#include <bamboo/ime/ImeConfig.hpp>
#include <bamboo/ime/ImeText.hpp>

// En cualquier vista/componente con Ui&:
bamboo::ime::ImeService* ime = ui.ime();   // nullptr en hosts headless que no lo enchufan
```

### Configuración

```cpp
bamboo::ime::ImeConfig cfg;
std::string error;

// 1) defaults nombrados (bamboo::ime::defaults)
cfg = bamboo::ime::ImeConfig::defaults();

// 2) JSON: {"ime": { ... }} o el objeto ime directo, con validación estricta
bool ok = bamboo::ime::ImeConfig::from_file("ime.json", cfg, &error);
if (!ok) std::fprintf(stderr, "ime: %s\n", error.c_str());

// 3) entorno: BAMBOO_IME_CONFIG (si existe) + overrides BAMBOO_IME_*
ok = bamboo::ime::ImeConfig::load_from_env(cfg, &error);
```

Esquema JSON (claves desconocidas o tipos/valores inválidos fallan con
mensaje):

| Clave | Tipo | Default | Qué hace |
| --- | --- | --- | --- |
| `ime.enabled` | boolean | `true` | Interruptor maestro. `false` no altera el teclado normal y usa backend `none`. |
| `ime.backend` | string (`[a-z][a-z0-9_]*`) | `"auto"` | Backend pedido: `auto`, `ibus`, `xim`, `fake`, `none` (y `windows`/`macos` en su plataforma). Un nombre desconocido o no disponible hace fallback a `auto`/`none` con aviso en log. |
| `ime.auto_order` | array de strings | `["ibus","xim","windows","macos","none"]` | Orden de auto-detección; `auto` no puede aparecer aquí. |
| `ime.max_surrounding_chars` | number | `4000` | Tamaño máximo del texto circundante enviado al IME (0 = sin límite). |
| `ime.ibus.address` | string | `""` | Dirección D-Bus explícita; vacío = descubrir (`IBUS_ADDRESS`, `~/.config/ibus/bus/<machine-id>-unix-<display>`, bus de sesión). |
| `ime.ibus.service_name` | string | `"org.freedesktop.IBus"` | Nombre D-Bus del servicio IBus. |
| `ime.ibus.object_path` | string (empieza por `/`) | `"/org/freedesktop/IBus"` | Ruta del objeto raíz de IBus. |
| `ime.ibus.client_name` | string | `"BambooUI"` | `client_name` pasado a `CreateInputContext`. |
| `ime.ibus.connect_timeout_ms` | number (1..10000) | `500` | Timeout de conexión/creación de contexto. |
| `ime.ibus.call_timeout_ms` | number (1..10000) | `100` | Timeout de llamadas D-Bus síncronas. |
| `ime.preedit.visible` | boolean | `true` | Muestra el preedit inline; si es `false` la composición se procesa pero no se dibuja. |
| `ime.preedit.underline` | boolean | `true` | Subraya el texto en composición. |

Variables de entorno (se aplican en `apply_env()`; ver también
[Variables de entorno](../reference/environment-variables.md)):

| Variable | Equivalente |
| --- | --- |
| `BAMBOO_IME_CONFIG` | Ruta de un JSON que se carga antes de los overrides. |
| `BAMBOO_IME` | `enabled` (`1/true/on/yes` vs `0/false/off/no`). |
| `BAMBOO_IME_BACKEND` | `backend`. |
| `BAMBOO_IME_AUTO_ORDER` | Lista separada por comas de `auto_order`. |
| `BAMBOO_IME_IBUS_ADDRESS` | `ibus.address`. |
| `BAMBOO_IME_IBUS_SERVICE_NAME` / `BAMBOO_IME_IBUS_OBJECT_PATH` / `BAMBOO_IME_IBUS_CLIENT_NAME` | Campos homónimos de `ime.ibus`. |
| `BAMBOO_IME_IBUS_CONNECT_TIMEOUT_MS` / `BAMBOO_IME_IBUS_CALL_TIMEOUT_MS` | Timeouts IBus. |
| `BAMBOO_IME_PREEDIT_VISIBLE` / `BAMBOO_IME_PREEDIT_UNDERLINE` | Flags de `ime.preedit`. |
| `BAMBOO_IME_MAX_SURROUNDING_CHARS` | `max_surrounding_chars`. |
| `BAMBOO_IME_TRACE` | Diagnóstico: imprime en nivel trace cada señal IBus recibida (y errores de llamadas). |

CMake detecta `gio-2.0` con `pkg-config` como dependencia **opcional**
(`BAMBOO_IME_IBUS=ON` por defecto). Si no está, el resto compila y el backend
`ibus` responde `available() == false` / error claro en `start()`.

### Servicio y callbacks

```cpp
bamboo::ime::ImeService& svc = *ui.ime();  // o creado por el host
svc.set_on_event([](const bamboo::ime::ImeEvent& e) { /* telemetría */ });
svc.set_on_commit([](std::string_view text) { /* texto confirmado */ });
svc.set_on_preedit([](const bamboo::ime::ImePreedit& p) { /* composición */ });
svc.set_on_candidates([](const bamboo::ime::ImeCandidateList& c) {
    // c.visible, c.cursor, c.page_size, c.candidates[i].{text,label}
});
```

`ImeService` expone además:

- `configure(cfg)`, `start(host)`, `stop()`, `started()`, `enabled()`.
- `backend()`, `backend_name()`, `backend_state()`, `capabilities()`,
  `fake_backend()` / `ibus_backend()` (accesos tipados sin RTTI entre `.so`).
- `focus_client(id, ImeClientCallbacks)`, `blur_client()`, `has_client()`,
  `active_client()`.
- `set_cursor_rect(ImeRect)`, `set_candidate_rect(ImeRect)`,
  `set_surrounding_text(ImeSurroundingText)`, `cursor_rect()`,
  `candidate_rect()`, `surrounding_text()`.
- `process_key_event(ImeKeyEvent) -> ImeKeyResult`, `cancel_composition()`,
  `reset()`, `poll()`, `dispatch_event(ImeEvent)`.
- Estado: `composing()`, `has_preedit()`, `preedit()`, `preedit_for(id)`,
  `candidates()`, `candidate_list_visible()`.

`ImePreedit` usa **offsets de byte UTF-8** (`cursor`, `selection_start`,
`selection_end`) dentro de `text`. `ImeSurroundingText` también usa bytes
UTF-8 para `cursor`/`anchor`; los backends traducen a caracteres cuando el
protocolo lo pide (IBus). Los offsets de `DeleteSurroundingText(offset,
n_chars)` sí son caracteres Unicode, como en IBus: `offset` negativo indica
antes del caret.

### Reglas de teclado durante la composición

`ImeService::process_key_event`:

1. Sin cliente enfocado, sin backend iniciado o con `enabled=false` → no
   consume nada.
2. Con preedit activo y `Escape` (press) → cancela la composición
   (`backend->reset()`), limpia el preedit y consume la tecla; el campo no
   pierde el foco.
3. Envía la tecla al backend (`ProcessKeyEvent` en IBus). Si la consume,
   devuelve `handled=true, suppress_text=true`: no se inserta el carácter
   crudo de GLFW, no corren atajos globales ni shortcuts del editor.
4. Si no la consume y hay composición:
   - una tecla imprimible se descarta (nunca se inserta cruda mientras se
     compone);
   - `Backspace`, `Delete`, flechas, `Home/End`, `PageUp/Down`, `Enter` y
     `Tab` cancelan la composición y se devuelven **no manejadas** para que
     el editor las aplique;
   - cualquier otra tecla se consume para no filtrar atajos durante la
     composición.
5. Sin composición y sin captura del backend → devuelve no manejada y el
   host sigue su camino normal.

En `App::run` el enrutado IME ocurre antes de los hooks globales de teclado,
de las superficies enfocables y del manejo de edición, justo después de
F12/hot-reload/autoscroll. El callback `glfwSetCharCallback` ignora
caracteres crudos mientras `composing()`.

## Integración con BamboUI

### Campos editables (`input`, `multilineinput`)

`AppState` (`src/core/app.cpp`) mantiene por campo un
`ime::ImeEditableState` (texto, caret, selección, overwrite, historial
undo/redo, preedit). Al enfocar un editable con `ime_enabled`:

- `ImeService::focus_client(clave_del_campo, callbacks)` hace `FocusIn`,
  envía `set_surrounding_text` y `set_cursor_rect`, y registra callbacks.
- `on_preedit` guarda el preedit en el campo y lo copia al nodo con
  `ime_editable_apply_node`; `sync_editable` lo re-escribe tras cada rebuild
  en `NodeImeState` (`node.ime_state`). El renderer (`src/render/renderer.cpp`)
  compone `texto_antes + preedit + texto_después`, pinta el preedit con
  `theme.ime_preedit`, fondo `theme.ime_preedit_background`, subrayado
  `theme.ime_preedit_underline` y selección de preedit
  `theme.ime_preedit_selection`, y coloca el caret en `preedit.cursor`.
- `on_commit` llama a `ime_editable_commit`: respeta selección activa,
  reemplaza el siguiente codepoint en modo overwrite (`Insert` lo conmuta),
  convierte `\n`/`\t` en espacio en campos de una línea, conserva saltos en
  multilínea, registra undo con token de coalescing `"ime"` y avisa con
  `on_text_change`. `Ctrl+Z`/`Ctrl+Shift+Z`/`Ctrl+Y` deshacen/rehacen también
  los commits IME (y el tecleo normal, que coalesce con token `"type"`/`"erase"`).
- `on_delete_surrounding` borra `n_chars` caracteres a `offset_chars` del
  caret con `ime_editable_delete_surrounding`.
- Al cambiar de campo o perder foco (`blur_editing`, `clear_surface_focus`,
  `Escape` sin composición, cambio de foco de ventana) el servicio hace
  `Reset`/`FocusOut`, limpia el preedit y los campos desafectados lo borran en
  el siguiente rebuild. Al redimensionar/mover caret/scroll se recalcula
  `SetCursorLocation` y `SetSurroundingText`.

El prop `ime_enabled` (boolean, default `true`) existe en `input`,
`multilineinput`, `code_editor` y `terminal`; `false` deja el campo/superficie
sin cliente IME y el teclado normal intacto. También está
`Element::ime_enabled(bool)`.

### `code_editor`

El root del editor es una superficie enfocable con:
`on_ime_commit`, `on_ime_delete_surrounding`, `on_ime_reset`,
`on_ime_cursor_rect` y `on_ime_surrounding_text`. El commit reemplaza la
selección con `EditRecord` + `UndoStack` (el `UndoStack` ya coalesce inserciones
consecutivas), `delete_surrounding` borra por offsets de carácter con undo, y
los proveedores de contexto alimentan `SetCursorLocation`/`SetSurroundingText`.
El preedit se dibuja en la línea del caret insertando un run con
`Theme::ime_preedit`, subrayado y fondo `Theme::ime_preedit_background` en
`components/code_editor/ui/viewport/viewport.cpp`; el caret se desplaza al
cursor del preedit. El teclado normal (`on_key`/`on_char`) no cambia cuando no
hay composición.

### `terminal`

`terminal` acepta commit IME (decodifica UTF-8 y lo entrega a libvterm como
texto tecleado) y expone `ime_enabled`. No dibuja preedit inline ni soporta
`delete_surrounding` (devuelve `false`): es integración de commit, declarada
así en la matriz de límites.

### Superficies personalizadas

Cualquier componente enfocable puede usar los mutadores de `Element`:

```cpp
Element surface = div().key("mi_campo").focusable().ime_enabled(true);
surface.on_ime_commit([](std::string_view utf8) { /* insertar texto */ });
surface.on_ime_delete_surrounding([](int offset, int n) -> bool {
    return borrar_alrededor(offset, n);
});
surface.on_ime_reset([] { /* cancelar estado local */ });
surface.on_ime_cursor_rect([](float& x, float& y, float& w, float& h) -> bool {
    x = ...; y = ...; w = 1.0f; h = 18.0f; return true;
});
surface.on_ime_surrounding_text([](std::string& text, uint32_t& cursor,
                                   uint32_t& anchor) -> bool {
    text = ...; cursor = ...; anchor = ...; return true;
});
```

Para pintar preedit fuera de los editables estándar, el componente puede
leer `ui.ime()->preedit_for(key)` en su build (como hace `code_editor`) o
escribir el nodo con `Element::ime_preedit(texto, cursor, underline)` /
`clear_ime_preedit()` y los campos de `NodeImeState` (`node.ime_state`).

## Tema: estilos de composición

Nada de colores literales en el preedit; `Theme` añade:

| Token | Uso |
| --- | --- |
| `ime_preedit` | Color del texto en composición y caret de preedit. |
| `ime_preedit_underline` | Color del subrayado de composición. |
| `ime_preedit_background` | Fondo suave del tramo en composición (también run del `code_editor`). |
| `ime_preedit_selection` | Fondo de la selección interna del preedit. |
| `ime_candidate_background` / `ime_candidate_text` / `ime_candidate_selected` | Paleta de candidatos expuesta por el servicio (lista `candidates()`/`on_candidates`; el core no pinta aún una ventana de candidatos). |

Los valores por defecto en `Theme::dark()`/`Theme::light()` derivan de
`primary`/`fg`/`surface_alt`; un tema propio puede sobrescribirlos con
`Theme::set()`.

## Backends: contrato, registro y estado real

### Contrato `ImeBackend`

```cpp
class ImeBackend {
public:
    virtual std::string_view name() const = 0;
    virtual bool available() const = 0;
    virtual bool start(const ImeConfig&, const ImeHostContext&, std::string* error) = 0;
    virtual void stop() = 0;
    virtual bool started() const = 0;
    virtual ImeBackendState state() const = 0;
    virtual ImeCapabilities capabilities() const = 0;
    virtual void focus_in() = 0;
    virtual void focus_out() = 0;
    virtual void reset() = 0;
    virtual bool process_key_event(const ImeKeyEvent&) = 0; // true = consumida
    virtual void set_cursor_rect(const ImeRect&) = 0;
    virtual void set_surrounding_text(const ImeSurroundingText&) = 0;
    virtual void set_capabilities(const ImeCapabilities&) = 0;
    virtual void poll(std::vector<ImeEvent>& out) = 0; // no bloqueante
    virtual void set_wake_callback(WakeCallback) {}
};
```

`ImeBackendRegistry::resolve(config, &error, &used_fallback)`:
- `backend == "auto"`: prueba `auto_order` en orden y devuelve el primero
  disponible; si ninguno, `none`.
- backend explícito desconocido o no disponible: rellena `error`, pone
  `used_fallback=true`, registra `BAMBOO_WARN` y cae a `auto` (excluyendo el
  que falló si `start()` falla) o `none`.
- `none` siempre está disponible y no hace nada; `fake` es siempre disponible
  y determinista.

### Matriz de soporte y estado honesto

| Backend | Plataforma | Estado | Probado en este host |
| --- | --- | --- | --- |
| `ibus` | Linux/X11 (D-Bus privado IBus, `gio-2.0`) | Implementación real: `CreateInputContext`, `SetCapabilities`, `FocusIn/Out`, `Reset`, `SetCursorLocation`, `SetSurroundingText` (variante `IBusText` serializada), `ProcessKeyEvent`, señales `CommitText`, `UpdatePreeditText`/`UpdatePreeditTextWithMode`, `ShowPreeditText`, `HidePreeditText`, `DeleteSurroundingText`, `ForwardKeyEvent`, `UpdateLookupTable`/`HideLookupTable`, `Destroy`. | **Sí** (conexión, creación real de `InputContext`, focus in/out, cursor, surrounding, key, reset, destroy sin caídas). El host tiene IBus 1.5.29 con motor XKB `xkb:us::eng` e `ibus-engine-simple`, **sin motor de composición** instalado: no se pudieron observar `CommitText`/`UpdatePreeditText` reales de un motor; su decodificación y la máquina de estados se cubren con el backend `fake`. Se detectó que IBus 1.5.29 cae si `SetSurroundingText` recibe un string plano con contexto enfocado; el backend envía el `IBusText` serializado correcto. |
| `xim` | Linux/X11 | Preparado: abre IM/IC con `XOpenIM`/`XCreateIC` por `dlopen` de libX11, focus, y hooks `filter_x11_event(XEvent*)`/`lookup_utf8(XKeyEvent*)`. **No se activa en `auto`** salvo `BAMBOO_IME_XIM_FORCE=1` y `DISPLAY`: GLFW es dueño del bucle de eventos X11 y no expone los `XEvent` antes de traducirlos, así que `XFilterEvent` no puede intercalarse sin parchear/forkear GLFW; `process_key_event` devuelve `false`. | Compilado; no probado con un servidor XIM real (no hay integración de filtro con GLFW). |
| `windows` | Windows | Estructura IMM32 real (`ImmAssociateContextEx`, `ImmGetContext`, `ImmSetCompositionWindow`, `ImmSetCandidateWindow`, cancelación `ImmNotifyIME`); el WndProc de la app debe traducir `WM_IME_*` a eventos/commit (GLFW no los expone). | **No probado en este host Linux**; fichero añadido a CMake solo en `WIN32`. |
| `macos` | macOS | Estructura `NSTextInputClient`: adjunta el `NSView` del host a `NSTextInputContext` y expone `push_commit`/`push_preedit` para que la vista implemente `setMarkedText:`/`insertText:` y reenvíe `interpretKeyEvents:`. | **No probado en este host Linux**; `src/ime/macos_backend.mm` solo se compila en Apple. |
| `fake` | Cualquiera | Implementación completa para tests/demos headless: inyección de preedit (con cursor/selección), commit, delete_surrounding, forward_key, reset, candidatos; registra teclas, focus, rect, surrounding; controla la respuesta a teclas. | **Sí**, cubierto por `bamboo_ime_tests`. |
| `none` | Cualquiera | No-op; usado con `enabled=false` o como fallback. | **Sí** en tests. |

### Escribir un backend nuevo

1. Implementa `ImeBackend` en `src/ime/<nombre>_backend.cpp` (y su cabecera
   pública si el host necesita acceso tipado).
2. Si necesita hilo propio, solo debe enlazar eventos en una cola con mutex,
   llamar al `wake` al enqueue y drenar en `poll()`.
3. Registra la fábrica en `ImeBackendRegistry::register_backend("nombre",
   [](const ImeConfig&) { ... })` (los built-ins se registran en
   `src/ime/backend_registry.cpp`); añádelo a `auto_order` por config si
   quieres auto-detección. El núcleo, `ImeService` y los componentes no se
   tocan.
4. Añade pruebas con `FakeImeBackend` o con un servidor D-Bus de prueba.

## Pruebas

`tests/ime_test.cpp` → target `bamboo_ime_tests` (ctest `ime`):

- parseo/validación JSON, defaults nombrados, overrides de entorno, claves
  desconocidas y rangos;
- registro de backends, `auto`, desconocido y fallback a `none`; `enabled=false`
  no altera el manejo de teclas;
- contrato del backend `fake`: focus in/out, cursor rect, surrounding text,
  preedit con cursor/selección, candidatos, commit, delete_surrounding,
  forward_key, reset;
- máquina de estados: Escape cancela y se consume, imprimible no manejado se
  descarta durante composición, navegación/backspace no manejados cancelan y
  pasan al editor, cambio de campo resetea y reenfoca, blur limpia;
- helpers de texto: UTF-8 byte/carácter, commit con selección/overwrite/
  multilínea, undo/redo y coalescing, delete_surrounding con offsets
  positivos/negativos, surrounding con truncado;
- integración headless real con `input`/`multilineinput` (props
  `ime_enabled`, preedit en `NodeImeState`/árbol, commit/undo/redo/selección/
  overwrite compartidos con `AppState`) y con `code_editor` (run de preedit
  inline en el árbol con color/underline del tema, commit/undo/redo, selección,
  delete_surrounding, `on_char` normal, cursor rect y surrounding);
- smoke IBus real: si el bus y la compilación están disponibles crea contexto,
  hace focus in, cursor, surrounding, tecla, focus out y stop; si no, imprime
  `SKIP` documentado.

```bash
cmake --build build -j2
ctest --test-dir build --output-on-failure
./build/bamboo_ime_tests
```

## Límites conocidos

- **IBus sin motor de composición en este host**: el camino real de señales
  `CommitText`/preedit no se pudo disparar con un motor instalado; queda
  cubierto por decodificación implementada + backend `fake` en tests.
- **Candidatos**: `UpdateLookupTable` se parsea a `ImeCandidateList` y se
  expone por `candidates()`/`on_candidates()`, pero BamboUI no pinta una
  ventana de candidatos propia; `candidate_rect` está en el contrato para que
  la app la coloque.
- **XIM**: módulo preparado pero no enganchado al bucle de GLFW; no se usa en
  `auto` sin `BAMBOO_IME_XIM_FORCE`.
- **Windows/macOS**: implementación preparada y no compilada/probada en este
  host Linux; requieren el WndProc/`NSTextInputClient` del host para traducir
  la composición nativa.
- **`terminal`**: solo commit; sin preedit inline ni delete_surrounding.
- **Preedit en `input` de una línea**: el renderer dibuja el preedit inline en
  la línea, pero el ancho intrínseco del nodo y el scroll horizontal se miden
  sobre el texto confirmado; composiciones muy largas pueden recortarse en el
  borde del viewport hasta el commit. En `code_editor` el preedit participa en
  la línea pintada.
- **IBus `SetCursorLocation`**: se envían coordenadas de pantalla aproximadas
  (origen de ventana + rect lógico escalado); suficiente para paneles/candidatos
  en X11, no pretende paridad exacta con GTK.

## Siguientes pasos

- [Eventos e input](events.md) — orden de teclado, foco y superficies.
- [Texto](text.md) — nodo de texto, runs y medición.
- [Estado](state.md) — `Ui::state()` y estado que sobrevive al rebuild.
- [Variables de entorno](../reference/environment-variables.md) — tabla
  completa de `BAMBOO_IME*`.
