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

# BamboUI Porter

Translates web UI (HTML + CSS) into BamboUI C++ (fluent `Element` code).

It is a **separate project inside BamboUI**: it does not modify, link against,
or include from the core. The only shared file is the dependency-free JSON
reader at `../src/json/json.hpp`.

The porter translates **UI only**. Application behaviour (JavaScript) is out of
scope: event-driven logic is written by hand in C++ after the port.

```
HTML + CSS ──▶ cascade ──▶ IR ──▶ codegen ──▶ *.cpp
                 │           │
                 └── equivalence registry (IDs) ──┘
```

## Build and run

```sh
cmake -S port -B port/build
cmake --build port/build

port/build/bui --port --web --to --native port/examples/button/index.html
```

That writes `port/examples/button/index_port.cpp`.

A `<link rel="stylesheet" href="...">` is resolved next to the page and
bundled automatically, so a page ports with its own CSS and no extra flags:

```sh
port/build/bui --port --web --to --native port/examples/1.html
```

`--css` is only for sheets the markup does not reference.

### Run the ported UI

`1.cpp` only builds elements: to see it you need a window. `examples/1_app.cpp`
is that window (a `main` that calls `build_port`) and links against the library
already built in `build/libbamboo.so`:

```sh
port/examples/run-1.sh --run
```

The script ports `1.html` + `1.css` -> `1.cpp`, compiles it with `1_app.cpp` and
opens the window. Without `--run` it only builds `port/build/1_demo`.

```
bui --port --web --to --native <page.html> [-o out.cpp]
    --css <file>        extra stylesheet to bundle (repeatable)
    --assets <dir>      map remote image URLs to files in <dir> (same name)
    --viewport <WxH>    size @media queries are evaluated for (default 1280x800)
    --registry <dir>    equivalence registry directory
    --components        emit native components instead of elements
    --name <fn>         generated function name (default: build_port)
    --print             write the generated code to stdout
```

The porter never touches the network. `--assets` only rewrites a remote URL
to a local file when one with the same name already exists, so images can be
downloaded first with the helper script:

```sh
port/scripts/fetch-assets.sh page.html assets/
port/build/bui --port --web --to --native page.html --css page.css --assets assets/
```

The generated file declares one function:

```cpp
Element build_port(Ui& ui, Element root);
```

`root` is the node the host already created; the port fills it. In elements
mode `ui` is unused (`--components` uses it to create native components).

## The registry

Every CSS property owns a stable numeric ID, and both directions of the port
resolve through that ID — never against each other:

```
css "border-radius" ──┐
                      ├──▶ PropEntry #37 ──▶ Style::radius ──▶ .rounded()
Element::rounded() ───┘
```

| file | contents |
| --- | --- |
| `registry/properties.json` | CSS property → ID → Element mutator / component prop, or a gap reason |
| `registry/values.json` | CSS keyword → BamboUI enum member (`Justify`, `Align`, `FontWeight`, `TextAlign`) and manifest string |
| `registry/tags.json` | HTML equivalence: roles per tag (block/text/inline/skip/void/raw), native component + content prop + attribute→prop map, type overrides (`input type=submit` → button), inline markdown wrappers, named entities and list markers |
| `registry/gaps.json` | catalogue of known gaps and their degradation strategy |

Examples:

| path | what it covers |
| --- | --- |
| `examples/button/` | one black rounded button, hover state |
| `examples/1.html` + `1.css` → `1.cpp` | card, avatar, badge, divider, two buttons: 106 declarations, 0 gaps |
| `examples/html5example/index.html` → `index_port.cpp` | HTML5 example page: header, nav, lists, table, form (inputs/textarea/submit), details, code block: 451 declarations, 18 gaps |

Adding a property is a data change: one row in `properties.json` (plus value
mappings if the property takes keywords). No engine code needs to change.

## Coverage and gaps

The porter never drops a declaration silently. Each run reports:

```
mapped  19 declarations
states  2
gaps    0
```

