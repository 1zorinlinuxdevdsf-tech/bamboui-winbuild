---
title: "Overlays, menus, and tooltips"
group: guides
order: 80
summary: "Layers above the tree: the modal scrim of overlay, the context menu panel with button rows, the select that unfolds it, and the floating tooltip with delay and Ui::show_overlay."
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

> 🌐 [Leer en español](../../es/guides/overlays-menus-tooltips.md)

# Overlays, menus, and tooltips

Everything floating shares one idea: it lives in a paint layer above the base tree (`index`), wins hit-testing against what is underneath, and its visibility is host state, not component memory.

## The window overlay: Ui::show_overlay

For what does not belong to flow (a global tooltip, a popup anchored to coordinates), the host offers a single active overlay:

```cpp
ui.show_overlay("tooltip", Props{}.set("value", "Hola"), x, y);
ui.hide_overlay();
```

(x, y) is the top-left corner in logical window pixels. The overlay is rebuilt with the rest of the frame: if you read state when building it, it stays fresh without subscriptions.

## Modal with scrim: the overlay component

A modal is two pieces: a scrim that dims the window and a panel centered on top. The `overlay` component builds both and leaves them as separate layers (scrim at 1000, panel at 1001 if you take it out):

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

Three details that make it work:

1. **The scrim goes at the root.** A scrim is only as large as the box that owns it: inside a card it would dim the card. The example adds it as a sibling of the window root surface.
2. **Dimming is not panel opacity.** `OverlayProps::opacity` multiplies only the background; the inner panel stays fully opaque.
3. **Close from outside without swallowing the click.** `dismiss_on_outside` closes if the press falls outside the panel (scrim included) and does not close if it falls on blank space of the panel itself. Buttons call `overlay::hide(ui, key)`, writing the same `State` key that `open()` reads.

The `overlay::show/hide/toggle/set_open` helpers write that single bool in the host; that is why the modal survives a hot-reload with the window open.

## Context menu

`menu::build(ContextMenuProps)` builds the panel; each row is a real button, so it supports SVG at any position, separators, and danger rows:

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

Hit-testing descends into in-flow children when an absolute descendant (the menu panel) covers the point, even if the intermediate container does not contain it: a menu hanging below a lower row still receives hover and clicks over its whole surface. The input index's per-subtree bounds include absolute descendant rects for that purpose.

The opening pattern is the example menu card's: the zone listens to `on_right_click`, stores the local position and open bool in state, and the panel is placed absolute and clipped so it does not leave the zone. Panel chrome (border, per-corner radii, shadow) and row chrome (height, padding, hover) are configured in the same struct.

## Select: the same menu behind a button

`select::build(ui, SelectProps)` is a button that unfolds that same panel under itself. The open flag lives in the host under the key name.open, so it survives rebuilds without you carrying a bool by hand, and `select::close(ui, props)` closes it from anywhere (a global shortcut, for example).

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

API warning: built from the registry (Props only), a select opens an empty panel, because options are typed C++ data (menu.items), not manifest props. The useful select is built with the typed API and a `Ui`.

## Tooltip

```cpp
tooltip::attach(ui, button, tip, 0.0f, 8.0f);
tooltip::show(ui, tip, x, y);
tooltip::hide(ui);
```

The tooltip respects its `delay` (0.4 s by default) before appearing: passing over does not cause a flicker. `attach` expects a `Ui` because it uses the window overlay and host timer.

## Limits

- One window overlay at a time (`show_overlay`): a second replaces the first. Menus anchored to the tree have no such limitation because they are high-index nodes.
- A select panel opened from the registry comes out empty by design (see above).

## Next steps

- [Drag and drop](drag-and-drop.md) — another floating layer, the gesture's.
- Pages: [overlay](../components/overlay.md) · [contextmenu](../components/contextmenu.md) · [select](../components/select.md) · [tooltip](../components/tooltip.md)
