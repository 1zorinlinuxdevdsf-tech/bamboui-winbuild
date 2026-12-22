---
title: "Markdown (markdown)"
group: components
order: 225
summary: "Vista de lectura de markdown de nivel Obsidian: parser CommonMark + GFM con extensiones (wikilinks, callouts, highlights, tags, math, frontmatter, footnotes), renderer por bloques con selección, código resaltado, tablas, outline con anclas y streaming incremental."
---

# Markdown — `markdown`

Un documento markdown completo, con la tipografía de lectura del tema y
selección de texto real. El parser y el renderer viven en el componente; el
core solo aporta primitivas (`text` con runs, `div`, `grid`, scroll).

- Manifiesto: `components/markdown/data/component.json` (id `markdown`)
- API tipada: `include/bamboo/components/markdown/MarkdownApi.hpp`
- Modelo: `MarkdownDocument.hpp` · Props y eventos: `MarkdownTypes.hpp`
- Implementación: `components/markdown/{syntax,logic,ui,api}/`
- Ejemplo vivo: cards **Markdown**, **Markdown streaming** y **Markdown
  outline** de `bamboo_text_example` (`examples/text/cards/markdown.cpp`)

## Qué cubre

| Bloque | Render |
| --- | --- |
| Párrafo y título (1–6) | Nodo de texto con runs; los títulos llevan ancla `key#slug` |
| Listas ordenadas y con viñetas, anidadas | Fila con celda de marcador (chrome) + columna de contenido |
| Task list `- [ ]` / `- [x]` | Casilla clicable; sin handler, el estado se guarda en `Ui` |
| Cita | Barra lateral + contenido |
| Callout `> [!tipo]± Título` | Caja tintada por tipo, icono, título y plegado |
| `<details><summary>` | Caja plegable con resumen |
| Código con fence e indentado | Caja con cabecera, lenguaje, **Copy**, scroll horizontal y resaltado |
| Tabla GFM | `grid` de columnas iguales, cabecera tintada y alineación por columna |
| Separador `---` | Línea de 1 px |
| Math `$$…$$` | TeX convertido a Unicode, centrado |
| Frontmatter YAML | Caja de propiedades clave/valor |
| HTML de bloque | Se muestra como texto mono atenuado (no se ejecuta) |
| Footnotes | Sección al final, numerada por orden de referencia |
| Edición | Clic en un bloque → su fuente crudo; cada tecla se injerta en el fuente; Esc vuelve a la vista rica |

| Inline | Render |
| --- | --- |
| `**strong**`, `*em*`, `***ambos***`, `~~strike~~` | Peso, cursiva, tachado |
| `==highlight==` | Fondo de marcador |
| `` `code` `` | Fondo + familia monoespaciada (`TextRun::font_family`) |
| `[texto](href)`, autolinks, URLs desnudas, referencias | Run de enlace con caja de hit y apertura por el sistema |
| `[[nota#sección\|alias]]` | Enlace wiki (evento `LinkKind::Wiki`) |
| `![[nota]]` | Embed resuelto por el host o chip de enlace |
| `#tag` | Chip clicable (`LinkKind::Tag`) |
| `$tex$` | Unicode (`α²`, `ℝ`, `√x`, `a⁄b`) |
| `<kbd>`, `<sup>`, `<sub>`, `<mark>`, `<b>`, `<i>`, `<br>` | Estilo equivalente |
| `:rocket:` y ~90 shortcodes | Emoji Unicode |
| `&copy;`, `&#65;` | Entidades decodificadas |
| Saltos duros y suaves | `\n` real / espacio |

## Lo más simple

```cpp
#include <bamboo/components/markdown/MarkdownApi.hpp>

Element doc = markdown::view(ui, readme);
```

El parse se cachea por fuente y opciones (`parse_cached`), así que llamarlo
en cada build no vuelve a parsear si el texto no cambió.

Por el registro, con las props del manifiesto:

