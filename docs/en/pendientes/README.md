---
title: "Pending work"
group: pendientes
order: 0
summary: "Future work that is decided but not implemented yet, with its rationale and decision gate."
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

> 🌐 [Leer en español](../../es/pendientes/README.md)

# Pending work

Things investigated and **deliberately half-decided**: there is a plan, but the evidence or the moment to build them is missing. Nothing here is promised as available today.

| Document | Status |
| --- | --- |
| [Per-component loading (dlopen)](carga-por-componente.md) | Pending — step 1 (deferred parsing + entry) is already done; this is step 2, blocked until we measure whether it pays off. |
| [Liquid glass](liquid-glass.md) | Implemented — port of the single-lens path with real mips, mirror, cursor light, and hover; cohesion, droplets, radial/bezel bends, and non-rectangular shapes remain. |
| [Obsidian / NSH-level Markdown](markdown.md) | Implemented phases 0–3 and 5; phase 4 delivered block-level editing/Live Preview with stable block ids and transactions. In-node conceal and variable-height lines in `code_editor` remain future work. |
| [App effects: roadmap](effects-roadmap.md) | Research + priorities: vibrancy/materials, grain/dither, shimmer, border beam, inner shadow, glow, edge fade, spotlight, mesh gradients, and the rest. No code. |

## Already done on this line

Efficient component loading already has two steps in the core:

1. Each component's C entry is called only on its first `create(id)`.
2. The JSON manifest is not parsed in `install` either: it is parsed on first use.
3. The remaining manifests are pre-parsed after loading the app (`preload_parsed()` scheduled after the first frame), outside the startup path.

The linked document describes the possible third step (loadable modules) and why it is not done yet.
