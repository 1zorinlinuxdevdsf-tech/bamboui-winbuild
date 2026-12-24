---
title: "Drag and drop"
group: guides
order: 90
summary: "Move items between containers: any node can be source, target, or both; keys travel as strings, groups travel together, and DropEvent says which half the drop landed in."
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

> 🌐 [Leer en español](../../es/guides/drag-and-drop.md)

# Drag and drop

Dragging a value (a slider) and dragging an item (a tab, a row, a card) are different gestures. The second is this guide's system: the grabbed piece keeps its identity by key even if the tree rebuilds mid-gesture, because the gesture lives in the host and not in the frame.

## The three roles of a node

`Element` can mark any node as an item, a target, or both at once (A can rest on B and B on A):

```cpp
chip.drag_item("diseno");
chip.drag_item("adjuntos", "lote");
chip.drag_axis(DragAxis::Horizontal);
lane.drag_bounds(true);

lane.drop_target("*", [](const DropEvent& e) { });
lane.drop_target("lote,diseno", handler);
```

Controls living inside a draggable surface (the titlebar's menu button or project selector, for example) are excluded from drag hit-testing with `ignore_drag()`. The node and its subtree still receive clicks, hover, and focus normally; they simply do not start the ancestor's drag:

```cpp
Element menu = button("menu");
menu.ignore_drag();          // el press no se convierte en window drag
menu.child(icon("menu"));    // el icono tampoco, hereda la exclusión
```

The `dragdrop` component provides the same behavior (plus a transparent box) with props: `mode` (drag, drop, or both), `key`, `group`, and `accepts`. On an existing node, the typed API is the clean path, as the example lanes card does:

```cpp
dragdrop::DragDropProps target;
target.mode = "drop";
target.accepts = "*";
dragdrop::apply(lane, target);
lane.key("pending");

lane.on_drop([&ui](const DropEvent& e) {
    for (const std::string& moved : e.items) {
        ui.state().set_string("dd_lane_" + moved, "pending");
    }
});
```

## What the target receives: DropEvent

`DropEvent` (`include/bamboo/core/dragdrop.hpp`) travels in strings, never in NodeIds: the tree rebuilds between frames and the gesture survives all those builds.

| Field | What it is |
| --- | --- |
| `item` | Key of the grabbed item |
| `group` | Its group (empty if traveling alone) |
| `items` | All keys in the gesture, grabbed one included: dropping the group moves it whole |
| `target` | Key of the accepting target node (empty if none) |
| `x/y/dx/dy` | Drop point in the window and delta from the press |
| `side` | Half of the target under the pointer: None, Before, or After |

`side` is what allows inserting before or after a tab: the target splits in half and the event says which one the drop landed in.

The callback runs before the next build, so it can rewrite state (each item's lane, as above) and the next frame paints the new order. You never need a "just dropped" flag.

## Painting the current gesture

While dragging, anyone building elements can ask how the gesture is going and paint accordingly (the lane lights up, the grabbed chip dims). Everything is read-only and safe without a window (inert headless):

```cpp
bool enEstaLane = dragdrop::target() == "pending";
bool arrastrando = dragdrop::moving("diseno");
float dx = dragdrop::dx();
if (dragdrop::active()) { }
```

Groups share a target: two items with the same group are grabbed together, and the acceptance condition is evaluated against the group just like a key. A token ending in an asterisk accepts a key space (for example, the prefix tab_ followed by an asterisk accepts everything starting with tab_), letting other drags fall to the lower target instead of being swallowed by the strip.

Threshold detail: a press does not become a drag until moving `DragSession::kThreshold` (4 px), so a draggable card remains clickable.

## Axis and limits in tab strips

A tab pill uses `DragAxis::Horizontal` inside an ancestor marked `drag_bounds`: the grabbed point stays under the cursor while sliding, and the strip stops it at its ends even if a live reorder moves its layout slot.

## Next steps

- [Events and input](events.md) — dragging values (sliders, 2D pads).
- Component page: [dragdrop](../components/dragdrop.md).