```cpp
Element doc = ui.components().create(
    "markdown", ui,
    Props{}.set("source", readme).set("scroll", true).set("key", "readme"));
```

## Props del manifiesto

La forma por registro (`create("markdown", …)`) acepta estas props, con los
defaults exactos de `components/markdown/data/component.json`:

| Prop | Tipo | Default | Equivale a |
| --- | --- | --- | --- |
| `source` | string | `""` | `ViewProps::source` |
| `key` | string | `"md"` | Namespace de estado, anclas y scroll |
| `selectable` | boolean | `true` | Selección de texto |
| `streaming` | boolean | `false` | Reparar marcas + streaming |
| `streaming_caret` | string | `"block"` | Indicador: `block`, `none` o `svg` |
| `streaming_svg` | string | `""` | SVG custom cuando `streaming_caret` es `svg` |
| `streaming_svg_width` | number | `0` | Ancho del SVG (0 = automático) |
| `streaming_svg_height` | number | `0` | Alto del SVG (0 = automático) |
| `streaming_color` | string | `""` | Tinte del indicador (vacío = `theme.primary`) |
| `scroll` | boolean | `false` | Viewport propio |
| `copy_button` | boolean | `true` | Botón Copy |
| `line_numbers` | boolean | `false` | Gutter del código |
| `highlight` | boolean | `true` | Resaltado incorporado |
| `show_properties` | boolean | `true` | Caja de frontmatter |
| `footnotes_section` | boolean | `true` | Sección de footnotes |
| `code_max_height` | number | `0` | Alto máximo con scroll |
| `gfm` | boolean | `true` | Tablas, tareas, strike, autolinks, footnotes |
| `obsidian` | boolean | `true` | Wikilinks, embeds, callouts, `==mark==`, tags, comentarios |
| `math` | boolean | `true` | `$…---
title: "Markdown (markdown)"
group: components
order: 225
summary: "Vista de lectura de markdown de nivel Obsidian: parser CommonMark + GFM con extensiones (wikilinks, callouts, highlights, tags, math, frontmatter, footnotes), renderer por bloques con selección, código resaltado, tablas, outline con anclas y streaming incremental."
---

# Markdown — `markdown`

Un documento markdown completo, con la tipografía de lectura del tema y
selección de texto real. El parser y el renderer viven en el componente; el
core solo aporta primitivas (`text` con runs, `div`, `grid`, scroll).

- Manifiesto: `components/markdown/data/component.json` (id `markdown`)
- API tipada: `include/bamboo/components/markdown/MarkdownApi.hpp`
- Modelo: `MarkdownDocument.hpp` · Props y eventos: `MarkdownTypes.hpp`
- Implementación: `components/markdown/{syntax,logic,ui,api}/`
- Ejemplo vivo: cards **Markdown**, **Markdown streaming** y **Markdown
  outline** de `bamboo_text_example` (`examples/text/cards/markdown.cpp`)

## Qué cubre

| Bloque | Render |
| --- | --- |
| Párrafo y título (1–6) | Nodo de texto con runs; los títulos llevan ancla `key#slug` |
| Listas ordenadas y con viñetas, anidadas | Fila con celda de marcador (chrome) + columna de contenido |
| Task list `- [ ]` / `- [x]` | Casilla clicable; sin handler, el estado se guarda en `Ui` |
| Cita | Barra lateral + contenido |
| Callout `> [!tipo]± Título` | Caja tintada por tipo, icono, título y plegado |
| `<details><summary>` | Caja plegable con resumen |
| Código con fence e indentado | Caja con cabecera, lenguaje, **Copy**, scroll horizontal y resaltado |
| Tabla GFM | `grid` de columnas iguales, cabecera tintada y alineación por columna |
| Separador `---` | Línea de 1 px |
| Math `$$…$$` | TeX convertido a Unicode, centrado |
| Frontmatter YAML | Caja de propiedades clave/valor |
| HTML de bloque | Se muestra como texto mono atenuado (no se ejecuta) |
| Footnotes | Sección al final, numerada por orden de referencia |

