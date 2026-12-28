# 0.0.1 — Native surfaces, complete controls and overhauled Markdown

## Summary of changes
- Added the Native Surface API: embed external `.so`/DLL/dylib plugins as UI nodes with a pure C ABI, `NativeModule`/`NativeSurface`, and four rendering modes: host-uploaded PIXELS, GPU SHARED_TEXTURE (DMA-BUF, EGLImage, DXGI shared handle, IOSurface), Canvas2D vector PRIMITIVES, and a GPU_COMMANDS C command table.
- Added the public `bamboo::gpu::SharedTexture` layer to import native shared textures with synchronized access/fences and automatic PIXELS fallback.
- Redesigned the Color Picker: neutral theme-derived defaults, visibility toggles, custom presets, click/drag/hex fixes, copy-to-clipboard, and complete per-part styling for panel, SV field, hue/alpha sliders, input, copy button, swatches and preview.
- Rebuilt the Slider as a complete single/range control: state keys, lifecycle callbacks, keyboard/focus/wheel/double-click interactions, ticks/labels/value formatting, inverted/RTL, and full per-part styling.
- Overhauled the Markdown engine: exact source offsets/tabs, robust tables and `<details>`, full HTML5 entities, GitHub-compatible slugs, frontmatter-aware streaming, extensions API, math hook plus native stacked layout, SVG/local/loader images, cached syntax highlighting, stable IDs/transactions/Live Preview mode, i18n/a11y, search, Markdown/HTML export and security limits.
- Added GitHub Actions CI for Linux and native Windows MSVC (including `bamboo.dll` + `bamboo.lib`), tag-driven releases with Linux/Windows SDK zips, odometer versioning (`VERSION`), the modular `./up` command pack and the validated changelog protocol under `docs/changelog/`.
- Added docs sync controls (`up docs enable|disable|status|deploy`), Cloudflare Pages deployment tooling, and made the website load documentation and changelogs directly from this GitHub repository through the GitHub API.

## Bugs fixed / PRs accepted
- Color picker: fixed stale/dropped clicks and drags on the SV field, hue and alpha lanes, thumb alignment, hue wrapping at the end stop, hex field focus/mirroring, nested-highlight runs and hardcoded Discord-style defaults.
- Slider: fixed thumb/fill endpoint alignment, border-aware switch-like geometry, mid-drag rebuilds, crossing thumbs, disabled interaction, and state not persisting through the registry path.
- Markdown: fixed tab-expanded offset corruption, nested `==highlight==` children loss, ordered lists starting at `0`, table pipes inside multi-backtick code spans, malformed `<details>`, surrogate entities, Unicode slugs, streaming frontmatter/backticks, final-block caret placement, `selectable=false` leaks, callout title offsets, embed prop propagation, portrait image scaling and virtualization cache invalidation.
- Removed the hardcoded core shortcut that closed the window on Escape; Escape is now an ordinary key handled by the app (`on_escape` / global key handlers).
- Native Windows builds with VS 2026 (MSVC 14.50+) no longer fail linking `bamboo.dll` due to duplicate STL algorithm shim symbols already provided by `msvcprt.lib`.
- Window sizing limits (native hints + manual/frameless clamp), switch thumb inside borders, terminal/markdown callout fixes, and animation wiring cleanup (including `hover_lift` keyframes).
- Accepted PR #1: native Windows build (MSVC, Dawn D3D12, disk pipeline cache, DXGI display-GPU selection).

<!-- extended -->
## Extended version

### Native Surfaces and Shared Textures
- New public headers `bamboo/native/native_surface_c.h`, `NativeModule.hpp`, `NativeSurface.hpp` and `components/native_surface/NativeSurfaceApi.hpp`, with modular implementation in `src/native/`.
- Pure C ABI v1 (`bamboo_native_plugin_query`) with versioned POD structs, error buffers, frame mailbox, input/IME/focus callbacks and safe module loading/unloading (`dlopen`/`LoadLibrary`).
- Rendering modes: PIXELS (host-owned copied frames uploaded to a persistent texture), SHARED_TEXTURE (Dawn `SharedTextureMemory`/`SharedFence` import with access bracketing and PIXELS fallback), PRIMITIVES (rect, rounded rect, ellipse, line, polygon, polyline, text converted to Canvas2D batches) and GPU_COMMANDS (host-owned encoder/target exposed through a pure C GPU table with buffers, textures, shaders, bind groups, pipelines and render passes).
- Renderer integration via `CustomPaintKind::NativeSurface` and the existing `SurfaceInstance` compositor, preserving radius, clip, clip-path, transform, opacity and local damage; `frame_complete()` releases frames after submission.
- Shared texture support for DMA-BUF/EGLImage (Linux), DXGI shared handles/D3D11 metadata and IOSurface (guarded), SyncFD/DXGI/MTLSharedEvent/EGLSync fences, capability probes and graceful unsupported-feature errors.
- New `native_surface` component, example plugin/host app and extended tests (`native_surface`, `shared_texture`).

### Color picker
- Neutral default `#808080`, neutral/warm/olive default swatches and Theme-derived colors throughout (dark/light aware); no hardcoded blue palette.
- `ColorPickerProps` toggles: `show_gradient`, `show_hue_slider`, `show_hex`, `show_copy`, `show_preview`, `disabled`, custom `presets`.
- `ColorPickerStyle` with panel, SV field/thumb, hue/alpha tracks/thumbs/checker, input, copy, presets and preview fields; extended `PartStyle` per part with per-corner radii, multi-layer `ShadowLayer` stacks, single shadow, presets, border/background gradients, `BorderBeam`, opacity and `ClipPath`.
- Hover/press state paints, active/selected presets, copy-to-clipboard button, and root Element chaining after `build()`.
- Registry/manifest flat props for every option; interaction fixes for immediate click, clamped drag, rebuild-safe drag nodes, independent `state_key`s, stable hex editing with external mirroring, and hue preservation through grayscale.

