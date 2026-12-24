---
title: "Pending: per-component loading (dlopen)"
group: pendientes
order: 10
summary: "Step 2 of efficient loading: split components into modules loaded on demand. Pending until measuring whether the RSS savings justify the cost."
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

> 🌐 [Leer en español](../../es/pendientes/carga-por-componente.md)

# Pending: per-component loading (dlopen)

## Status

**Pending. Do not implement until measured.** This document keeps the design ready for when measurement justifies it.

## Measured context

After the first two steps (entry deferred to the first create, manifest parsed only on first use), Scrakk Studio native startup settled at **146–160 ms** to first frame, with the components phase at **1.1–3.3 ms** (startup log, 10 runs). In other words: the registry is no longer the bottleneck; the next thing would not save meaningful startup milliseconds.

The remaining gain would be **RSS**: code pages of components that are never created can still be resident today because everything lives in a single `libbamboo.so` and the linker packs code from different components into the same 4 KB pages.

## Proposal (step 2)

1. **Split by packs, not by individual component**: one module per pack with usage affinity (e.g., editor+code_editor, media: gif/image/effects, chrome: overlay/tooltip/contextmenu). Tiny components (base, text, button) stay in the core: splitting them would not save anything measurable.
2. **On-demand resolution**: the generated table maps each id to its json, module, and entry. The first `create(id)` resolves the module, loads it (dlopen via the loader that already exists in `src/hot/module.cpp`, with its ABI hash check), and from then on behaves like today.
3. **Clean degradation**: missing module or incompatible ABI → create returns an invalid element and logs the reason once (same contract as an unregistered id). Never crash because of a missing file.
4. **Manifests and clips remain core data**: JSON and animation bindings resolve without loading the module; only the builder lives in the module.

## Expected benefits

- File-backed RSS of components unused on the first frame: gone (the editor is the big case: in Scrakk the center starts on Welcome and the editor is not created until a file is opened).
- The main library shrinks and its load/relocation time drops for all apps.
- Per-app cost menu: each app links only the packs it uses.

## Costs and risks

- **First use with a hitch**: module loading and its relocations happen in the middle of a frame (opening a modal, an editor…). It must be measured; if noticeable, preload during idle after the first frame.
- **Packaging**: N files to locate next to the library (search paths, installation, RPATH) and ABI versioning between module and core (the hot-reload hash already handles the check).
- **Interaction with hot-reload**: component modules and reloadable app modules share infrastructure; precedence and unloading must be defined.
- **Cross dependencies**: e.g., the editor pulls in tree-sitter; the pack must declare that and degrade cleanly if missing.

## Intermediate alternative (without dlopen)

Order linking by component with `-ffunction-sections` (already enabled): group each component's code into its own pages so touching one builder does not fault other components' pages. It recovers part of the RSS without changing packaging. Measure before choosing.

## Decision gate

Do not implement until we have this measurement in Scrakk:

1. Which components are created before the first frame (instrument the first create per id with a timestamp — the benchmark trace already gives the spot).
2. Which file-backed pages attributable to components **not** created are resident at 10 s (per-file smaps of the library does not separate by component; it would require comparing against a build without the suspect pack).
3. Proposed threshold: if the estimated saving is less than 3 MB of RSS or the first-use hitch exceeds the frame budget, stick with step 1 and close this pending item.

## Related

- [Component system](../architecture/component-system.md) — current lazy registry (deferred entry and parsing steps).
- [Creating a component](../components/creating-a-component.md) — the folder contract does not change with dlopen.
