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

> 🌐 [Read in English](../../en/components/text.md)

# Text — `text`

Rich text with inline markdown, wrapping, ellipsis and line clamping.

- Manifiesto: `components/text/data/component.json` (id `text`, version `0.1.0`)
- API tipada: `registro: create("text", ui, props)`
- Cabecera: `include/bamboo/components/text/TextApi.hpp`

## Cómo se crea

El componente parsea markdown inline por defecto. No confundir con la primitiva text(s), que es un nodo pelado sin manifiesto (ver la guía de texto).

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("text", ui, Props{});
```

## Props del manifiesto

Tabla generada desde `components/text/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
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

## Fuentes: familias, Google Fonts y emoji a color

El texto se resuelve por **familia + peso + estilo** contra un registro de
caras cargadas (metadatos FreeType de cada archivo: familia, peso por estilo,
itálica). Sin familia explícita se usa la familia por defecto de la app o la
embebida; cualquier codepoint que la cara no cubra cae al fallback (otra cara
registrada que lo contenga, terminando en la fuente embebida).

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

- `load_font_file(path)` registra un archivo (TTF/OTF/TTC, todas sus caras).
- **Fuentes embebidas en el motor**: Inter (default de UI) y la cadena mono
  Obel Mono + Lilex viajan dentro de `libbamboo.so`; no dependen de archivos
  junto al ejecutable (licencias OFL en `assets/fonts/`).
- **Cambio de familia en caliente**: la caché de pintura de texto clavea por
  la cara *resuelta* (no por la heredada del nodo), así que
  `set_default_family(...)` re-shapa también el texto de ancho fijo (filas de
  lista, títulos de panel) sin reconstruir el árbol.
- **Genérica `monospace`**: resuelve Obel Mono → Lilex → JetBrains Mono →
  Fira Code → Cascadia Code → … (orden completo en
  [code_editor.md](code_editor.md)). Es el default del editor de código;
  `set_default_family` (UI) no la altera — el editor se cambia con la API de
  `code_editor`.
- Sin OpenSSL en el build, `load_google_fonts` devuelve `false` y todo sigue
  con las fuentes locales/embebida.
- **Emoji a color**: las caras con CBDT/COLR se detectan al registrar. El
  shaping segmenta secuencias completas (ZWJ, tonos de piel, banderas,
  keycaps) a la cara emoji, los strikes se decodifican (PNG vía stb_image,
  con downscale al tamaño pedido) y el shader los emite premultiplicados sin
  tinte. El atlas nunca se vacía a mitad de frame: si se llena, el clear se
  difiere a `begin_frame()` (los glyphs de ese frame salen en blanco en vez
  de corromper UVs ya emitidas).
- Verificación: `examples/font_test` (`bamboo_font_test_example`) pinta una
  familia por entorno con `FONT_FAMILY` / `FONT_CSS_URL` / `FONT_FILE`.

## Animaciones enlazadas

- Rol `enter` → clip `text/enter/fade_rise` (cableado automático por el registro).
- Rol `loop` → clip `text/loop/soft_breathe` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
