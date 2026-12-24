---
title: "Hot-reload"
group: guides
order: 130
summary: "Edit and see the change with the window open: BAMBOO_HOT builds the view as a shared module, the in-process REPL recompiles only what changed, and host state survives every swap."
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

> 🌐 [Leer en español](../../es/guides/hot-reload.md)

# Hot-reload

A BamboUI app is a normal program: it calls `App::run()` and never mentions
reloading in any line. With `BAMBOO_HOT` enabled (default ON), the
CMake helper also builds the view as a shared module and watches its
sources: saving a file recompiles only what changed, swaps the module
hot, and the open window already paints the new view. State (see
[State](state.md)) is not lost, because it lives in the window and not in the module.

## Enabling it: one line in your CMake

```cmake
bamboo_hot_enable(my_app
    VIEW_SOURCES main.cpp view.cpp cards/panel.cpp
    VIEW_FUNCTION bamboo_app_view      # opcional; default bamboo_app_view
    PCH_HEADERS <bamboo/bamboo.hpp>)   # opcional; headers pesados precompilados
```

This generates, inside the app target itself, everything the core needs
(paths, build target, roots to watch) without writing paths by hand, and
builds the view module with default visibility so the in-process REPL
can link against it.

## How a save travels to the screen

In phases, each measured and visible in the reload state:

1. **Detect** — the watcher sees the change and waits for the quiet period
   (`debounce_ms`, 25 ms by default via `BAMBOO_HOT_DEBOUNCE_MS`).
2. **Build** — two possible engines (below).
3. **Swap** — staging, dlopen, and ABI contract check: if the new module does not
   speak the same ABI as the core (different public headers, another
   compiler), it is rejected instead of crossing a broken layout.
4. **Live** — the window calls the new view on the next frame. If the
   app describes its window and theme with `bamboo_app_window()` /
   `bamboo_app_theme()` (optional weak functions), the host rereads them
   after the swap: editing the title, size, or a token in main.cpp is applied
   to the already open window, without restart.

Per-phase times: detect, compile, link, build, swap, and total, plus
generation, units, and reparsed chunks. A reload is only as fast as
its slowest phase, and the tool reports it per phase, not as a single number.

## The two engines

| Engine | What it does on save | Requires |
| --- | --- | --- |
| `build` (default) | Runs the module build and swaps it with dlopen | Only the normal toolchain |
| `repl` | Compiles in-process with the Clang interpreter and replaces only functions that changed: a declaration change in a card avoids a full link | Clang/LLVM development files (`BAMBOO_CLANG_ROOT`); without them reload still works via the build path, slower |

Opt-outs: `BAMBOO_HOT=OFF` disables the whole module (the app runs as a plain
binary) and `BAMBOO_HOT_REPL=OFF` turns off only the in-process path. Precompiling heavy
headers (`PCH_HEADERS`) trims the most per-save cost in apps with generated icon packs.

On native Windows (MSVC) the watcher polls file mtimes instead of using
inotify, and only the `build` engine is available: the in-process Clang REPL is
Linux-only. Because MSVC has no weak symbols, apps using `bamboo_hot_enable` on
Windows should define `bamboo_app_window()` and `bamboo_app_theme()` (as
`examples/text/main.cpp` does); the generated provider is exported from the
executable and resolved with `GetProcAddress`.

## The contract with the core

The module exports symbols by name that the core resolves without linking against
it: ABI, frame (to check it shares the same core), install of its own components
if it brings them, view build, and optional window/theme
(`include/bamboo/core/hot_module.hpp`). A module linking a private copy
of the core would build nodes in a frame the host never lays out: the
frame check detects it before swapping.

## What survives and what does not

- **Survives:** host state (`State`), keyed scroll offsets, persisted split
  ratios, and the window.
- **Does not survive:** anything the view stored in statics, globals, or module
  captures. If "everything reset on save", the data lived in the module:
  move it to `State`.
- **Rollback:** a half-saved file or compilation error keeps the previous
  generation alive. Swap never leaves a gap.

## Next steps

- [Development setup](../contributing/setup.md) — flag and system tests.
- [Architecture: component system](../architecture/component-system.md) — what reloads without recompiling (manifests and clips).