A gap means "the web platform has this and BamboUI does not (yet)": `display:
grid`, `position: sticky`, `text-decoration`, per-side borders, `transform`,
viewport units, CSS variables. The report names the property and the reason,
and `gaps.json` records the planned degradation.

## Layout inference

BamboUI has no HTML flow, so the pipeline approximates it:

- `<html>` + `<body>` (synthesized when the markup omits it) → the ported root,
  so the page background, ink color and overflow survive
- the document root always enables scrolling, so a long page is reachable
- `overflow` / `overflow-x` / `overflow-y` → scroll viewport plus axis and bar mode
- block containers → `flex_col()`
- inline runs → one `row()` with `wrap()`
- inline markup (`strong`, `em`, `code`, `a`) → `txt::markdown::parse` runs on a
  `text()` node, so links and emphasis render styled
- `float: left` / `float: right` → a row where the float is a fixed-width first
  column and a growing `spacer()` pushes right floats to the far edge
- `linear-gradient(a, b)` → `.bg_gradient(a, b, angle)`
- `<ul>` / `<ol>` items → `• ` / `1. ` prefixes, suppressed by `list-style: none`
- `display:flex` honours `flex-direction`, `justify-content`, `align-items`
- `flex` shorthand expands onto `flex-grow` / `flex-shrink` / `flex-basis`
- selectors: `*`, `:root`, descendant / child (`>`) / sibling (`+`, `~`), `:not()`,
  `:first-child` / `:last-child`, and `:hover` captured as a paint state
- custom properties (`var(--token, fallback)`) resolve through inheritance, and
  `calc()` is folded when it does not mix units

This is deliberately local to the IR; nothing in the core layout engine changes.

## Tests

```sh
port/tests/run.sh
```

- golden diff: `tests/golden/button.cpp`
- syntax check of the generated C++ against the real headers
  (`g++ -fsyntax-only -Iinclude -Ibuild/generated`), in both emit modes

## Status

| phase | state |
| --- | --- |
| registry (properties/values/tags/gaps) | done |
| CSS front-end: selectors, cascade, shorthand, inheritance | done |
| HTML front-end | done |
| IR + layout inference | done |
| codegen (elements and components) | done |
| states (`:hover`) | done for paint properties |
| custom properties (`var()`) and `calc()` | done (calc folds single-unit expressions) |
| combinator selectors (`>`, `+`, `~`) | done |
| diagnostics / coverage report | done |
| native → web (F6) | not implemented yet |
| `@media (prefers-color-scheme: dark)` | applied (matches the dark host theme) |
| `@media` width/height queries | evaluated against `--viewport` (default 1280x800) |
| `var()`, `calc()`, `min()`/`max()`/`clamp()` | folded at port time |
| `vw`/`vh`/`vmin`/`vmax`, `rem`/`em` | folded against the target viewport |
| `:lang()` | matched against the nearest `lang` attribute |
| logical `margin-inline`/`padding-block`/... | mapped to physical sides |
| inline `<svg>` | serialized into `.icon_svg()`, `currentColor` tinted from CSS `color` |
| `box-shadow: inset 0 0 0 Npx color` | emitted as the equivalent border ring |
| single-column `grid` | exact flex column; multi-track grids use a wrapping row |
| `float` inside a flex parent | ignored (CSS floats do not apply to flex items) |
| `fieldset` inline rows | registry role `row_nowrap`, emitted as a non-wrapping row |
| attribute selectors (`[class*=]`, `[class^=]`, ...) | matched in the cascade |
| mixed `calc()` (`%` + `px`) | percentage term kept, pixel remainder approximated |
| nested `clamp()`/`calc()` in custom properties | folded innermost-first |
| `aspect-ratio` and percentage-padding boxes | real layout axis, or intrinsic image ratio |
| `text-wrap: balance` | balanced line breaks in the text layout |
| `em` letter-spacing | resolved against the element font size |
| `border-radius: 50%` | clamped to the pill/circle equivalent |
| animations / keyframes | reported as gaps |
