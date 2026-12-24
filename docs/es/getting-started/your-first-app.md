---
title: "Tu primera app"
group: start
order: 40
summary: "Tutorial paso a paso: un contador con slider y switch controlados desde Ui::state(), el patrón real de examples/text/cards."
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

> 🌐 [Read in English](../../en/getting-started/your-first-app.md)

# Tu primera app

Vamos a construir una ventana pequeña que hace tres cosas de verdad:

- muestra un contador y un botón para incrementarlo;
- refleja el contador en un slider (mover el slider cambia el volumen);
- tiene un switch «Compacto» controlado, como en la card de switch del ejemplo, que cambia el tamaño del título.

Ejercita a propósito las tres ideas que más vas a usar: **la vista es una función**, **el estado vive fuera de la vista** y **los controles son controlados** (reportan el siguiente valor; no se voltean solos).

## 1. La ventana

Igual que el quick start, sin reload ni flags:

```cpp
#include <bamboo/bamboo.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>

using namespace bamboo;

Element view(Ui& ui); // la construimos abajo

int main() {
    WindowOptions options;
    options.title = "Contador";
    options.width = 480;
    options.height = 320;
    return App::run(options, Theme::dark(), view);
}
```

## 2. Lee el estado y pinta el contador

`Ui::state()` es un almacén del host tipado por clave. Lo que guardes ahí sobrevive a un rebuild y a un hot-reload (ver [Estado](../guides/state.md)):

```cpp
Element view(Ui& ui) {
    const Theme& t = ui.theme();
    const int count = ui.state().get_int("count", 0);
    const float volume = ui.state().get_float("volume", 40.0f);
    const bool compact = ui.state().get_bool("compact", false);

    Element root = ui.components().create(
        "base", ui, Props{}.set("padding", 24.0).set("gap", 12.0));

    Element title = ui.components().create(
        "text", ui,
        Props{}.set("value", "Contador: " + std::to_string(count))
               .set("size", compact ? 20.0 : 28.0));
    title.text_color(t.fg);
    root.child(title);
```

Fíjate en la disciplina: **primero se lee el estado, después se construye**. Todo lo que la vista muestra deriva de esas lecturas en este mismo frame.

## 3. El botón escribe estado

Un botón del registro es un `Element` como cualquier otro; le adjuntas `on_click` y dentro escribes estado. La escritura repinta sola (el host se suscribe a cambios de `State`):

```cpp
    Element inc = ui.components().create(
        "button", ui, Props{}.set("value", "+1").set("compact", true));
    inc.on_click([&ui] {
        const int next = ui.state().get_int("count", 0) + 1;
        ui.state().set_int("count", next);
        ui.state().set_float("volume", float(next));
    });
    root.child(inc);
```

## 4. El slider, controlado

El slider tipado acepta un callback `on_change(float)`. No guarda su valor: cada build recibe `value` y debe reflejarlo. Es exactamente el patrón de `examples/text/cards/sliders.cpp`:

```cpp
    slider::SliderProps vol;
    vol.value = volume;
    vol.min = 0.0f;
    vol.max = 100.0f;
    vol.step = 1.0f;
    vol.width = 260.0f;
    vol.on_change = [&ui](float next) { ui.state().set_float("volume", next); };
    root.child(slider::build(vol));
```

Si olvidaras el callback, el thumb volvería a su sitio en el siguiente frame: el control no recuerda porque la vista manda.

## 5. El switch, controlado (y animado)

Con el switch pasa lo mismo, y además está la animación: el clip de estado solo se desplaza si el siguiente build trae un `checked` distinto. Es el patrón literal de `examples/text/cards/switch.cpp`:

```cpp
    Element row = div().flex().items_center().gap(8.0f);
    toggle::SwitchProps sw;
    sw.checked = compact;
    sw.on_change = [&ui](bool next) { ui.state().set_bool("compact", next); };
    // build(props, ui): la versión consciente de Ui reproduce el clip de estado.
    row.child(toggle::build(sw, ui));
    row.child(ui.components().create(
        "text", ui, Props{}.set("value", "Compacto").set("size", 14.0)));
    root.child(row);
    return root;
}
```

Sin el `ui` en `build`, el thumb se coloca en su valor final sin viajar. Con `ui`, el host reconstruye mientras el clip viaja (ver [Animaciones](../guides/animations.md)).

## 6. Compílalo y juégalo

Guarda el fichero como una app más del árbol (o sustituye el main de un ejemplo) y compila como siempre: `cmake --build build -j8`. Prueba tres cosas:

1. Pulsa «+1»: suben contador y slider a la vez, porque el botón escribe ambas claves.
2. Arrastra el slider: el contador no cambia (es otra clave); mueve el volumen de verdad.
3. Activa «Compacto»: el título encoge y el thumb del switch viaja en vez de teletransportarse.

## Errores típicos

- **Estado en un static** — funcionará hasta el primer hot-reload, donde morirá con el módulo. Usa el estado del host.
- **El switch no se mueve** — casi siempre es un callback que no escribe estado, o un `build` sin `Ui`.
- **El texto no cambia** — el texto se construye con el valor leído en este frame; si la clave de lectura y la de escritura no coinciden, no hay cambio que pintar.

## Siguientes pasos

- [Layout](../guides/layout.md) — componer filas y columnas con intención.
- [Estado](../guides/state.md) — por qué el estado vive en el host.
- [Índice de componentes](../components/README.md) — el resto de piezas.
