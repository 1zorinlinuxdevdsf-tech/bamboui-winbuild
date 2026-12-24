---
title: "Porter (HTML/CSS to C++)"
group: guides
order: 140
summary: "The bui project translates a web page into BamboUI Element code: ID-based equivalence registry, gap report without silence, and two emission modes. Translates UI, not JS behavior."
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

> 🌐 [Leer en español](../../es/guides/porter.md)

# Porter (HTML/CSS to C++)

The porter lives in `port/` and is a separate project inside BamboUI:
it does not touch, link, or include anything from the core; the only shared file is the dependency-free JSON
reader (`src/json/json.hpp`). It translates
**only UI**: behavior (JS) is written by hand in C++ afterward.

```text
HTML + CSS ──▶ cascada ──▶ IR ──▶ codegen ──▶ *.cpp
                 │           │
                 └── registro de equivalencias (IDs) ──┘
```

## Build and port

```bash
cmake -S port -B port/build
cmake --build port/build

# Una página con su <link rel=stylesheet> se porta sola, con su CSS:
port/build/bui --port --web --to --native port/examples/button/index.html
# → escribe port/examples/button/index_port.cpp
```

CLI options (exactly as declared in `port/README.md`):

| Flag | What it does |
| --- | --- |
| `-o out.cpp` | Output file (default: next to the page, `_port` suffix) |
| `--css <file>` | Extra stylesheet to bundle (repeatable); only for CSS not referenced by markup |
| `--assets <dir>` | Maps remote image URLs to local files of the same name in that dir |
| `--viewport WxH` | Size for evaluating `@media` (default 1280x800) |
| `--registry <dir>` | Equivalence registry directory |
| `--components` | Emit native components instead of elements |
| `--name <fn>` | Generated function name (default: build_port) |
| `--print` | Write code to stdout instead of a file |
| `--from/--to <web|native>` | Mode selectors (usual invocation is `--port --web --to --native`) |
| `--select` | Interactively choose HTML/CSS files |
| `--dir <path>` | Directory to scan in `--select` mode (default: .) |
| `-h, --help` | Show CLI help |

The porter never touches the network. For remote images, download them first with
the included helper and map the folder: `port/scripts/fetch-assets.sh
page.html assets/`.

## What it generates

The file declares a function that receives the root node already created by the host
and fills it:

```cpp
Element build_port(Ui& ui, Element root);
```

In elements mode, `ui` is unused; in components mode it is used (creates native
components). To see the result you need a window: the script
`port/examples/run-1.sh --run` ports, compiles against the already built library, and opens
the window; without `--run` it only leaves the demo binary.

## The registry: equivalence is an ID, not a string

Each CSS property has a stable numeric ID, and both directions of
the port resolve through that ID, never one against the other:

```text
css "border-radius" ──┐
                      ├──▶ PropEntry #37 ──▶ Style::radius ──▶ .rounded()
Element::rounded() ───┘
```

| File | Contents |
| --- | --- |
| `registry/properties.json` | CSS property → ID → Element mutator or component prop, or gap reason |
| `registry/values.json` | CSS keyword → BamboUI enum member (Justify, Align, FontWeight, TextAlign) and manifest string |
| `registry/tags.json` | HTML equivalence: roles per tag, native component + content prop, attribute→prop map, inline markdown wrappers |
| `registry/gaps.json` | Catalog of known gaps and their degradation strategy |

Adding a property is a data change: one row in properties.json (plus
value mappings if it has keywords). No engine code changes.

## Never discards silently

Each run reports coverage:

```text
mapped  19 declarations
states  2
gaps    0
```

A gap means "the web has this and BamboUI does not yet": the report names
the property and reason, and gaps.json records the planned degradation. The tree
examples illustrate it: the complete example page reports 451
declarations with 18 named gaps, versus 0 gaps for the simple card. The detailed
status (custom properties, calc, width @media, float, single-column grid, balance, inline SVG…) lives in the status table of
`port/README.md` and this guide does not duplicate it.

## Layout inference

BamboUI has no HTML flow, so the pipeline approximates it, only in IR:

- html/body (synthesized if missing) → ported root, with live background, ink, and overflow.
- The document root always enables scroll: a long page can be reached.
- Block containers → flex column; inline runs → a row with wrap.
- Inline markup (strong, em, code, a) → markdown runs on a text node.
- Left/right float → row with fixed column and `spacer()` pushing.
- linear-gradient → bg_gradient; bulleted or numbered lists unless list-style none.
- Selectors: *, :root, descendant, child, siblings, :not(), first/last-child, and :hover as paint state.

## Tests

```bash
port/tests/run.sh
```

Includes a golden diff against expected output and syntax checking of the generated
C++ against the real headers, in both emission modes.

## Next steps

- Start with the `port/examples/button/` example: it is the porter's hello world.
- Full coverage status: `port/README.md` in the repo.
