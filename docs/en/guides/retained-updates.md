---
title: "Retained updates and bindings"
group: guides
order: 45
summary: "The default path no longer rebuilds or lays out on every tick: retained scene, automatic paint/layout/structural/global classification, incremental layout in fixed boxes, and live bindings over Signal and State."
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

> 🌐 [Leer en español](../../es/guides/retained-updates.md)

# Retained updates and bindings

BamboUI still has a functional view `Element view(Ui&)`, but the host
no longer always throws away the whole tree after every change. Since branch
`feat/paint-only-default`, `App::run()` keeps a **retained scene** and
automatically decides how much work each update needs. A normal app
does not call `set_paint_update()` or `request_paint()`: if it writes
state or a `Signal` feeding a paint binding, the engine updates only those nodes
and repaints only the damage.

> **Recommended default tier:** this automatic path is what every normal app
> should use. The manual paint-only API (`set_paint_update`,
> `request_paint`, `find`, `text_value`, `set_bounds`) and legacy rebuild
> (`request_repaint`) remain available as an advanced escape hatch and a
> correctness fallback; the decision guide with safety checklist,
> exposed modes, and which numbers are comparable is in
> [Decision guide: default, bindings, and manual paint-only](paint-only-guide.md).

## The default update cycle

```text
rebuild (solo si algo pide rebuild)
  build() ──▶ Frame nuevo (arena reciclada)
  bind_*() ──▶ estilo + texto iniciales (antes del layout)
  RetainedScene::analyze()
      ├─ Skip        → copia geometría/medidas del frame anterior (sin layout)
      ├─ Incremental → relayout de las cajas fijas afectadas
      └─ Full        → layout::compute() completo
  bind_*() de bounds (con rects ya colocados)
  RetainedScene::finalize() ──▶ nueva foto de firmas + geometría
  renderer.render()

tick de binding (Signal/State sin build)
  BindingEngine::evaluate() ──▶ muta nodos retenidos en sitio
      ├─ solo paint/geometría override → damage explícito al renderer
      └─ cambia layout (fuente/gap/ancho…) → layout::compute() sobre el árbol actual
```

The view is still pure: build runs when the host requests it (state
read in build, events changing structure, resize, hot reload, etc.). What
changes is that a rebuild that only touched color, radius, shadow, opacity,
text with the same metrics, etc. **no longer re-measures or re-places**.

## Automatic classification

`RetainedScene` (`src/core/retained.{hpp,cpp}`) walks the built tree and
compares layout signatures (not paint ones) with the previous snapshot:

| Class | What triggers it | What the engine does |
| --- | --- | --- |
| **Paint** | Only paint fields (`bg`, `radius`, `shadows`, `opacity`, text color, paint `runs`…). | Copies retained geometry (`Skip`) and the renderer repaints the damage. |
| **Layout** | Layout field in a fixed box (width/height/padding/gap/font inside a box with defined `width` and `height` and no changes of its own). | Incremental relayout of that branch (`Incremental`) and reuses the rest. |
| **Layout (global)** | A layout change crossing an auto-sized box or the whole tree. | Full `layout::compute()`. |
| **Structural** | Number/order/keys of children change. | Keyed reconciliation by persistent path (key or index): if the change falls inside a fixed box, relayout only that branch; if it touches an auto-sized edge, full layout. |
| **Global** | Viewport, DPI/scale, font generation, or `theme.font_size` changes. | Full layout. |

Text is a special case: if content changes but measured `width`–`height`–`lines`
do not, or if the box has constrained width (stretch column,
block, defined width, or an ancestor with `bind_bounds`), it is treated as paint and
its text memo is refreshed. If lines change or an auto-sized text changes
width, it returns to the layout path.

Any doubt (new theme, window size, font changes, unsupported fields, scroll
with an offset different from the retained one, backdrop effect) falls back to the safe
full layout/paint path. Backdrop effects and unknown
mutations keep using the renderer's classic damage snapshot.

## Live bindings: `Element::bind_*`

A binding is a declarative value attached to a node during build. It is
re-evaluated in place over the retained tree when one of its sources
(`Signal` or `State` key) changes, without calling `view()` again.

```cpp
Signal<int> tick{0};
Element pill = div().flex().items_center().h(px(28)).px(10).rounded(8)
                    .bg(rgb(0x121B26)).key("pill");
Element label = text("FRAME 0000").key("pill_label");
label.bind_text([&tick] {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "FRAME %04d", tick.get());
    return std::string(buf);
}, {&tick});
label.bind_bounds([&tick](const Rect& cur, const Rect& parent) {
    Rect out = cur;
    out.x = parent.x + parent.w - measure_text_width(/* texto actual */, 12.0f);
    return out;
}, {&tick});
pill.child(label);
```