| Inline | Render |
| --- | --- |
| `**strong**`, `*em*`, `***ambos***`, `~~strike~~` | Peso, cursiva, tachado |
| `==highlight==` | Fondo de marcador |
| `` `code` `` | Fondo + familia monoespaciada (`TextRun::font_family`) |
| `[texto](href)`, autolinks, URLs desnudas, referencias | Run de enlace con caja de hit y apertura por el sistema |
| `[[nota#sección\|alias]]` | Enlace wiki (evento `LinkKind::Wiki`) |
| `![[nota]]` | Embed resuelto por el host o chip de enlace |
| `#tag` | Chip clicable (`LinkKind::Tag`) |
| `$tex$` | Unicode (`α²`, `ℝ`, `√x`, `a⁄b`) |
| `<kbd>`, `<sup>`, `<sub>`, `<mark>`, `<b>`, `<i>`, `<br>` | Estilo equivalente |
| `:rocket:` y ~90 shortcodes | Emoji Unicode |
| `&copy;`, `&#65;` | Entidades decodificadas |
| Saltos duros y suaves | `\n` real / espacio |

## Lo más simple

```cpp
#include <bamboo/components/markdown/MarkdownApi.hpp>

Element doc = markdown::view(ui, readme);
```

El parse se cachea por fuente y opciones (`parse_cached`), así que llamarlo
en cada build no vuelve a parsear si el texto no cambió.

Por el registro, con las props del manifiesto:

```cpp
Element doc = ui.components().create(
    "markdown", ui,
    Props{}.set("source", readme).set("scroll", true).set("key", "readme"));
```

 y `$…$` |
| `frontmatter` | boolean | `true` | YAML inicial |
| `emoji` | boolean | `true` | `:shortcode:` |
| `html` | boolean | `true` | Etiquetas inline conocidas y `<details>` |
| `size` | number | `0` | `typography.size` (0 = tema) |
| `line_height` | number | `1.6` | `typography.line_height` |
| `max_width` | number | `0` | `typography.max_width` |
| `virtualize` | boolean | `false` | Montar solo la ventana visible |
| `virtual_width` | number | `0` | Ancho del viewport |
| `virtual_height` | number | `0` | Alto del viewport |
| `virtual_overscan` | number | `400` | Margen montado |

`editing` y `on_edit` no están en el manifiesto: son parte de la API tipada
porque necesitan callbacks C++.

## API tipada: `ViewProps`

```cpp
markdown::ViewProps p;
p.source = note;                 // o p.document = markdown::parse_cached(note)
p.key = "readme";                // namespace de estado, anclas y scroll
p.options.gfm = true;            // tablas, tareas, strike, autolinks, footnotes
p.options.obsidian = true;       // [[wiki]], ![[embed]], callouts, ==mark==, #tags, %%comentarios%%
p.options.math = true;           // $inline$ y $$bloque$$
p.options.frontmatter = true;    // --- YAML --- al principio
p.options.emoji = true;          // :shortcode:
p.options.html = true;           // <kbd>, <sup>, <sub>, <details>; el resto se muestra crudo

p.typography.size = 15.0f;       // 0 = theme.font_size
p.typography.line_height = 1.6f;
p.typography.block_gap = 0.0f;   // 0 = 0.85 × size
p.typography.heading_weight = FontWeight::SemiBold;
p.typography.max_width = 720.0f; // medida de lectura; 0 = todo el ancho
p.typography.code_family = "monospace";

p.selectable = true;             // selección entre bloques (el chrome queda fuera)
p.streaming = false;             // repara marcas abiertas y habilita el indicador
p.streaming_caret = markdown::StreamingCaretMode::Block; // Block | None | Svg
p.streaming_svg = "<svg ...>";   // indicador custom cuando streaming_caret = Svg
p.streaming_svg_width = 18.0f;   // 0 = automático (1.2 × size)
p.streaming_svg_height = 18.0f;  // 0 = automático (1.2 × size)
p.streaming_color = colors::transparent; // transparente = theme.primary
p.scroll = false;                // envuelve el documento en su propio viewport
p.copy_button = true;            // botón Copy en los bloques de código
p.line_numbers = false;
p.highlight = true;
p.show_properties = true;
p.footnotes_section = true;
p.virtualize = false;             // solo monta los bloques del viewport
p.virtual_width = 720.0f;         // tamaño del viewport, para la ventana
p.virtual_height = 600.0f;
p.virtual_overscan = 400.0f;      // px montados arriba y abajo

p.editing = false;               // clic en un bloque para editar su fuente
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text);   // el host manda
};
p.code_max_height = 0.0f;        // > 0: scroll vertical dentro del bloque
p.embed_depth = 3;               // ![[nota]] anidados antes de caer al chip

Element doc = markdown::view(ui, p);
```

