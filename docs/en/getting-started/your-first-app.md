---
title: "Your first app"
group: start
order: 40
summary: "Step-by-step tutorial: a counter with a slider and switch driven from Ui::state(), the real pattern from examples/text/cards."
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

> 🌐 [Leer en español](../../es/getting-started/your-first-app.md)

# Your first app

Let's build a small window that really does three things:

- shows a counter and a button to increment it;
- reflects the counter in a slider (moving the slider changes the volume);
- has a controlled "Compacto" switch, like the switch card in the example, that changes the title size.

It deliberately exercises the three ideas you will use the most: **the view is a function**, **state lives outside the view**, and **controls are controlled** (they report the next value; they do not flip on their own).

## 1. The window

Just like the quick start, without reload or flags:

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

## 2. Read state and paint the counter

`Ui::state()` is a key-typed host store. Whatever you save there survives a rebuild and a hot-reload (see [State](../guides/state.md)):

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

Note the discipline: **read state first, then build**. Everything the view shows derives from those reads in this same frame.

## 3. The button writes state

A registry button is an `Element` like any other; you attach `on_click` and write state inside. The write repaints by itself (the host subscribes to `State` changes):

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

## 4. The slider, controlled

The typed slider accepts an `on_change(float)` callback. It does not store its value: each build receives `value` and must reflect it. This is exactly the pattern in `examples/text/cards/sliders.cpp`:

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

If you forgot the callback, the thumb would return to its place on the next frame: the control does not remember because the view is in charge.

## 5. The switch, controlled (and animated)

The same holds for the switch, and there is also animation: the state clip only travels if the next build brings a different `checked`. It is the literal pattern from `examples/text/cards/switch.cpp`:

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

Without `ui` in `build`, the thumb is placed at its final value without traveling. With `ui`, the host rebuilds while the clip travels (see [Animations](../guides/animations.md)).

## 6. Build it and try it

Save the file as one more app in the tree (or replace an example's main) and build as usual: `cmake --build build -j8`. Try three things:

1. Press "+1": counter and slider go up together, because the button writes both keys.
2. Drag the slider: the counter does not change (it is another key); it really moves the volume.
3. Toggle "Compacto": the title shrinks and the switch thumb travels instead of teleporting.

## Typical mistakes

- **State in a static** — it will work until the first hot-reload, where it dies with the module. Use host state.
- **The switch does not move** — it is almost always a callback that does not write state, or a `build` without `Ui`.
- **The text does not change** — text is built with the value read in this frame; if the read key and the write key do not match, there is no change to paint.

## Next steps

- [Layout](../guides/layout.md) — composing rows and columns with intent.
- [State](../guides/state.md) — why state lives in the host.
- [Component index](../components/README.md) — the rest of the pieces.