### Slider
- Single and two-thumb range modes with `min_separation`, upper/lower state, range callbacks (`on_range_change*`), and single callbacks (`on_change*`, `on_commit`).
- `SliderProps` additions: lifecycle start/end/commit, `state_key`/`key`, `inverted`, `rtl`, `compact`, ticks/marks and labels, `label`/`description`/`aria_label`, value readout/bubble, formatting (`format_value`, `value_format`, `decimals`, `prefix`, `suffix`), reset on double-click, wheel and keyboard configuration.
- `SliderStyle`/`PartPaint`/`PartStyle` styling for root, track, fill, thumbs (including upper), ticks, tick labels, label, description, value, bubble and focus ring, with hover/press/disabled/focus states, per-corner radii, shadow stacks, gradients, beams, opacity and clip-path; flat manifest props plus typed-only capabilities.
- Keyboard/focus support (arrows, Shift coarse, PageUp/Down, Home/End, Tab thumb switching), wheel stepping, double-click reset, disabled blocking and endpoint-aligned geometry; 434 manifest props and dedicated tests.

### Markdown
- Parser/model fixes: exact source offsets and preserved tabs, robust `==highlight==` nesting, ordered list `start=0`, per-level markers, code-span-aware table splitting and real cell ranges, content-aware tables with horizontal scroll and parts, tokenized `<details>/<summary>`, depth limits for details/footnotes.
- Unicode/entities: broad HTML5 named entity table, surrogate rejection, Unicode case folding and GitHub-compatible slugs/anchors.
- Streaming: frontmatter detection, shared immutable stable prefix, fence/backtick-aware `repair_stream`, deterministic caret overlay for every final block type.
- Extensions and rendering: `MarkdownExtension`/`ExtensionRegistry` for inline/block rules, fence renderers, highlighters, emoji overrides and postprocessors; `SyntaxProvider` cached highlighting; code wrap, scrollbars, line/diff support and copy-as; `render_math` callback plus `\(...\)`/`\[...\]` and native stacked fraction/sqrt/matrix layout; images with SVG, alt/title/caption, async loader policy, bounded cache and path sandboxing.
- Editing and UX: stable block IDs, `EditTransaction`/`apply_transaction`, split/delete block helpers, `reparse`, block-level Live Preview mode, editable frontmatter properties, i18n `Labels`, link/image title tooltips, footnote backrefs, outline active state/anchors, search with highlighting, copy as Markdown/HTML/plain, RTL/CJK behavior and security helpers (`is_safe_url`, `resolve_sandbox_path`, input/depth limits).
- P2 additions: inline footnotes with dedupe/backrefs, tags API/counts, `^id` block IDs, `:::` containers/definitions, heading attributes `{#id}`, automatic TOC and heading permalinks, typed frontmatter (TOML/BOM included), smart punctuation, email autolinks, incremental reparse, Markdown/HTML serializers (`to_markdown`, `to_html`, `export_document`), and benchmarks.
- New tests: `markdown_extended`, `markdown_ui`, `markdown_conformance` (embedded CommonMark/GFM/Obsidian corpus) and `markdown_fuzz`; data generation script `scripts/gen_markdown_data.py`; updated EN/ES docs and fixed `animations/markdown/hover_lift.json`.

### Text, components and UI
- Escape no longer closes BamboUI windows by default: the core no longer binds `Escape` to `glfwSetWindowShouldClose`; apps control Escape through `Element::on_escape` or global key handlers. Docs updated in `guides/global-shortcuts.md` and `guides/events.md`.
- Window size limits: `WindowSizeLimits` API, native window hints and manual/frameless resize clamping.
- Switch: thumb sizing now accounts for border width and vertical centering.
- Terminal: parser/session/UI fixes and new manifest props.
- Markdown: refined callout handling, icons toggling and embedded markdown interactions.
- Animation wiring cleanup and additional tests across text, terminal, markdown and animation suites.
- New examples: `examples/foliorenderer/` visual replica and `examples/demostration/` demo apps with screenshots.

### CI, versioning, releases and docs sync
- `VERSION` + `.up.json` define odometer versioning (MINOR/PATCH base-10, uncapped MAJOR) synchronized with `CMakeLists.txt`.
- `./up` command pack (Python 3 stdlib, modular commands): `version`, `deploy`, `cancel`, `revert`, `status`, `doctor`, `changelog`, `docs`, `config`, `release info`; Windows wrapper `up.cmd`.
- Changelog protocol `docs/changelog/changelog-<version>.md` (no frontmatter): short release body + `<!-- extended -->` + `## Extended version` / `### Area`; shared validator/extractor used by CLI and workflows.
- GitHub Actions `ci.yml` for Linux + native Windows MSVC builds/tests and `release.yml` for tag-driven SDK packaging (`bambooui-linux-x64-v<version>.zip`, `bambooui-windows-x64-v<version>.zip` with `bin/bamboo.dll`, `lib/bamboo.lib` and headers), GitHub Release publishing with changelog-derived notes and extended web link.
- Website docs loader (`bambooui-web/src/lib/docs.ts`) fetches `docs/en` and `docs/changelog` from this GitHub repository via the GitHub API, serves changelogs at `/docs/changelog-<version>` with full extended content, and the docs sync gate (`docs-sync.state`) controls deployment (`up docs enable|disable|status|deploy`).
- Docs updated: `docs/en/contributing/ci-and-releases.md`, `docs/changelog/README.md`, component/guide/reference pages, bilingual README maps.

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
