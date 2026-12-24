---
title: "Text (text)"
group: components
order: 220
summary: "Rich text with inline markdown, wrapping, ellipsis and line clamping."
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

> 🌐 [Leer en español](../../es/components/text.md)

# Text — `text`

Rich text with inline markdown, wrapping, ellipsis and line clamping.

- Manifest: `components/text/data/component.json` (id `text`, version `0.1.0`)
- Typed API: `registry: create("text", ui, props)`
- Header: `include/bamboo/components/text/TextApi.hpp`

## How it is created

The component parses inline markdown by default. Do not confuse it with the `text(s)` primitive, which is a bare node without a manifest (see the text guide).

Through the registry (manifest defaults + your props on top):

```cpp
Element el = ui.components().create("text", ui, Props{});
```

## Manifest props

Table generated from `components/text/data/component.json`: exact type and default from the manifest. An empty color string means the theme token the component sets for that prop.

| Prop | Type | Default |
| --- | --- | --- |
| `value` | string | `""` |
| `size` | number | `15` |
| `weight` | string | `"regular"` |
| `line_height` | number | `1.35` |
| `letter_spacing` | number | `0` |
| `align` | string | `"start"` |
| `wrap` | string | `"wrap"` |
| `line_clamp` | number | `0` |
| `markdown` | boolean | `true` |
| `selectable` | boolean | `true` |

## Fonts: families, Google Fonts, and color emoji

Text is resolved by **family + weight + style** against a registry of
loaded faces (FreeType metadata from each file: family, style weight,
italic). Without an explicit family, the app's default family or the
embedded one is used; any codepoint the face does not cover falls back to
another registered face that contains it, ending at the embedded font.

```cpp
#include <bamboo/components/text/TextApi.hpp>

// Escanea las carpetas de fuentes del sistema y registra cada familia.
bamboo::txt::api::scan_system_fonts();

// Descarga un css2 de Google Fonts (TTF vía UA clásico), lo cachea en
// ~/.cache/bamboo/fonts y registra todas sus caras (pesos/estilos).
bool ok = bamboo::txt::api::load_google_fonts(
    "https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600;700&display=swap");

// Familia por defecto para todo el texto sin familia propia.
bamboo::txt::api::set_default_family("Inter");

// Por nodo:
Element el = text("Hola");
el.font_family("JetBrains Mono").font_weight(FontWeight::SemiBold);
```

- `load_font_file(path)` registers a file (TTF/OTF/TTC, all its faces).
- **Engine-embedded fonts**: Inter (UI default) and the mono chain
  Obel Mono + Lilex travel inside `libbamboo.so`; they do not depend on files
  next to the executable (OFL licenses in `assets/fonts/`).
- **Hot family change**: the text paint cache keys by the *resolved* face
  (not the node's inherited one), so `set_default_family(...)` also re-shapes
  fixed-width text (list rows, panel titles) without rebuilding the tree.
- **Generic `monospace`**: resolves Obel Mono → Lilex → JetBrains Mono →
  Fira Code → Cascadia Code → … (full order in
  [code_editor.md](code_editor.md)). It is the code editor's default;
  `set_default_family` (UI) does not alter it — the editor is changed with the
  `code_editor` API.
- Without OpenSSL in the build, `load_google_fonts` returns `false` and
  everything keeps working with local/embedded fonts.
- **Color emoji**: CBDT/COLR faces are detected on registration. Shaping
  segments complete sequences (ZWJ, skin tones, flags, keycaps) to the
  emoji face, strikes are decoded (PNG via stb_image, downscaled to the
  requested size), and the shader emits them premultiplied without tint. The
  atlas is never cleared mid-frame: if it fills, the clear is deferred to
  `begin_frame()` (that frame's glyphs come out blank instead of corrupting
  already emitted UVs).
- Verification: `examples/font_test` (`bamboo_font_test_example`) paints one
  family from the environment with `FONT_FAMILY` / `FONT_CSS_URL` / `FONT_FILE`.

## Bound animations

- Role `enter` → clip `text/enter/fade_rise` (automatic wiring by the registry).
- Role `loop` → clip `text/loop/soft_breathe` (automatic wiring by the registry).

They are manifest data: changing them hot-reloads with the window open. Full catalog and inspiration in [Animation catalog](../guides/animations-catalog.md) and [animations guide](../guides/animations.md).

## Related

- [Component index](README.md)
- [Creating a component](creating-a-component.md)
- [Manifest reference](../reference/manifests.md)
