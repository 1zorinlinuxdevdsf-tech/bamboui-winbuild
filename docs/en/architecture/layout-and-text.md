---
title: "Layout and text"
group: architecture
order: 30
summary: "The two layout passes (measure with a width+height memo, place with shared sizing and a per-pass arena) over flex/block/grid, relayout of dirty subtrees, and the text stack: FreeType + HarfBuzz + ICU, embedded font with fallback, runs, and measurement."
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

> 🌐 [Leer en español](../../es/architecture/layout-and-text.md)

# Layout and text

Two subsystems hold up everything else: placing boxes and breaking text. They
are evaluated separately and share a per-generation cache, because measuring a
subtree many times at the same width is the hot cost of any frame.

## Layout: measure, place, and (separately) scroll

`src/layout/layout.cpp` implements `layout::compute` in two passes
over the `Frame`:

1. **Measure** — bottom-up intrinsic sizes. A node is re-measured only if its
   exact `(avail_w, avail_h)` pair changed since the last visit (the memo
   stores generation, width, height, and a per-node `measure_calls` counter): wrapping and the row path re-measure children several times at the same size, and the
   second visit is a no-op. Including `avail_h` hardens the memo for
   wrapping column containers (their line capacity depends on available height);
   float comparison is exact on purpose to avoid paying an epsilon per visit.
2. **Place** — final rects inside the viewport, with inheritance resolved
   (effective font, text size, and text color, first in-flow child baseline
   for baseline alignment).

