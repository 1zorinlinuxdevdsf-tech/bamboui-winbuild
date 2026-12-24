---
title: "Component system"
group: architecture
order: 40
summary: "How a component is born: folder discovery in CMake, a generated table with embedded manifests, a C entry per component, and a generic registry that applies defaults without knowing any id."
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

> 🌐 [Leer en español](../../es/architecture/component-system.md)

# Component system

The component system is the piece that organizes the rest of the tree. Its
premise: **the core does not know that concrete components exist**. It knows
manifests (data), a meaningless props bag, and a generic builder
by id. Everything else — ids, names, props, animations — lives in folders.

## Configure-time discovery

`cmake/BambooComponents.cmake` (`bamboo_scan_components` function) is
the only entry point:

1. Finds `components/*/data/component.json` (with CONFIGURE_DEPENDS, so
   editing a manifest regenerates the table on reconfigure).
2. Validates per component: `data/ api/ syntax/ logic/ ui/` exist, the id
   matches the [a-z][a-z0-9_]* pattern and the folder name, and the entry
   (if present) matches the id. Any failure aborts configuration
   naming the component.
3. Collects the .cpp files from api/, syntax/, logic/, and ui/ as component
   sources.
4. Generates the registry table in the build: for each component, the manifest
   embedded literally as a raw string plus its C entry declaration.

Animations follow the same pattern in
`cmake/BambooAnims.cmake`: validates each clip's id and schema, rejects
duplicate ids, and embeds the clip table.

## Runtime registry

`load_components()` (the function that generates the table) installs each
component into the window's `ComponentRegistry`:

```cpp
registry.install(R"BAMBOO_text({...manifiesto...})BAMBOO_text",
                 &bamboo_component_entry_text);
```

Each C entry (exported by the `BAMBOO_COMPONENT_ENTRY` macro in the
component's folder) calls `register_builder(id, fn)` — but only
when the component is created for the first time, and the manifest is not
parsed until first use either: `install` stores only id + JSON + entry.
A component the app never touches pays neither parsing nor registration.
After the first presented frame, the host parses the remaining manifests
during idle (`preload_parsed()`, scheduled by `App::run` and by Embedded after
its first render): analysis of what is available is paid once the app is already
loaded, not during startup — and builders still do not run until first
use.
Manifest queries (`has`, `manifest`, `defaults`, animation bindings)
trigger parsing of that manifest (not the entry). From there on,
creating is always the same:

```cpp
Element create(id, ui, props):
    merge defaults del manifiesto; avisa de required ausentes
    props del llamante ganan sobre los defaults
    builder(ui, propsResultantes)
```

The registry also exposes animation bindings by role
(`animation(id, role)`) and defaults as a props bag for
introspection. It never includes a component header or names an id.

## Reloading without recompiling: manifests and clips

What is data is hot-reloaded with the window open:

- **Manifests**: the watcher in `src/component/watch.cpp` rereads
  component.json when it changes; a valid edit replaces the manifest
  while keeping the builder (new defaults and bindings on the next build),
  and a broken edit or one with a different id keeps the last good one and warns.
  Adding or removing a component is not data: it still requires a rebuild, because
  its compiled code and its row in the table are needed.
- **Clips**: `Anim::poll_assets()` rescans the animation roots at most every
  1 s (its polling interval) and rebuilds transactionally (see the
  [animations guide](../guides/animations.md)).

Code, on the other hand, is reloaded through the module hot-reload system
(see [Hot-reload](../guides/hot-reload.md)): the symbol contract that the
core resolves in the reloadable module includes installing the module's own components
when a module brings them along.

## Why all of this matters when designing

- **Adding a component = creating a folder.** Without touching CMakeLists, App, or
  any core header. The cost of a new piece is its folder and its doc
  page.
- **The registry is the stable API.** Hosts talk manifest and props;
  each component's typed API is C++ convenience over the same builder.
- **Defaults are visible.** The manifest is the single source of defaults:
  this documentation generates its tables from there, so docs and code cannot
  diverge silently.

## Next steps

- [Creating a component](../components/creating-a-component.md) — the contract step by step.
- [Manifest reference](../reference/manifests.md) — every field.