### Tipografía y colores

`Typography` es opcional por campo: un tamaño `0` o un color transparente se
resuelven desde el tema actual, así que `ViewProps{}` ya se ve como el resto
de la app.

| Campo | Default | Uso |
| --- | --- | --- |
| `size` | `0` (tema) | Cuerpo |
| `line_height` | `1.6` | Interlineado del cuerpo |
| `block_gap` | `0` (0.85 × size) | Separación entre bloques |
| `heading_scale` | `{2.0, 1.55, 1.3, 1.12, 1.0, 0.92}` | Tamaño de h1…h6 |
| `heading_weight` | `SemiBold` | Peso de los títulos |
| `font_family` | vacío (tema) | Familia del cuerpo |
| `code_family` | `"monospace"` | Familia del código |
| `code_scale` | `0.9` | Tamaño del código sobre el cuerpo |
| `max_width` | `0` | Ancho máximo centrado |
| `text`, `muted`, `heading`, `link`, `border`, `code_bg`, `mark_bg`, `tag_bg`, `quote_bar` | transparente | Tokens del tema |
| `syntax` | transparente | Colores por token del código (ver abajo) |

### Colores del código

La paleta por defecto ya distingue tema claro y oscuro. Para cambiar solo
algunos tokens:

```cpp
p.typography.syntax.keyword = rgb(0xFF7AB6);
p.typography.syntax.string = rgb(0x9ECE6A);
p.typography.syntax.comment = with_alpha(t.fg_muted, 0.8f);
```

Campos: `keyword`, `type`, `function`, `string`, `number`, `comment`,
`constant`, `op`, `punctuation`, `property`, `tag`, `attribute`,
`inserted`, `deleted` y `heading`. Un color transparente conserva el de la
paleta.

## Edición por bloques

La fuente sigue siendo la verdad. Con `editing = true` y un `on_edit`, cada
bloque de nivel superior se puede abrir para editar su markdown crudo:

```cpp
std::string source = note;                  // tu buffer, con la vida que quieras

markdown::ViewProps p;
p.source = source;
p.editing = true;
p.on_edit = [&](uint32_t begin, uint32_t end, std::string_view text) {
    source.replace(begin, end - begin, text);   // rangos en bytes del fuente
    save(source);
};
p.key = "note";
Element doc = markdown::view(ui, p);
```

- **Clic** en un párrafo, título, lista, cita, callout, tabla o fence abre ese
  bloque con su texto original, en una caja con el foco y el caret al final.
- **Cada pulsación** llama a `on_edit(begin, end, text)` con el rango exacto
  del bloque en el fuente actual y el texto nuevo completo. El host hace el
  `replace`; el componente no guarda punteros a tu string.
- **Esc** cierra la edición y vuelve a la vista rica (el handler `on_escape`
  del nodo, ya integrado con el core).
