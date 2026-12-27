# BamboUI demonstration applications

Ten small native desktop applications built with the public BamboUI API. Each
app owns its own purpose, palette, typography, layout and interactions, and
none of them shows the library name in its interface. They live in
`examples/demostration/<app>/main.cpp` and share only `ui_kit.hpp`, a small
look-neutral helper for text nodes, icons, rules, tooltips and font loading.

The apps were designed as products first: every screen has one subject, one
accent pigment, a deliberate type pairing and no leftover scaffolding. Strong
colours appear only where content justifies them, and every visible control
does real work.

## Applications

| Folder / target | What it is | Palette and type |
| --- | --- | --- |
| `mesa` → `bamboo_demo_mesa` | Recipe notebook. Searchable recipe list, Canvas2D still-life hero recoloured per recipe, servings slider that rescales ingredient amounts, ingredient and step checklists, Markdown cook's notes and a shopping-list overlay with copy-to-clipboard. | Warm cream paper `#F3EEE4`, tomato `#C14B32`, Gelasio serif. |
| `safelight` → `bamboo_demo_safelight` | Darkroom contact sheet. Five warm-toned plates, real CSS filter grading through `Style::filter` and `parse_filter_list`, film-grain effect, paper select, exposure and contrast sliders, Canvas2D tone curve, star ratings, print-note Markdown overlay and plate context menu. | Print black `#14110F`, bone `#EFE6D8`, amber `#E0A23C`; Nimbus Sans Narrow and JetBrains Mono. |
| `relay` → `bamboo_demo_relay` | Terminal and runbook deck. Real POSIX PTY through `terminal::Session` in a generated workspace, editable command in `code_editor`, confirm-before-run switch with a confirmation overlay, searchable runbook list with context menu, Markdown note and session readout. | Graphite `#0B0F14`, ice blue `#6DB8FF`, non-green ANSI palette; JetBrains Mono and Inter. |
| `tempo` → `bamboo_demo_tempo` | Quiet music room. Generated Canvas2D record sleeve and live waveform, timer-driven playback, seeking by dragging the waveform, autoplay, spacebar play/pause, searchable library with liked filter, volume, shuffle/repeat and a drag-reorder queue. | Lavender paper `#EFEAF8`, violet `#5B34D8`; URW Gothic and JetBrains Mono. |
| `folio` → `bamboo_demo_folio` | Freelance invoicing ledger. Status navigation, search, sorting, paper-sheet invoice preview, mark paid / reopen, new-invoice and delete overlays, context menu, live totals and a Canvas2D six-month cashflow chart. | Stone desk `#F2EEE6`, ink `#24211C`, cobalt `#2F4B9E`, coral `#C05A3C`; Gelasio, Inter and JetBrains Mono. |
| `draft` → `bamboo_demo_draft` | Blueprint desk. A Canvas2D drawing sheet with grid, dimensions, title block and sheet index frames a live Scene3D viewport (`demo_cube` and `demo_custom`), with time-offset and resolution-scale sliders, pause, grid/dimension toggles, sheet switch, context menu and copy-spec actions. | Prussian blue `#0F3049`, ice `#EDF6FC`, vermilion `#FF7A4A`; URW Gothic and JetBrains Mono. |
| `edition` → `bamboo_demo_edition` | Generative poster studio. Five ShaderSurface presets (`aurora`, `plasma`, `orb`, `galaxy`, `ripple_grid`) live inside a framed poster with editable headline and subhead, five inks, portrait/square formats, play/pause and tempo controls, copy-recipe and shuffle. | Butter cream `#F4EDDF`, brown-black `#221B14`, vermilion `#D94B2D`; Gelasio, Inter and JetBrains Mono. |
| `marginalia` → `bamboo_demo_marginalia` | Reading and writing desk. Notes index with search and tags, Markdown page rendered with Gelasio, in-place block editing (`editing` + `on_edit`), outline from `markdown::outline`, word count, reading-mode switch, new/duplicate/delete actions and a resizable sidebar split. | Parchment `#FAF7F0`, umber `#2B241D`, indigo `#34327A`; Gelasio, Inter and JetBrains Mono. |
| `platform` → `bamboo_demo_platform` | Transit departures board. Ticking clock, ink departure board with an amber delayed row, line/direction/step-free filters, Canvas2D network map with moving trains, selected service detail and stop list, station legend and context menu actions. | Cool grey `#EEF1F4`, ink `#101926`, cobalt `#2249D6`, yellow `#F0B24A`, red `#CE5436`; JetBrains Mono with square 2px rules. |
| `blocks` → `bamboo_demo_blocks` | Sliding puzzle in a printed-workshop style. Arrow keys/WASD slide and merge tiles with FLIP layout transitions, R restarts, Enter restarts after game over, spawn-4 slider, empty-cell and value-key toggles, score/best cells, and win/game-over overlays. | Putty `#E5DDCC`, ink `#1B1814`, ultramarine `#2E4CD8`, vermilion `#DE4B31`, yellow `#F1B62F`; URW Gothic and Inter, zero radius. |

## Screenshots

All captures come from the built binaries on the 1920×1080 X11 desktop.