Measure and place share the same sizing pass (`FlexItem` +
`resolve_flex_line` in `src/layout/layout.cpp`): bases from `basis`, grow, and
CSS-compatible shrink (all flex items participate with `shrink * base`
default 1 and floor `min_w/min_h`, with iterative distribution if any item freezes;
`shrink(0)` opts out of shrinking; scroll containers are exempt
to preserve their content's natural size). Thus measure and arrange do not
duplicate shrink/grow logic.

Container modes (`Display`): **flex** (the default: row/column, wrap,
grow/shrink/basis, gap, align/justify, stable order, relative and
absolute positioning against the padding box, explicit overlap layers), **block** (CSS vertical flow: children stacked at full width), and **grid**
(px/fr/auto tracks up to 12, 0-based placement with spans, and auto-fill like
repeat(auto-fill, minmax(min, 1fr))). Percentages resolve against the parent's
defined space; aspect-ratio derives the auto axis from the defined one.
`Length::Fit` / `Element::fit_content()` make content fitting explicit without
stretch on the cross axis.

Per-pass scratch lives in a block-chained arena
(`ScratchArena`/`LayoutScratch`, thread_local and reused across passes):
flow, bases, crosses, rects, wrap, and grid arrays come from there with
`ScratchGuard` to reuse memory across siblings, and the grid occupancy bitmap
retains capacity; in steady state there are no heap allocations in
measure/arrange (measured by `bamboo_layout_bench`, see
[Layout](../guides/layout.md#measuring-the-engine)).

For localized changes, `layout::relayout_dirty()` (`<bamboo/ui/layout.hpp>`)
re-layouts only the subtrees marked with `Element::layout_dirty()`
(finding their ancestor with defined width and height), without re-measuring clean
siblings; the automatic retained path still uses `relayout_subtree()` for
its fixed roots. Details and limits in [Layout](../guides/layout.md).

Scrolling **does not** go through here in steady state: the wheel animates a target and
`step_scroll` offsets the already placed rects of each moving viewport,
returning true while the gesture lasts. Only virtualized mode rebuilds when
the current offset leaves the built row span, to paint another window; that
rebuild happens within the scroll frame interval and adds no extra present.

## Text: FreeType + HarfBuzz + ICU

`src/text/` is the complete stack:

- `font_db.cpp` — the font database: embedded Inter as the default font
  (read from memory, no file on disk) plus a registry by
  **family** (weight/italic from each face's FreeType metadata). Loading
  paths: `set_default_font(path)` (one TTF/OTF by default),
  `load_font_file(path)` (registers a file's faces, all faces of a
  TTC), `scan_system_fonts()` (synchronous scan of system font
  folders: see its cost in the text guide), and `load_google_fonts(url)`
  (css2 → TTFs cached in `~/.cache/bamboo/fonts`, via `font_fetcher.cpp`).
  An uncovered codepoint falls back to `fallback_font()`, which lazily loads
  Noto faces (e.g., Hebrew/Arabic) the first time a glyph is missing.

  **Glyph signatures across faces.** Two faces with the same family name
  may come from different origins (embedded Inter, Google Fonts, system) and
  assign **different glyph IDs** to the same characters. That is why each
  `FaceEntry` stores a compatibility `glyph_sig` and `plan_weight()`
  only mixes faces of the same family when they share a signature; shaping and
  rasterization of a text always use the same glyph table. This prevents
  switching to a theme without its own `uiFontFamily` (which fell back to system
  Inter after loading Google/system fonts) from corrupting glyphs with mixed IDs.
- `text_layout.cpp` — shaping with HarfBuzz (clusters per glyph), line
  breaking with ICU opportunities (including bidi and graphemes), and
  run placement with clickable links (regions in window coordinates), line clamp,
  and ellipsis.
- The result is cached per node across frames (generation + width + text):
  a repaint (hover, caret, scroll reflow) reuses the shaped layout model
  instead of breaking lines again.

Components decide what text arrives: the bare text node carries a
plain pass; the text component parses inline markdown into runs through
the shared markdown inline parser (`components/text/syntax/markdown.cpp` adapts
`components/markdown/syntax/inline.cpp`) before calling layout. The
core transports runs, it does not parse anything.

### Cell mode

`TextProps::cell_width > 0` (from `Style::cell_width` / `cell_grid(w)`)
skips paragraph flow and emits the same `Line`/`PlacedGlyph` with
column positions: `x = column * cell_width`. Widths follow libvterm
rules (combining 0, EAW Wide/Fullwidth 2, emoji 2, VS16 converts 1→2), and
`shape_cells` disables ligatures so a cluster is one glyph. This is the piece
that lets the terminal reuse this renderer.

## Measurement at the view's service

Text layout is also a public measurement API
(`txt::api::measure` with and without wrap width), useful for reserving
space before building or for virtualizing variable-height rows. The
call counter and text time are part of the benchmark counters: in a text-heavy
app, text_ms and text_calls explain the difference better than the total.

## Performance at high resolutions

Per-frame cost must not scale with window size:

- **Text**: ICU tokenization and per-chunk shaping are cached with no
  dependency on wrap width (`tokenize_cached`, `prepared_doc_cached`);
  wrapping is redone per width from cached advances. Font lookup uses an ordered map
  (`lower_bound`), not a linear scan over the registry.
- **Measurement**: the layout memo reuses single-line measurements already taken in
  the same generation and `(avail_w, avail_h)` key; flex passes do not
  re-measure identical inputs and the scratch arena avoids allocating arrays per node.
- **Virtualized scroll**: the window rebuilds when leaving the declared overscan
  (`virtual_overscan_rows`, 24 in the editor; default 12). The host
  pattern is to read `ui.scroll_offset(key)` while building and clip
  the window; in Embedded the per-key store now exists just like in
  AppState (offsets/targets persisted across rebuilds, applicable in
  `rebuild()`), and `set_wheel` persists the gesture target.
- **Partial damage (enabled by default)**: unchanged subtrees stay in a retained texture
  and only damaged rects are repainted, with scissor **per rect** (never the
  union: a container background emitted by intersecting a rect must not erase healthy content between rects).
  Damage rects are intersected with the viewport and degenerate ones discarded (width/height 0, offscreen nodes); if a computed pass would yield an empty scissor, it is skipped
  entirely — drawing without scissor would paint the emitted container
  backgrounds (root included, full screen) over the retained texture without repainting the content, erasing the UI
  until the next hover/selection repaints it in pieces.
  `BAMBOO_PARTIAL=0` disables it (direct surface paint). With
  blur in the scene, high structural churn, or damage covering most of the
  viewport, it falls back to full repaint (fallbacks intact).
  Verified pixel by pixel against full painting (offline harness and
  in-window A/B at 800p/1080p: open, type, delete, drag, scrolls,
  modal). The snapshot uses a path arena (no per-node allocs), hashes per
  combines, damage expansion in one pass, and subtree memoization
  (`sub_hash`: `paint()` skips intact subtrees outside damage).
  Costs measured at 1080p with `BAMBOO_FPS_LOG=1` (`snap=` snapshot+decision,
  `snapw=` walk only): drag paint 0.03–0.05 ms (memo), typing 0.16 ms.
  Scroll glide reuses the retained texture by translation: if the whole change
  is a scroll container moving by whole device pixels
  (glide is quantized to integers in `step_scroll`, without losing
  monotonicity or exact settling), the valid region is copied
  shifted through the scene texture and only the exposed strips,
  scrollbar tracks, and content that changed under the shift (hover, edits) are repainted. Fractional delta, non-integer scale,
  or any change outside the container abort to normal damage.
  Measured at 1080p: 326 frames translated in explorer+editor bursts,
  glide paint 0.14–0.20 ms (previously ~0.65 ms for a full frame).
  No per-layer textures: the full-scene retention plus
  memoization already retain expensive static subtrees — a synthetic
  panel of 320 cards repaints in 0.09–0.19 ms with a dynamic overlay on top,
  versus 1.2–2.7 ms for a full frame; hover and drag in a window measure 0.03–0.05 ms.
  A per-subtree layer cache would add memory and blit passes with no measurable gain over that cost.
- **Real-time FPS**: `BAMBOO_FPS_LOG=1` prints every 60 presented frames
  the sustained fps and per-phase averages
  (text/paint/blur/present) from the benchmark counters.

## Memory budget (optimize-memory branch)

- **Lazy system fonts**: `scan_system_fonts()` registers metadata
  (family/weight/italic) with a temporary face and destroys it;
  the real face opens on first use (`FontDb::get` →
  `ensure_loaded`), and CBDT bytes of color faces only then.
  Previously every scanned file stayed mapped for life (CJK faces alone totaled ~48 MB file-backed and >100 MB of heap in FT).
- **No clang in the default build**: `BAMBOO_HOT_REPL` is now OFF
  by default (`cmake/BambooHot.cmake`); without it, libclang/libLLVM are not linked
  into `libbamboo.so` and hot-reload still works through
  the system build path. Enabling it is a development opt-in.
- **Budgeted image cache**: 64 MB of raster textures in
  LRU (`ImageCache::collect_garbage`, at the start of each frame).
- **Trim on minimize**: when the window becomes iconified, the loop in
  `src/core/app.cpp` calls `Renderer::trim_memory()` — it frees
  retained/scene/pyramid/blur cache, shrinks instance buffers to their initial size, clears
  snapshot+arena and the image cache, and runs `malloc_trim`. Everything is recreated
  lazily on restore. Measured in scrakk-studio-n (1280×800): PSS
  631 MB → 163 MB visible / 149 MB minimized (clang out −55 MB,
  lazy fonts for the rest).
- **No incbin baked atlas** (`BAMBOO_BAKE_GLYPHS` OFF by default):
  the ~16 MB blob is no longer in the `.so`; glyphs rasterize on
  demand and the atlas mirror is a lazy mmap `MirrorBuffer`
  (only written rows reside) for glyphs and icons. Shared Dawn
  and pipeline cache are blocked: the vendor is only `.a` and its
  headers do not expose the API; what trim does free is textures,
  full atlases (with their caches, lazy recreation) and, with
  `MADV_PAGEOUT`, cold file-backed pages of driver/libbamboo
  (never `MADV_DONTNEED` on private mappings: it returns zeros).

## Limits

- Flex/block/grid are a subset sufficient for real apps but not complete CSS:
  no true negative margins, no `position: fixed`, and no exotic spec alignments;
  CSS shrink covers flex's main axis (including wrap) and exempts scroll.
- A single shaping style per run (run weight/italic); color and background
  chips are paint, they do not affect measurement.

## Next steps

- [Layout guide](../guides/layout.md) — the fluent surface.
- [Text guide](../guides/text.md) — markdown, wrap, and runs.


## Per-run families

Each `TextRun` can request its own
`font_family` (`"monospace"` for inline code and kbd). Face resolution happens per run in `resolve_run_font`, so a paragraph mixes
families without splitting the node or the selection; the layout cache key
includes each run's family.


## Gradient text fill

`Style::text_gradient` + `Element::text_gradient()` (or `disable_text_gradient()`)
fills glyphs with `Style::gradient` instead of `text_color`
(equivalent to CSS `background-clip:text`). Layout and shaping do not change:
the renderer assigns the node a gradient with up to 4 stops and the fragment
shader `shaders/text.wgsl` evaluates it with the glyph's world coordinates
before multiplying by coverage. Schema 2 CSS clips that animate
`background-image` on a text node update that gradient per frame
without rebuild (`shiny_text` uses it with its 14 extended stops). Limit: the gradient is evaluated
in the node's screen coordinates (for nodes with strong 3D rotation the text mask is
not projected).