- El bloque editado se ve como fuente (marcas incluidas); el resto del
  documento se re-renderiza en vivo con cada cambio, incluidas las marcas
  nuevas (`**` → negrita al salir).
- Los bloques anidados no se editan por separado: el bloque superior es la
  unidad, así los rangos son exactos y no hay ambigüedad con las marcas de
  lista o cita.
- Sin `on_edit`, `editing` no hace nada. Es seguro dejarlo encendido en una
  vista de solo lectura.
- La edición no está pensada para combinarse con `document` pre-parseado:
  pasa `source` y deja que el host lo actualice.

Es edición **por bloques**: el fuente del bloque está a la vista mientras lo
editas. El conceal estilo Obsidian (ocultar `**` fuera del caret dentro de un
mismo nodo editable) necesita runs editables en el core y queda como fase 4
del plan.

## Estilo por partes: `Parts`

Cada hook recibe el `Element` de esa parte **después** del estilo por defecto,
así que puede cambiar cualquier cosa (fondo, borde, radio, tipografía…).

```cpp
p.parts.document = [](Element& e) { e.p(24.0f); };
p.parts.paragraph = [](Element& e) { e.letter_spacing(0.1f); };
p.parts.heading[0] = [](Element& e) { e.text_color(rgb(0x9B87F5)); };
p.parts.callout = [](Element& e) { e.rounded(14.0f); };
p.parts.callout_type["warning"] = [](Element& e) { e.border(2.0f, rgb(0xE0A400)); };
p.parts.code_block = [](Element& e) { e.bg(rgba(0x111111, 220)); };
p.parts.code_header = [](Element& e) { e.bg(colors::transparent); };
p.parts.table = [](Element& e) { e.border(1.0f, rgb(0x2A2A2A)); };
p.parts.table_header_cell = [](Element& e) { e.bg(rgba(0xFFFFFF, 10)); };
p.parts.list_marker = [](Element& e) { e.w(24.0f); };
p.parts.rule = [](Element& e) { e.bg(rgb(0x333333)); };
p.parts.image = [](Element& e) { e.rounded(16.0f); };
p.parts.properties = [](Element& e) { e.bg(rgba(0xFFFFFF, 6)); };
p.parts.footnotes = [](Element& e) { e.pt(24.0f); };
```

Partes disponibles: `document`, `paragraph`, `heading[6]`, `quote`,
`callout`, `callout_type[<tipo>]`, `code_block`, `code_header`, `math_block`,
`list`, `list_item`, `list_marker`, `table`, `table_header_cell`,
`table_cell`, `rule`, `image`, `properties`, `footnotes`.

## Eventos

### Enlaces — `on_link`

Recibe **todos** los clics en runs de enlace y devuelve `true` si los manejó:

```cpp
p.on_link = [&](const markdown::LinkEvent& link) {
    switch (link.kind) {
        case markdown::LinkKind::External: open_url(link.href); return true;
        case markdown::LinkKind::Wiki:     open_note(link.target); return true;
        case markdown::LinkKind::Tag:      search_tag(link.target); return true;
        default:                           return false; // anclas y footnotes
    }
};
```

| `LinkKind` | `href` | `target` / `fragment` |
| --- | --- | --- |
| `External` | URL tal cual | `target` = URL |
| `Anchor` | `#slug` | `target` = `slug` |
| `Wiki` | `nota#sección` | `target` = `nota`, `fragment` = `sección` |
| `Footnote` | etiqueta | `target` = etiqueta |
| `Tag` | `tag` | `target` = `tag` |

Sin handler (o devolviendo `false`):

- **anclas** hacen `Ui::scroll_into_view(key + "#" + slug)`;
- **footnotes** hacen scroll a `key + "#fn-" + etiqueta`;
- **wiki** y **tag** se consumen sin abrir nada;
- **externos** caen al abridor del sistema (`platform::open_url`).

### Tareas — `on_task_toggle`