| | |
| --- | --- |
| <img src="screenshots/mesa.png" width="440"> | <img src="screenshots/safelight.png" width="440"> |
| <img src="screenshots/relay.png" width="440"> | <img src="screenshots/tempo.png" width="440"> |
| <img src="screenshots/folio.png" width="440"> | <img src="screenshots/draft.png" width="440"> |
| <img src="screenshots/edition.png" width="440"> | <img src="screenshots/marginalia.png" width="440"> |
| <img src="screenshots/platform.png" width="440"> | <img src="screenshots/blocks.png" width="440"> |

## Build and run

```bash
cmake -S . -B build
cmake --build build -j8 --target bamboo_demo_mesa
./build/bamboo_demo_mesa
```

Replace `mesa` with any folder name from the table. Every target copies
`assets/` next to its binary through CMake, matching the other examples.

## Design process

The visual work was guided by skills installed into `.agents/skills/` during
the research phase:

- `nutlope/hallmark` — craft, colour and theme references used for the ten
  directions (darkroom, print, console, blueprint, editorial, wayfinding,
  workshop).
- `emilkowalski/skills` (`emil-design-eng`) — microinteraction, hover/focus and
  motion polish.
- Earlier workspace skills `unslop`, `unslop-ui`, `gpui` and
  `gpui-kit-design-guides` — anti-AI-slop rules: theme tokens only, no
  decorative gradients/glows, no uppercase eyebrow labels, no invented metrics,
  no fake controls, square or content-first layouts, consistent spacing.

What changed compared with the previous demos:

- Every app has its own identity and palette; green is removed from every
  accent, semantic token, terminal ANSI slot, syntax palette and asset.
- Photos for the darkroom app were tone-mapped to a warm monochrome print, and
  the five plates are generated crops of the project garden photo.
- Typography pairs system fonts (Gelasio, Nimbus Sans Narrow, URW Gothic,
  JetBrains Mono, Carlito) with Inter as the shared fallback.
- Fake buttons, decorative badges, glow effects and placeholder metrics were
  removed; every button, checkbox, switch, slider, select, context menu and
  overlay changes app state.

## Verification

- All ten targets compile cleanly:
  `cmake --build build -j8 --target bamboo_demo_mesa … bamboo_demo_blocks`.
- Every app was launched, captured and inspected; the final captures are in
  `screenshots/`.
- A pixel scan of all ten default screenshots found **zero** strong-green
  pixels.
- No visible application string, window title or placeholder mentions the
  library name.
- Interactions exercised with X11 input automation: Mesa recipe switch,
  shopping-list overlay and copy; Safelight plate switch, rating, grade select,
  warm grade and print-note overlay; Relay run-in-shell with real PTY output
  and confirm-before-run switch; Tempo playback timer, transport and waveform
  progress; Folio mark-paid totals update and new-invoice overlay; Draft sheet
  switch, grid toggle and Scene3D preset select; Edition ink change, live
  headline edit and all five ShaderSurface presets; Marginalia reading mode,
  in-place block editing and new note; Platform line filter; Blocks arrow-key
  moves and merge scoring.

## BamboUI surface covered

- **Layout and state:** flex rows/columns, grow/basis/shrink, absolute
  positioning, CSS grid, scroll viewports with `scroll_key`, `resize` split,
  `Ui::state()` persistence and global keyboard handlers.
- **Components:** text, button, input, select, checkbox, switch, slider, icon,
  tooltip, context menu, overlay, Markdown (view, outline, properties, block
  editing and task lists), `code_editor`, `terminal` with a host-owned PTY
  `Session`, `imagecontainer`, drag-and-drop, `canvas`, `scene3d`,
  `shader_surface`, `grain` effects and live computed totals.
- **Graphics:** imperative Canvas2D drawing with animation callbacks
  (Mesa still life, Safelight tone curve, Tempo sleeve and waveform, Folio
  cashflow bars, Draft drawing sheet, Platform moving map), Scene3D presets,
  ShaderSurface presets with uniform overrides and time speed, CSS filter
  chains and `transition(...)` / `layout_transition(...)` motion.
- **Themes:** every app overrides the base `Theme` tokens (including `success`
  and, in Relay, all terminal ANSI and syntax colours) so no default green
  leaks through.

## Small library fixes made while building the demos

- `components/markdown/ui/build.cpp`: fixed callout and details fold defaults
  so non-foldable and open-by-default blocks render their content, and exposed
  editable hint strings through `markdown::ViewProps` (`edit_hint`,
  `edit_hint_active`) so apps can localise the block-editing prompt.
- `src/layout/layout.cpp`: CSS grid row count now honours explicit
  `grid_rows(n)` tracks even when fewer rows are occupied (needed for the 2048
  tile layer to share the 4×4 background grid).
- `include/bamboo/components/markdown/MarkdownTypes.hpp`: added the two hint
  fields above.

## Notes

- Applications keep state in `Ui::state()` or a host-owned model in their
  translation unit.
- `relay` opens a real shell in a generated `/tmp/relay-workspace` folder so
  the runbooks have consistent files to work with.
- `safelight` reads the five images from `assets/images/safelight-01.png` …
  `safelight-05.png`.