API available in `include/bamboo/ui/element.hpp`:

| Method | Effect |
| --- | --- |
| `bind_style(fn( Style& ), {&signals}, {"keys"})` | Mutates a copy of the style; if it touches a layout field the engine runs layout only, otherwise it repaints damage. |
| `bind_bg(fn()->Color)`, `bind_opacity`, `bind_text_color`, `bind_border_color` | Paint shortcuts over `bind_style`. |
| `bind_text(fn()->std::string)` | Changes text; classifies as paint-only if layout metrics are preserved. |
| `bind_bounds(fn(Rect current, Rect parent)->Rect)` | Retained geometry override for progress bars, pills, sliders, etc. inside a fixed box. Does not recompute flex flow or move the node's children; it must stay inside the parent/fixed box and be used on leaves or indicators whose children also update. |

Sources are declared as pointers to `Signal<T>` (base `SignalBase`) and as
`State` keys. A binding without sources is re-evaluated with
`ui.refresh_bindings()` or on the next rebuild.

### Integration with `Signal`

`Signal<T>::set()` notifies the host with the signal's pointer. If any
binding depends on it, the host queues a **retained update** and does not
mark the tree for rebuild. If the signal is not linked to any binding, classic
behavior is kept (dirty → rebuild). Headless hosts or
tests installing `SignalHook::install(fn)` keep working the same.

### Integration with `Ui::state()`

`State` notifies the written key (`on_key_change`). The host checks whether
the key is linked to any binding and whether the view read it during the last
`build()`:

- If it was **not** read in build (only bindings use it), the write updates
  linked nodes in place, without rebuild.
- If it **was** read in build, the view is rebuilt as usual so no
  stale reads remain.

```cpp
Element text_node = text(ui.state().get_string("status", "listo"));
text_node.bind_text([&ui] { return ui.state().get_string("status", "listo"); },
                    {}, {"status"});
```

Components with their own state can also expose cells ready for
bindings; for example `code_editor` publishes `cursor_position_signal(name)`
(and the `bind_cursor_text` shortcut) to place Ln/Col in any status bar
without polling or rebuild. See
[Editor cursor for status bars](editor-cursor-statusbar.md).

### Timers and animations

A declarative timer no longer needs to request paint-only by hand: update
your model and write a `Signal`; bindings do the rest.

```cpp
ui.schedule_after(1.0f / 60.0f, [&ui, &tick] {
    ++frame;
    tick.set(frame);          // notifica solo a los nodos ligados
    // ... reagendar el timer ...
});
```

The `examples/random_bench` and `examples/deep_tree_bench` benchmarks use this
default path (stable layout + text/bounds bindings over a tick signal).
They keep `BENCH_LEGACY_REBUILD=1` to compare against historical per-tick
rebuild; there is no benchmark logic in `src/`.

Existing `motion` / `lift` animations remain paint-only through the
`advance_motion` path. State clips a component samples during `build()`
(e.g., switch/checkbox) keep requesting rebuild while
`ui.anim().active()` is true: that is the remaining piece to migrate to
bindings without changing those components' API.

## Renderer: explicit damage and heuristics

When the update carries an `Update::damage` (visual rects already expanded by
shadows/beam), `Renderer::render(..., &DamageHint)` avoids the global per-node
snapshot and repaints only those rects over the retained texture. If damage covers
more than 60% of the viewport, the hint asks for a full frame, or the frame has
backdrop effects, it falls back to the classic snapshot/full path. If global context
(viewports, fonts, caret, theme) or retained texture size changed,
a safe full frame is forced.

- Full frame by hint: drawn directly to the target (without copying the entire
  retained texture).
- Partial frame: drawn to the retained target with scissor per damage rect and
  copied/composited to the swapchain.
- Without a hint (rebuild, hover, caret, scroll, effects): structural-path
  snapshot and scroll translation reuse are kept.

Bounded caches: the retained snapshot shrinks if the tree drops below a
quarter of its capacity; the global text layout cache keeps its 16384-entry limit
with half eviction; the image cache keeps its 64 MiB LRU.

## Escape hatches and debugging

The frame update mode (`global`, `structural`, `layout-incremental`,
`paint(bindings)`, `manual`) is exposed in devtools, the textual inspector
(`inspect_update_mode` / `InspectOptions::show_update_mode`), and
`BAMBOO_DAMAGE_DEBUG=1` (`update=...`). It does not change the existing format:
it is an additional field/line.