```cpp
p.on_task_toggle = [&](const markdown::TaskEvent& task) {
    markdown::toggle_task(source, task.offset, task.checked); // fuente propia
    save(source);
};
```

`task.offset` es el byte exacto del carácter entre corchetes en el fuente
original, listo para `toggle_task`. Sin handler, la vista guarda el estado en
`Ui` (útil para documentos de solo lectura).

## Resolución de contenido

```cpp
p.base_path = "assets";                       // imágenes relativas
p.resolve_image = [&](std::string_view src) { return vault_path(src); };
p.resolve_embed = [&](std::string_view note) -> std::optional<std::string> {
    return read_note(note);                   // ![[note]]
};
p.render_code["mermaid"] = [](Ui& ui, const markdown::CodeBlockInfo& c) {
    return mermaid_view(ui, c.code);           // fence propio
};
p.highlighter = [&](std::string_view lang, std::string_view code) {
    return my_tree_sitter_tokens(lang, code);  // reemplaza el resaltador
};
```

- `resolve_image` gana sobre `base_path`. Las URLs `http(s)` y `data:` no se
  descargan: se dibuja una caja con el alt.
- `resolve_embed` devuelve el markdown de la nota y esta se renderiza dentro
  de una caja con su nombre. Si devuelve `nullopt`, si no hay resolver o si se
  supera `embed_depth`, se muestra el chip `▣ nota`. Un embed que ocupa su
  propio párrafo se incrusta; uno en medio de una frase queda como chip.
- `render_code` se consulta por el lenguaje del fence antes del resaltador.
- `highlighter` recibe offsets en bytes y `TokenKind`; útil para LSP o
  tree-sitter.

## Parser sin UI

```cpp
markdown::Document d = markdown::parse(source);

d.headings();          // [{level, text, id, range}] en orden
d.plain_text();        // texto plano, sin marcas ni chrome
d.properties;          // frontmatter: vector<pair<key, value>>
d.footnotes;           // [{label, number, blocks}]
d.references;          // definiciones [label]: href "title"

markdown::walk(d, [](const markdown::Block& b, int depth) { /* … */ });
```

Utilidades:

| Función | Qué hace |
| --- | --- |
| `parse_cached(source, options)` | `shared_ptr<const Document>` con LRU de 48 entradas; lo usa `view()` |
| `parse_inline(text, options)` | Solo la fase inline (un párrafo) |
| `slug(texto)` | Ancla estilo GitHub (`"Hello, World!"` → `hello-world`) |
| `plain_text(inlines)` | Texto plano de un árbol inline |
| `toggle_task(source, offset, checked)` | Cambia `[ ]` ↔ `[x]` en el fuente |
| `tex_to_unicode(tex)` | Aproximación Unicode de TeX |
| `highlight(lang, code)` | Tokens del resaltador incorporado |
| `repair_stream(source)` | Cierra marcas abiertas al final |
| `outline(ui, doc, key, max_level)` | Índice clicable que hace scroll al título |

### Modelo

`Block` lleva `kind`, `range` (offsets en bytes del fuente), `level`, `inlines`,
`children`, `text`, `info`, `id`, más campos por tipo: `ordered/start/tight/
marker/task/task_offset` (listas), `fold` (callouts y details), `aligns/rows`
(tablas). `Inline` lleva `kind`, `text`, `href`, `title`, `children` y `range`.

`BlockKind`: `Paragraph`, `Heading`, `ThematicBreak`, `CodeBlock`, `MathBlock`,
`Quote`, `Callout`, `List`, `ListItem`, `Table`, `Html`, `Details`,
`Frontmatter`, `FootnoteDef`.

`InlineKind`: `Text`, `Strong`, `Emphasis`, `Strikethrough`, `Highlight`,
`Code`, `Link`, `Image`, `WikiLink`, `Embed`, `Math`, `Tag`, `FootnoteRef`,
`Kbd`, `Html`, `SoftBreak`, `LineBreak`, `Superscript`, `Subscript`.

