---
title: "WebView embebido"
group: guides
order: 170
summary: "Páginas web del sistema dentro de la ventana de BamboUI (WebKitGTK en Linux): show_webview desde Ui, scripts de arranque y mensajes ipc.postMessage de vuelta a C++."
---

# WebView embebido

Algunas pantallas son, honestamente, web: un login de Discord, un captcha, una
página de pago. BamboUI puede alojar la página **del propio sistema** dentro
de su ventana — WebKitGTK en Linux — sin empaquetar un navegador. La app dice
qué cargar y escucha lo que la página publica; el resto (plomería GTK) es del
core.

## Disponibilidad: opcional por diseño

`webview::available()` dice si este build puede crear vistas. Sin
toolkit, todo lo demás devuelve falso/no-op y la app sigue corriendo: la UI
nativa no depende de que haya webview. La detección pasa en build time
(`cmake/Dependencies.cmake` busca webkit2gtk-4.1 y gtk+-3.0); no hay una
bandera que fuerce el webview en un binario que no lo enlazó.

## Mostrar una página

Desde la vista, con `Ui`:

```cpp
webview::Options page;
page.url = "https://discord.com/login";
page.x = 0; page.y = 0; page.width = 480; page.height = 640; // px lógicos
page.on_message = [&ui](std::string_view msg) {
    ui.state().set_string("discord_token", std::string(msg));
};
bool shown = ui.show_webview(page);   // false si el host no tiene toolkit
```

Diagnóstico útil si una página sale en blanco: la captura de snapshot por
entorno existe precisamente para eso (`BAMBOO_WEBVIEW_SNAPSHOT`, ver
[Variables de entorno](../reference/environment-variables.md)).

## Hablar con la página

- **La página publica, C++ escucha.** Desde JS, la página llama a
  `window.ipc.postMessage(texto)` y tu `on_message` lo recibe como
  string_view, en el hilo de UI.
- **C++ inyecta al arrancar.** `Options::script` corre al inicio del
  documento, antes que los scripts de la propia página: es el sitio del
  hand-off de login (observar el login y publicar el token de vuelta).
- **Mover y ajustar.** `ui.set_webview_bounds(x, y, w, h)` reubica la
  vista en px lógicos de la ventana; `ui.hide_webview()` la retira sin
  cerrar la app.

`webview::Options` y el resto de la superficie viven en
`include/bamboo/ui/webview.hpp`; el detalle de implementación está en
`src/core/webview_linux.cpp`.

## Límites

- Es el webview **del sistema operativo**: sin WebKitGTK instalado, no hay
  página, y el código debe degradar con elegancia (por eso todo devuelve
  falso en vez de fallar).
- La inicialización del toolkit corre antes que la ventana y la pila GPU a
  propósito (una vista creada después nunca pinta una página): no intentes
  crear vistas desde un hilo secundario.
- El contrato es texto: postMessage lleva un string, así que cualquier
  estructura viaja serializada por tu cuenta.

## Siguientes pasos

- [Embebido](embedding.md) — la UI nativa dentro de la ventana de otro host.
- [Variables de entorno](../reference/environment-variables.md) — flags de diagnóstico del webview.