| API / variable | Use |
| --- | --- |
| `Ui::set_paint_update(cb)` + `Ui::request_paint()` / `Element::find` / `text_value` / `set_bounds` | **Advanced/legacy:** low-level manual escape hatch only for profiled hot paths with static layout and a fixed box. Prefer bindings; read the [decision guide](paint-only-guide.md). |
| `Ui::refresh_bindings()` | Re-evaluates all bindings on the next frame. |
| `BAMBOO_REBUILD_TRACE=1` | Adds `mode=skip/incremental/full class=paint/layout/structural/global roots=N dirty=N` to the `[rebuild]` line. |
| `BAMBOO_UPDATE_TRACE=1` | Binding evaluation times + inheritance resolution and damage per tick. |
| `BAMBOO_BINDING_TRACE=1` | Breakdown by type (text/bounds/style) of binding evaluation. |
| `BAMBOO_PAINT_AUDIT=1` | Debug verification of the manual escape hatch: warns `[paint-audit]` if it changes layout fields, structure, text metrics outside a box, or geometry outside a fixed box. Off: no steady-state cost. |
| `BAMBOO_LAYOUT_INCREMENTAL=0` | Disables incremental relayout (always full if there is layout). |
| `BAMBOO_LAYOUT_REUSE=0` | Forces full layout on every rebuild (A/B verification). |
| `BAMBOO_LAYOUT_DEBUG=0/1/2` | Engine `[overflow]` warning: `1` residual after shrink (default in debug), `2` per-item detail, `0` off (default in release). |
| `BAMBOO_PARTIAL=0` | Forces full direct redraw (A/B verification). |
| `BAMBOO_DAMAGE_DEBUG=1` | Dumps damage rects, partial/full, and `update=<mode>`. |

## Known limits

- `bind_bounds` is an explicit geometry override: it does not recompute flex
  flow or move the node's children by itself. It must stay inside the parent or
  the indicator's fixed box; use it on leaves/indicators whose children also
  update (e.g., the pill and its label in the benchmark) and not to change
  the layout of a container with children. Manual `set_bounds` has exactly
  the same limitation plus the `BAMBOO_PAINT_AUDIT=1` warning.
- Incremental layout only applies when the change fits inside a
  box with defined `width` and `height` (`px`/`pct`, not `auto`), its outer
  layout signature did not change, scroll did not change, and there are at most 16 roots
  to re-place (if more, full layout runs). A gap/font change in
  an auto-sized container runs full layout. On a binding tick that
  changes layout, the engine currently runs full `layout::compute()` (not
  incremental) and exposes it as `global`.
- The same idea is exposed as public API for hosts marking their
  own changes: `Element::layout_dirty()` + `layout::relayout_dirty()`
  (header `<bamboo/ui/layout.hpp>`, `layout` test, and limits in
  [Layout](layout.md#incremental-relayout-of-dirty-subtrees)). It requires
  boxes with defined size and that the dirty subtree's outer box does not change;
  the automatic retained path still uses `relayout_subtree()`.
- Keyed structural reconciliation reuses branches inside fixed boxes; an
  insertion/removal crossing an auto-sized container runs full layout (safe).
- Frames with backdrop/blur/vibrancy/liquid glass effects use the classic
  structural-path snapshot (an explicit `DamageHint` is not used on
  those frames). If damage stays below 60% of the viewport it repaints
  by scissor and propagates the rect of each effect whose backdrop changed; otherwise
  it falls back to a safe full frame. Descendants of a clip/scroll container
  bound their damage to the visible viewport, so general scroll does not force a full frame.
- State clips of components sampled during `build()`
  (e.g., `switch` and `checkbox`) keep requesting rebuild while
  active: it is a known limit, they were not migrated to bindings in this branch.
- The manual paint-only escape hatch does not update layout, hitboxes, focus,
  scroll, or children; the `BAMBOO_PAINT_AUDIT=1` audit helps detect misuse
  but does not replace the default with bindings.
- Bindings are destroyed on every rebuild and on hot reload; do not capture
  pointers to nodes (`Element`) or to state of an unloaded module.
- Rival benchmarks v1–v3 were kept as-is; the v4 comparison and its
  scene notes are in [BamboUI vs iced (v4)](../benchmarks/vs/iced/iced_04.md).

## Next steps

- [Decision guide: default, bindings, and manual paint-only](paint-only-guide.md) — three tiers, checklist, and comparability.
- [State](state.md) — `Ui::state()` versus `Signal<T>`.
- [Animations](animations.md) — clips and paint-only motion.
- [Benchmarks](benchmarks.md) — measuring before/after and the three categories.