## Streaming

Dos niveles:

```cpp
// 1 · La vista repara las marcas abiertas y dibuja el caret en el último bloque.
p.streaming = true;

// 1b · El caret es un overlay absoluto (no altera el wrap, alto ni selección).
//      Se puede deshabilitar o reemplazar por un SVG custom.
p.streaming_caret = markdown::StreamingCaretMode::None;          // sin indicador
// o:
p.streaming_caret = markdown::StreamingCaretMode::Svg;
p.streaming_svg = "<svg xmlns=\"...\" viewBox=\"0 0 24 24\">...</svg>";
p.streaming_svg_width = 18.0f;
p.streaming_svg_height = 18.0f;
p.streaming_color = colors::transparent; // usa theme.primary si está transparente

// 2 · El documento incremental: solo reparsea el último bloque.
markdown::Stream stream;
stream.append("La respuesta **llega");
stream.append(" por partes**.");
auto doc = stream.document();
p.document = doc;                 // sin copiar el documento
```

`Stream` guarda el fuente, marca los bloques ya cerrados y reparsea solo la
cola. Si aparecen footnotes o definiciones de enlace (que cruzan bloques),
reparsea entero para no romper las referencias. `repair_stream` cierra
`**`, `*`, `` ` ``, `~~`, `==`, `$` y `](…` incompletos, y descarta un
marcador que se acaba de abrir sin contenido.

## Cómo se renderiza

- **Texto**: un nodo `Text` por párrafo con `TextRun`s. La selección usa los
  offsets del texto plano, así que los runs deben sumar exactamente ese texto
  (lo garantiza `collect_runs`). El chrome (viñetas, números, checkboxes,
  iconos) es `text_selectable(false)` y `disable_cursor(Cursor::IBeam)`.
- **Código**: cabecera con lenguaje y Copy, cuerpo monoespaciado con tokens,
  gutters opcionales y scroll horizontal (`TextWrap::NoWrap`).
- **Tablas**: `grid` con columnas `fr(1)`; cada celda es un div con borde y
  padding; `Align::Right/Center` se aplica al nodo de texto.
- **Imágenes**: tamaño intrínseco leído de la cabecera del archivo
  (PNG/JPEG/GIF/WebP/BMP, cacheado por ruta), `aspect_ratio` y `Contain`.
- **Anclas**: cada título lleva `Element::key(key + "#" + id)`;
  `Ui::scroll_into_view` lo busca y mueve el viewport ancestro.

## Rendimiento

| Pieza | Coste |
| --- | --- |
| `view()` con la misma fuente | Hash + lookup en la cache; sin parse |
| Fuente nueva | Parse completo (lineal) + inline por bloque |
| `Stream::append` | Reparse de la cola (último bloque) |
| Build por frame | Un nodo por bloque y run; la virtualización lo acota |
| Virtualizado, tras medir | Solo los bloques de la ventana + dos espaciadores |

### Documentos largos

```cpp
p.scroll = true;
p.virtualize = true;
p.virtual_width = 720.0f;    // ancho real del viewport
p.virtual_height = 600.0f;   // alto real del viewport
```

Cómo funciona:

1. **Primer frame**: se construyen todos los bloques. El host ya los midió al
   hacer layout, así que un timer de 0 s recorre el frame y guarda el alto
   exacto de cada bloque (clave `key#block:N`) en una cache.
2. **Siguientes frames**: se calculan offsets con esos altos, se monta solo la
   ventana `[scroll - overscan, scroll + height + overscan]` y se rellena el
   resto con dos espaciadores de altura exacta. El scrollbar y el alto total
   coinciden con el documento completo.
3. **Al scrollear**, el viewport se marca `virtualized` y el core pide un
   rebuild cuando el target se aleja de la ventana montada; el componente
   vuelve a montar alrededor del nuevo offset.
4. **Invalidación**: la cache se descarta si cambia la fuente, el tamaño de
   texto, la familia o `virtual_width`. Se vuelve a medir.

Requisitos y límites:

- Necesita `scroll = true`, `source` (no un `document` pre-parseado) y la
  edición apagada. En esos casos cae al render completo.
- Los enlaces a anclas dentro del documento siguen funcionando: si el título
  no está montado, el offset sale de la cache y se mueve el viewport. Un
  `outline()` externo que use `scroll_into_view` directo necesita que el
  título esté montado, así que en documentos virtualizados conviene navegar
  con enlaces internos o montar el outline en la misma ventana.
- La primera construcción paga la medición completa; a partir de ahí el coste
  por frame es el de la ventana.

Límites que quedan:

- **Edición por bloques, no conceal**: mientras editas ves el fuente del
  bloque. Ocultar las marcas dentro del nodo editable es la fase 4 del plan.
- **Edición por bloques, no conceal**: mientras editas ves el fuente del
  bloque. Ocultar las marcas dentro del nodo editable es la fase 4 del plan.
- **Código con alto de línea uniforme** (no hay líneas de alto variable).
- **HTML no se ejecuta**: se muestra crudo y atenuado. Es una decisión de
  seguridad, no una carencia del parser.
- **Math no es un motor TeX**: `tex_to_unicode` cubre el uso común; matrices y
  layouts grandes se leen en forma lineal.

## Pruebas

```bash
cmake --build build --target bamboo_markdown_tests
./build/bamboo_markdown_tests
ctest --test-dir build -R markdown
```

`tests/markdown_test.cpp` cubre bloques, inline, énfasis estilo CommonMark,
entidades, emoji, math, slugs, tareas, `repair_stream`, `Stream`, resaltado,
el renderer headless (texto, nº de nodos, regiones de enlace tras layout),
`outline` y el alta en el registro.

## Ejemplo

`examples/text/cards/markdown.cpp` tiene tres cards en `bamboo_text_example`
(buscá **markdown**):

1. **Markdown**: el documento rico con frontmatter, listas, callout, tabla,
   código, details y footnote, dentro de un viewport propio.
2. **Markdown streaming**: `markdown::Stream` alimentado por chunks, con caret
   y botón **Replay**.
3. **Markdown outline**: índice + documento que hace scroll a cada título.
4. **Markdown editor**: clic en un bloque para editar su fuente; Esc vuelve a
   la vista rica. El fuente vive en `Ui::state()` y `on_edit` lo actualiza.
5. **Markdown documento largo**: botón **Cargar documento** con 2000 bloques
   virtualizados; tras la primera medición solo se monta la ventana visible.

## Arquitectura

```
components/markdown/
  syntax/inline.cpp     delimitadores, corchetes, GFM/Obsidian, math, emoji
  syntax/block.cpp      contenedores, listas, tablas, fences, frontmatter
  syntax/math.cpp       TeX -> Unicode
  syntax/highlight.cpp  resaltador incorporado (~20 lenguajes)
  logic/document.cpp    Document, cache, slug, tareas, Stream, outline helpers
  logic/image_size.cpp  cabeceras de imagen + shift de rangos
  ui/build.cpp          builders por bloque, documento, outline, enlaces
  ui/code.cpp           bloque de código, Copy, gutters
  ui/table.cpp          tablas
  ui/parts.cpp          callouts e imágenes de bloque
  api/api.cpp           view/outline/parse + entrada del registro
```

El componente no añade nada al core salvo dos mejoras genéricas que benefician
a cualquier texto rico: `TextRun::font_family` (código y math monoespaciados)
y `Element::on_link` (interceptar enlaces por subárbol, con `LinkRegion::node`).

## Animaciones enlazadas

- Rol `enter` → clip `markdown/enter/document_reveal` (cableado automático por el registro).
- Rol `hover` → clip `markdown/feedback/hover_lift` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).
