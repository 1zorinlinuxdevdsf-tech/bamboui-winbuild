---
title: "Color Picker (colorpicker)"
group: components
order: 50
summary: "Selector de color HSV nativo de BamboUI con control Style completo por parte: sombras por capas, gradientes de borde, haces y radios por esquina."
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

> 🌐 [Read in English](../../en/components/colorpicker.md)

# Color Picker — `colorpicker`

Selector de color HSV nativo de BamboUI: campo de gradiente
saturación/valor, rampa de tono, deslizador de alpha opcional, campo hex
editable con botón real de copiar al portapapeles, banda de vista previa
opcional y muestras de presets personalizables. Está construido íntegramente
con Elements nativos de BamboUI y primitivas SDF (sin HTML, WebView ni bitmap),
y cada parte expone la caja de herramientas [`Style`](../guides/shadows.md) de
BamboUI: sombras por capas `ShadowLayer`, gradientes de borde, anillos
animados `BorderBeam`, radios por esquina, gradientes de fondo, opacidad,
`ClipPath` y colores con tokens de tema. Todos los colores por defecto salen de
tokens de [`Theme`](../reference/cpp-api.md) (oscuro o claro), nunca de una
paleta Discord/Tailwind azul hardcodeada.

- Manifiesto: `components/colorpicker/data/component.json` (id `colorpicker`, versión `0.1.0`)
- API tipada: `bamboo::colorpicker::build(ui, props)`
- Tipos/estilo: `include/bamboo/components/colorpicker/ColorPickerTypes.hpp`
- Lógica/resolución de tema: `include/bamboo/components/colorpicker/ColorPickerLogic.hpp`
- Helpers de sintaxis: `include/bamboo/components/colorpicker/ColorPickerSyntax.hpp`

## Cómo se crea

Necesita `Ui` porque el color seleccionado, los canales HSV y el alpha viven
en el host bajo `state_key`.

API tipada:

```cpp
#include <bamboo/components/colorpicker/ColorPickerApi.hpp>

bamboo::colorpicker::ColorPickerProps props;
props.value = "#808080";        // default neutro, inicial o cuasi-controlado
props.width = 280;
props.show_alpha = true;        // deslizador alpha opcional
props.show_presets = true;
props.show_gradient = true;     // lienzo SV
props.show_hue_slider = true;   // rampa de tono
props.show_hex = true;          // fila hex editable
props.show_copy = true;         // botón de copiar real
props.show_preview = false;     // banda de vista previa opcional
props.presets = {"#ffffff", "#e7e5e4", "#8a9a6b", "#1c1917"};
props.state_key = "accent_color";

Element el = bamboo::colorpicker::build(ui, props);
```

Por el registro (defaults del manifiesto + tus props encima):

```cpp
Element el = ui.components().create("colorpicker", ui, Props{}
    .set("state_key", "accent_color")
    .set("value", "#808080")
    .set("show_alpha", true)
    .set("show_preview", true)
    .set("presets", "#ffffff, #e7e5e4, #8a9a6b, #1c1917"));
```

## Composición nativa de Elements BamboUI y estilado

El selector **no** es un widget HTML, una vista de navegador ni un bitmap. Es
un árbol de nodos `Element` nativos de BamboUI:

- Contenedores `div()`, layout flex/grid y cajas redondeadas SDF recortadas.
- Nodos `text()` para el prefijo `#` y los dígitos hex editables (con el
  pipeline de texto editable/IME del core).
- Un glifo SVG inline vía `icon_svg()` para copiar (`kCopySvg`).
- Gradientes, bordes y rectángulos redondeados SDF, y el tablero de ajedrez
  pintado con rectángulos hijo.

Como cada nodo lleva un `Style` real de BamboUI, el selector acepta
directamente el estilado de BamboUI. `build()` devuelve el `Element` raíz del
propio nodo panel (con clave `state_key`), no un wrapper, así que se pueden
encadenar métodos fluidos de `Element` como `.rounded*()`, `.border()`,
`.border_gradient()`, `.border_beam()`, `.shadow()`, `.shadow_add()`,
`.shadow_stack()`, `.no_shadow()`, `.bg_gradient()`, `.opacity()` y
`.hover_style()` sobre el valor devuelto.

`Style` también tiene campos sin helper fluido dedicado (por ejemplo
`Style::clip_path`, `Style::filter`, `Style::backdrop_filter` y `Style::effect`).
Usa `element.style()` para asignarlos directamente, o los campos
`ColorPickerStyle` / `PartStyle` documentados abajo para las secciones internas.
En este árbol **no existe** un método fluido `Element::clip_path(...)`: asigna
`element.style().clip_path = ...` (o `PartStyle::clip_path` para una parte del
selector).

### Equivalentes BamboUI para outline CSS y propiedades relacionadas

BamboUI **no tiene propiedad CSS `outline`** (ni `outline-offset`). Usa estas
características reales de `Style` de BamboUI:

| Necesidad tipo CSS | API BamboUI real / campo del colorpicker | Notas |
| --- | --- | --- |
| Radio uniforme / por esquina | `Element::rounded/rounded_tl/rounded_tr/rounded_br/rounded_bl`, `Style::radius` (`Radius4`), `*_radius` + `*_radius_tl/tr/br/bl`, `PartStyle::corners` | Sombras y bordes toman la silueta `Radius4` resuelta del nodo. |
| Borde sólido | `Element::border(width, Color)`, `Style::border_width/border_color`, `*_border_color/*_border_width`, `gradient_border_*`, `copy_border_*` | El borde necesita ancho > 0 para pintarse. |
| Gradiente de borde | `Element::border_gradient(from, to, angle)` / `(from, mid, to, angle)` / `({stops}, angle)` / `(BorderGradient)`, `PartStyle::border_gradient`, manifiesto `*_border_gradient_*` | Rampa RGBA lineal a lo largo del anillo de borde; 2–4 paradas en tipado, 2–3 en manifiesto. |
| `outline` CSS / anillo / brillo | **Sin outline CSS.** Usa `border` sólido, `border_gradient` o `BorderBeam` (`Element::border_beam(BorderBeam)`, `PartStyle::beam`, manifiesto `*_border_beam*`) | `BorderBeam` dibuja un anillo cónico animado y brillo exterior opcional sobre el pintado del nodo. No hay capa de outline ni offset separados. |
| `box-shadow` | `Element::shadow(ShadowLayer)`, `.shadow_add`, `.shadow_stack({...})`, `.no_shadow()`, `.shadow_sm/md/lg()`, `PartStyle::shadow_layers` / `shadow` / `shadow_preset` | Hasta `kMaxShadowLayers` (4) capas, de lejos a cerca; cada `ShadowLayer` tiene `dx, dy, blur, spread, color, spread_x, spread_y, intensity, opacity`. |
| Gradiente de fondo | `Element::bg_gradient(from, to, angle)`, `Style::gradient` (hasta 4 paradas, lineal/radial), `PartStyle::background_gradient` | Reemplaza el fondo sólido; no se superpone encima. |
| `clip-path` | `Style::clip_path` (`ClipPath`: inset, circle, ellipse, polygon), `PartStyle::clip_path` | Se asigna en `element.style()` o vía `PartStyle`; no hay método fluido `Element::clip_path`. |
| `opacity` | `Element::opacity(v)`, `Style::opacity`, `PartStyle::opacity`, manifiesto `*_opacity` | La opacidad del panel multiplica el atenuado de disabled (×0.55). |

Otras características útiles de `Style` están disponibles en la raíz mediante
`el.style()`: `filter`, `backdrop_filter`, `superellipse`, `effect`,
`hover_style`, transformaciones, opciones de scroll y campos de layout. Las
secciones internas usan la superficie `ColorPickerStyle` + `PartStyle` de
abajo.

### Estilado de la raíz vs secciones internas

- **Panel raíz:** `build()` devuelve el `Element` raíz ya estilado desde
  `ColorPickerStyle` (campos planos del panel + `style.panel`). Encadena
  métodos sobre el valor devuelto para añadir o sobrescribir `Style` en ese
  mismo nodo raíz. Las llamadas posteriores a `build()` escriben en el mismo
  `Style`, por lo que ganan sobre las asignaciones de `build()` (ver
  [Cascada y precedencia](#cascada-y-precedencia)).
- **Secciones internas:** estilalas mediante `ColorPickerStyle` (campos
  planos) y sus campos anidados `PartStyle`, o con las props planas
  equivalentes del manifiesto. Cada parte corresponde a una clave de nodo
  estable para tests/herramientas; `build()` no devuelve `Element` separados
  para los nodos internos.

| Sección | Estilo tipado | Prefijo de props del manifiesto | Claves estables (`state_key` + …) |
| --- | --- | --- | --- |
| Panel / raíz | `panel_*`, `PartStyle panel` | `panel_*` | `""` (la clave es `state_key`) |
| Banda de vista previa | `preview_*`, `PartStyle preview` | `preview_*` | `.preview`, `.preview_checker`, `.preview_tint` |
| Contenedor campo SV | `gradient_height/radius/border_*`, `PartStyle gradient_field` | `gradient_*` | `.field`, `.field_surface`, `.field_hue`, `.field_white` |
| Thumb del campo SV | `gradient_thumb_*`, `PartStyle gradient_thumb` | `gradient_thumb_*` | `.field_thumb` |
| Carril / track / thumb de tono | `hue_*`, `PartStyle hue_track`, `PartStyle hue_thumb` | `hue_*`, `hue_track_*`, `hue_thumb_*` | `.hue`, `.hue_track`, `.hue_segment.0` … `.hue_segment.5`, `.hue_thumb` |
| Carril / track / thumb alpha | `alpha_*`, `PartStyle alpha_track`, `PartStyle alpha_thumb` | `alpha_*`, `alpha_track_*`, `alpha_thumb_*` | `.alpha`, `.alpha_track`, `.alpha_checker`, `.alpha_tint`, `.alpha_thumb` |
| Fila hex / prefijo / editable | `input_*`, `PartStyle input` | `input_*` | `.hex_row`, `.hex_prefix`, `.hex` |
| Botón copiar / icono | `copy_*`, `PartStyle copy` | `copy_*` | `.copy`, `.copy_icon` |
| Rejilla / muestras preset | `preset_*`, `PartStyle preset`, `preset_hover`, `preset_active` | `preset_*`, `preset_hover_*`, `preset_active_*` | `.presets`, `.preset.0` … `.preset.N` (base 0) |

Las 16 celdas pequeñas del tablero dentro de `.preview_checker` /
`.alpha_checker` son hijos decorativos sin clave (opts out de hit testing con
`ignore_pointer()`). La misma clave de estado gobierna layout y claves, así que
dos selectores con `state_key` distintos son totalmente independientes.

### Cascada y precedencia

El estilo se resuelve en este orden (lo posterior gana para la misma
propiedad):

1. **Defaults de tema + compact** (`logic::resolve_style`): tokens de tema
   para colores, tamaños/radios/anchuras derivados de compact y presets
   legacy de sombra.
2. **Campos planos de `ColorPickerStyle`** (y props planas equivalentes del
   manifiesto): `panel_background`, `input_radius`, `gradient_thumb_shadow`,
   etc.
3. **Campos anidados `PartStyle`** (equivalentes del manifiesto
   `*_shadow_*`, `*_border_gradient_*`, `*_border_beam*`,
   `*_radius_tl/tr/br/bl`, `*_opacity`, `*_bg_gradient_*`):
   - `corners.tl/tr/br/bl >= 0` sobrescribe el radio uniforme de la parte;
     negativo (`-1` por defecto) lo hereda.
   - Precedencia de sombra por parte: `shadow_layers` (`std::optional`
     involucrado; vector vacío = explícitamente sin sombra) → `shadow` (único
     `ShadowLayer`) → `shadow_preset` (si no es `Inherit`) → booleano legacy
     (`panel_shadow`, `gradient_thumb_shadow`, `hue_thumb_shadow`,
     `alpha_thumb_shadow`); las partes sin booleano legacy no tienen sombra
     por defecto.
   - El gradiente de borde, si es válido (al menos 2 paradas válidas), pinta
     en lugar del color sólido de borde. El ancho de borde sólido sigue
     controlando el anillo; `gradient_border_width` / `copy_border_width`
     valen `0` por defecto pero se auto-resuelven a `1` cuando su parte tiene
     un gradiente de borde válido (y siguen en `0` si lo fijas explícitamente).
   - `beam` (`std::optional<BorderBeam>` involucrado) fija
     `Style::effect.kind = EffectKind::BorderBeam` con esos parámetros.
     `BorderBeam` es una ranura de `Style::effect`, así que es mutuamente
     excluyente con otros efectos generales (`blur`, `liquid_glass`, `grain`,
     `vibrancy`) si luego reemplazas el efecto. El selector no usa otro
     efecto.
   - `background_gradient` reemplaza el fondo sólido cuando es válido.
   - `opacity` se aplica a la parte; la opacidad del panel se multiplica por
     `0.55` cuando `disabled` es true.
   - `clip_path` asigna `Style::clip_path`.
   - Para `preset_hover` / `preset_active`, los campos resueltos solo se
     superponen cuando están definidos explícitamente; primero se aplica el
     estilo base `preset`, así que hover/active heredan esquinas/sombras/
     gradientes/haces base salvo override.
4. **Encadenado del llamante tras `build()`** sobre el `Element` raíz devuelto
   muta ese mismo nodo y gana para propiedades de la raíz:
   `auto el = colorpicker::build(ui, props); el.rounded(16.0f).border_gradient(t.primary, t.success, 90.0f).shadow_stack({...}).border_beam(beam);`
   (los mutadores de `Element` toman valores `Color`, no strings de token: resuelve tokens con `Theme::current()`).
   `shadow_stack`/`shadow`/`no_shadow` reemplazan la pila resuelta del panel;
   `shadow_add` la amplía (hasta 4 capas; el motor ignora extras).
   `border_gradient(...)` reemplaza el gradiente de borde del panel;
   `clear_border_gradient()` lo elimina. `border_beam(...)` reemplaza el haz
   del panel; `effect(Effect{})` lo limpia. `rounded(...)` sobrescribe todas
   las esquinas; `rounded_tl/tr/br/bl(...)` sobrescriben esquinas individuales.
   Si encadenas `.border(width, color)` con un gradiente de borde activo, el
   gradiente sigue pintando el anillo: llama `.clear_border_gradient()` si
   quieres borde sólido.

El encadenado del llamante aplica **solo a la raíz**; las secciones internas
siguen usando `ColorPickerStyle`/`PartStyle` tipado o props del manifiesto.

### Sombras (pilas `ShadowLayer`, capa única, presets)

`PartStyle` da a cada sección los mismos controles de sombra:

```cpp
using namespace bamboo::colorpicker;

ShadowLayer ambient;
ambient.dx = 0.0f; ambient.dy = 8.0f; ambient.blur = 24.0f;
ambient.spread = -2.0f;             // spread negativo ajusta el halo
ambient.color = colors::transparent; // transparent -> Theme::shadow_color
ambient.intensity = 0.9f;
ambient.opacity = 0.85f;

ShadowLayer key;
key.dx = 0.0f; key.dy = 2.0f; key.blur = 4.0f;
key.spread = 0.0f;
key.color = rgb(0x000000);

props.style.panel.shadow_layers = std::vector<ShadowLayer>{ambient, key};

// Atajo de capa única:
props.style.gradient_thumb.shadow = key;       // sobrescribe gradient_thumb_shadow
// Fallback de preset:
props.style.hue_track.shadow_preset = ShadowPreset::Md;
// Explícitamente sin sombra:
props.style.preview.shadow_layers = std::vector<ShadowLayer>{};
props.style.input.shadow_preset = ShadowPreset::Off;
```

Campos de `ShadowLayer` (de `include/bamboo/ui/shadow.hpp`): `dx`, `dy`,
`blur` (0 = borde duro con fringe AA de 1 píxel), `spread`, `color`
(transparent mantiene `Theme::shadow_color`), `spread_x`, `spread_y`,
`intensity`, `opacity`. Las pilas pintan de lejos a cerca y se limitan a
`kMaxShadowLayers = 4`; el blur se limita a `kMaxShadowBlur = 128`. Las sombras
derivan su silueta de la caja del nodo y su `Radius4` resuelto, así que los
radios por esquina aplican automáticamente.

Las props del manifiesto representan **una** capa personalizada por parte
(`<prefix>_shadow_preset`, `_shadow_dx/_dy/_blur/_spread/_color`) o un preset
de tema (`sm`/`md`/`lg`); pilas multicapa, `spread_x/y`, `intensity` y
opacidad por capa son solo C++ tipado. Detalles en las notas de abajo.

### Gradientes de borde (`GradientStyle` + `make_gradient`)

`PartStyle::border_gradient` (y `background_gradient`) usan `GradientStyle`:
una lista de hasta 4 paradas `GradientStopStyle{color, position}` más un
ángulo. `color` acepta hex (`#rgb`, `#rrggbb`, `#rrggbbaa`),
`transparent`/`none` o tokens de tema; las paradas vacías/inválidas se
omiten, y con menos de 2 paradas válidas se desactiva el gradiente (cae al
borde/fondo sólido).

```cpp
using namespace bamboo::colorpicker;

// Factories para 2, 3 o 4 paradas (posiciones automáticas 0/1,
// 0/0.5/1 o 0/1/3/2/3/1):
props.style.panel.border_gradient =
    make_gradient("primary", "#ffaa00", "success", 135.0f);
props.style.panel.border_gradient =
    make_gradient("primary", "#aa00ff", 90.0f);

// Posiciones explícitas:
GradientStyle custom;
custom.angle = 45.0f;
custom.stops = {gradient_stop("primary", 0.0f),
                gradient_stop("transparent", 0.35f),
                gradient_stop("danger", 0.7f),
                gradient_stop("success", 1.0f)};
props.style.input.border_gradient = custom;

// Gradiente de fondo (reemplaza el relleno sólido; tipado hasta 4 paradas):
props.style.preview.background_gradient =
    make_gradient("#101010", "#303030", 90.0f);
```

Los ángulos siguen `Style` de BamboUI: `0` = izquierda→derecha, `90` =
arriba→abajo. Las paradas se ordenan por posición y se fijan a 0/1 en los
extremos. Los gradientes de borde pintan con el ancho de borde del nodo: los
bordes existentes ya tienen ancho; para el campo SV y el botón copiar, fija
`gradient_border_width` / `copy_border_width` (o deja el centinela `-1` para
auto-resolverlo a `1` cuando hay gradiente). `preset_active.border_gradient` /
`preset_hover.border_gradient` se superponen a `preset.border_gradient`.

### Haces de borde (`BorderBeam`)

`PartStyle::beam` es `std::optional<BorderBeam>`; asigna un `BorderBeam` real
(de `include/bamboo/ui/style.hpp`) para activarlo:

```cpp
BorderBeam ring;
ring.width = 2.0f;           // grosor del anillo en px
ring.glow = 10.0f;           // caída del brillo exterior en px (0 = sin brillo)
ring.glow_strength = 0.6f;   // multiplicador alpha del brillo
ring.speed = 0.5f;           // vueltas/s (0 = quieto)
ring.angle = 30.0f;          // rotación base en grados
ring.softness = 0.4f;        // ancho del arco brillante en radianes
ring.beam = 0.8f;            // intensidad del arco 0..1
ring.from = Theme::current().primary;
ring.to = colors::transparent; // transparent = colores automáticos del tema

props.style.panel.beam = ring;
props.style.hue_thumb.beam = ring;
```

Con `from`/`to` transparentes, el paint walk resuelve colores automáticos del
tema. `BorderBeam` se dibuja como pasada post-contenido sobre los píxeles del
propio nodo y respeta las esquinas redondeadas y el clip del nodo. Es el
equivalente BamboUI de un outline/anillo de brillo animado; no existe CSS
`outline` ni `outline-offset`. En el manifiesto,
`<prefix>_border_beam=true` activa un haz por defecto, y cualquier parámetro
`<prefix>_border_beam_*` no default también lo activa; `width`/`glow` etc.
usan centinelas `-1` para conservar los defaults de `BorderBeam` (`1.5`, `8`,
`0.5`, `0.35`, `0`, `0.35`, `0.8`).

### Opacidad, clip path y otros extras de Style

- `PartStyle::opacity` (`std::optional<float>`) aplica una opacidad 0..1
  limitada a esa parte. En el panel multiplica el atenuado de `disabled`, así
  que `disabled` + `opacity = 0.8` pinta `0.8 * 0.55`. Manifiesto:
  `<prefix>_opacity` (`-1` = sin definir).
- `PartStyle::clip_path` (`std::optional<ClipPath>`) asigna
  `Style::clip_path` (inset/circle/ellipse/polygon de
  `include/bamboo/ui/clip_path.hpp`) a esa parte. La raíz puede fijar
  `el.style().clip_path = clip;` directamente. No hay prop de manifiesto
  `clip_path` porque `ClipPath` son datos estructurados; es solo C++ tipado /
  `Style` de raíz.
- Para extras solo de raíz más allá de la superficie `PartStyle`, usa
  `Element::opacity(v)`, `.bg_gradient(from, to, angle)`, `.hover_style(Style)`,
  `.transition(css)` y `el.style()`.

## Comportamiento e interacción

- **Clic en cualquier punto actualiza al instante.** Pulsar en cualquier punto
  del campo saturación/valor, del carril de tono o del carril alpha (incluido
  el propio thumb o hijos decorativos de gradiente/tablero) despacha el handler
  de arrastre en la pulsación, sin esperar a arrastrar. Arrastrar sigue al
  puntero y limita al salir del control; el centro del thumb coincide con la
  posición del puntero/valor. Los rebuilds provocados por escrituras de estado
  mantienen viva la superficie de arrastre mediante su clave de nodo estable.
- **El estado manda.** La clave base `state_key` guarda `#rrggbb` canónico en
  minúsculas; `state_key.h`, `.s`, `.v` guardan HSV para conservar el tono
  al pasar por gris/negro/blanco; `.a` guarda alpha (independiente de RGB); y
  `.prop_value` recuerda el último `value` observado. Cambiar `value`
  actualiza estado y HSV; si no cambia, ganan las ediciones del usuario. Claves
  `state_key` distintas son totalmente independientes.
- **Deslizador de tono:** clic al 25% fija 90°, al 50% fija 180° y el borde
  derecho es el tope de 360° (rojo) sin envolver el thumb hacia 0°. Girar el
  tono con el color actual en gris/negro mantiene el hex pero guarda el tono
  elegido para futuros cambios de saturación/valor.
- **Deslizador alpha:** visible solo con `show_alpha`; arrastrar fija
  `state_key.a` en 0..1. El gradiente y el tablero usan el RGB actual;
  arrastrar alpha no altera el hex.
- **Campo hex:** muestra seis dígitos sin `#`; escribir/pegar seis dígitos hex
  válidos (con prefijo `#` opcional) confirma. Texto parcial, vaciado o
  inválido no modifica el color y vuelve al último valor válido al perder
  foco. La clave de edición es estable mientras se escribe para no perder el
  foco; los cambios externos (presets, sliders, prop value) se reflejan en el
  campo cuando no tiene foco. Pulsar el fondo de la fila enfoca el campo.
- **Botón copiar:** copia el `#rrggbb` actual con
  `Ui::set_clipboard_text`, con cursor de mano y fondo hover. Es una acción de
  copia (no hay cuentagotas/muestreo de pantalla).
- **Presets:** pulsar una muestra confirma su color y reconstruye el borde
  activo. Los tokens inválidos se omiten, el orden se conserva y una lista
  personalizada vacía o totalmente inválida cae en la paleta neutra incorporada
  (`#ffffff`, `#e7e5e4`, `#a8a29e`, `#57534e`, `#1c1917`, `#000000`,
  `#f5ebe0`, `#d4b499`, `#8c6a4f`, `#d9c9a3`, `#8a9a6b`, `#4f5d3a`).
- **Teclado/foco:** el campo hex es un nodo editable normal (atajos core de
  edición/IME/seleccionar todo/copiar/pegar); arrastrar un slider quita el foco
  de edición para no secuestrar el teclado. No hay flechas de teclado para
  sliders ni semántica de lector de pantalla.

## Helpers de sintaxis

```cpp
#include <bamboo/components/colorpicker/ColorPickerSyntax.hpp>

Props p = colorpicker_start();            // value "#808080" (neutro)
p = colorpicker_alpha(p, true);          // prop booleana real
p = colorpicker_presets(p, true);
p = colorpicker_gradient(p, true);
p = colorpicker_hue_slider(p, true);
p = colorpicker_hex(p, true);
p = colorpicker_copy(p, true);
p = colorpicker_preview(p, false);
p = colorpicker_preset_list(p, "#fff,#000,#8a9a6b");

Element el = ui.components().create("colorpicker", ui, p);

// Tras construir/editar, lee la clave de estado viva (funciona con Ui const).
std::string selected = colorpicker_selected(ui, p);
```

`colorpicker_selected` lee `Ui::state()` en `state_key` (default
`"colorpicker"`) y lo normaliza; si falta/es inválido cae al prop `value`
normalizado y luego a `"#808080"`. Los booleanos legacy en string
`"true"`/`"false"` pasados en Props crudos se siguen parseando por
compatibilidad. Los helpers cubren toggles de visibilidad/comportamiento; el
estilado usa `ColorPickerStyle`/`PartStyle` tipado o las props del manifiesto
de abajo.

## Props del manifiesto

Tabla generada desde `components/colorpicker/data/component.json`: tipos y
defaults exactos de cada prop. Un string de color `""` significa "usar el token
de tema indicado en Notas"; el número `-1` es el centinela derivado de
compact/tema (o sin definir) y `0` es literal salvo `preset_columns`, donde `0`
es auto-fill. Las props planas de estilo corresponden 1:1 a los campos planos
de `ColorPickerStyle`, y los grupos `<prefix>_radius_tl/...`, `_shadow_*`,
`_border_gradient_*`, `_bg_gradient_*`, `_opacity`, `_border_beam*`
corresponden a los campos de `PartStyle` equivalente (`gradient_*` extendidos
van a `gradient_field`; `preset_swatch_radius_tl/...` pertenece a
`PartStyle preset`, mientras `preset_hover_radius_tl/...` /
`preset_active_radius_tl/...` pertenecen a los overlays hover/active). El
manifiesto admite **una** capa de sombra personalizada por parte
(`dx/dy/blur/spread/color`) o un preset de tema; las pilas completas
`std::vector<ShadowLayer>` y `spread_x/y`, `intensity`, `opacity` por capa son
solo C++ tipado. Los gradientes del manifiesto admiten 2–3 paradas (`from`,
`mid` opcional, `to`, `angle`); `GradientStyle` tipado admite 4 paradas y
posiciones explícitas. `clip_path` es solo tipado / `Style` de raíz.

### Props de visibilidad y comportamiento

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `value` | string | `"#808080"` | Color hex inicial/controlado (#rgb o #rrggbb). Un cambio de prop actualiza el estado; si no cambia, cede ante las ediciones del usuario. Default neutro #808080. |
| `width` | number | `280` | Ancho del control en px lógicos (mínimo 240, o 220 con compact). |
| `show_alpha` | boolean | `false` | Muestra el deslizador de alpha (desactivado por defecto). |
| `show_presets` | boolean | `true` | Muestra las muestras de presets. Alias en Props crudos: show_swatches. |
| `compact` | boolean | `false` | Escala los defaults centinela (-1) de espaciado/controles; los campos explícitos de estilo siguen ganando. |
| `alpha` | number | `1` | Alpha inicial 0..1 usado solo cuando state_key.a aún no existe. |
| `state_key` | string | `"colorpicker"` | Clave de estado del host; vacía equivale a colorpicker. Claves escritas: state_key, .h, .s, .v, .a, .prop_value. |
| `show_gradient` | boolean | `true` | Muestra el lienzo de gradiente saturación/valor. Alias en Props crudos: show_canvas. |
| `show_hue_slider` | boolean | `true` | Muestra el deslizador de tono. Alias en Props crudos: show_hue. |
| `show_hex` | boolean | `true` | Muestra la fila editable de hex. Alias en Props crudos: show_input. |
| `show_copy` | boolean | `true` | Muestra el botón de copiar al portapapeles. Alias en Props crudos: show_dropper. |
| `show_preview` | boolean | `false` | Banda opcional de vista previa del color actual sobre tablero de ajedrez con alpha. |
| `disabled` | boolean | `false` | Desactiva arrastre/clic/teclado/copia y atenúa el panel (opacidad x0.55). |
| `presets` | string | `""` | Muestras personalizadas separadas por comas (#rgb/#rrggbb); vacío = paleta neutra incorporada. Tokens inválidos omitidos. |

### Props de estilo del panel

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `panel_background` | string | `""` | Color/token de tema; vacío -> surface. |
| `panel_border_color` | string | `""` | Color/token de tema; vacío -> border. |
| `panel_border_width` | number | `-1` | Ancho de borde; -1 -> 1; 0 quita el borde. |
| `panel_radius` | number | `-1` | Radio uniforme; -1 -> radius_sm compact / radius_md normal. Overrides por esquina: panel_radius_tl/tr/br/bl. |
| `panel_padding` | number | `-1` | Padding interior; -1 -> 8 compact / 14 normal. |
| `panel_gap` | number | `-1` | Separación entre secciones; -1 -> 5 compact / 11 normal. |
| `panel_shadow` | boolean | `true` | Toggle legacy de sombra del panel: true usa shadow_sm compact / shadow_md normal del tema; false la desactiva. La sobrescriben panel_shadow_preset / la pila personalizada. |

#### Estilo extendido del panel (PartStyle panel)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `panel_radius_tl` | number | `-1` | Override de radio de esquina TL de panel; -1 hereda panel_radius; 0 = recta. |
| `panel_radius_tr` | number | `-1` | Override de radio de esquina TR de panel; -1 hereda panel_radius; 0 = recta. |
| `panel_radius_br` | number | `-1` | Override de radio de esquina BR de panel; -1 hereda panel_radius; 0 = recta. |
| `panel_radius_bl` | number | `-1` | Override de radio de esquina BL de panel; -1 hereda panel_radius; 0 = recta. |
| `panel_shadow_preset` | string | `""` | "" hereda el booleano legacy panel_shadow; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `panel_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `panel_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `panel_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `panel_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `panel_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `panel_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `panel_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `panel_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `panel_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `panel_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `panel_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `panel_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `panel_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `panel_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `panel_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `panel_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `panel_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `panel_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `panel_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `panel_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `panel_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `panel_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `panel_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `panel_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

### Props de estilo del campo de gradiente saturación/valor

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `gradient_height` | number | `-1` | Alto del campo SV; -1 -> 64 compact / 150 normal. |
| `gradient_radius` | number | `-1` | Radio uniforme del campo SV; -1 -> 6 compact / 10 normal. Por esquina: gradient_radius_tl/tr/br/bl. |
| `gradient_thumb_color` | string | `""` | Color del thumb/token de tema; vacío -> fg. |
| `gradient_thumb_border_color` | string | `""` | Color del borde del thumb/token; vacío -> surface. |
| `gradient_thumb_size` | number | `-1` | Diámetro del thumb; -1 -> 11 compact / 13 normal. |
| `gradient_thumb_border_width` | number | `-1` | Ancho de borde del thumb; -1 -> 2. |
| `gradient_thumb_radius` | number | `-1` | Radio uniforme del thumb; -1 -> thumb_size / 2. Por esquina: gradient_thumb_radius_tl/tr/br/bl. |
| `gradient_thumb_shadow` | boolean | `true` | Toggle legacy de sombra del thumb: true usa shadow_sm del tema; false la desactiva. La sobrescriben gradient_thumb_shadow_preset / capa o pila personalizada. |
| `gradient_border_color` | string | `""` | Color de borde sólido del campo SV; vacío -> border. |
| `gradient_border_width` | number | `-1` | Ancho de borde del campo SV; -1 -> 0 (auto 1 si hay border_gradient de campo); 0 quita el borde. |

#### Estilo extendido del campo SV (PartStyle gradient_field)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `gradient_radius_tl` | number | `-1` | Override de radio de esquina TL de campo SV; -1 hereda gradient_radius; 0 = recta. |
| `gradient_radius_tr` | number | `-1` | Override de radio de esquina TR de campo SV; -1 hereda gradient_radius; 0 = recta. |
| `gradient_radius_br` | number | `-1` | Override de radio de esquina BR de campo SV; -1 hereda gradient_radius; 0 = recta. |
| `gradient_radius_bl` | number | `-1` | Override de radio de esquina BL de campo SV; -1 hereda gradient_radius; 0 = recta. |
| `gradient_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `gradient_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `gradient_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `gradient_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `gradient_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `gradient_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `gradient_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `gradient_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `gradient_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `gradient_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `gradient_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `gradient_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `gradient_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `gradient_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `gradient_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `gradient_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `gradient_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `gradient_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `gradient_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `gradient_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `gradient_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `gradient_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `gradient_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `gradient_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `gradient_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

#### Estilo extendido del thumb del campo SV (PartStyle gradient_thumb)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `gradient_thumb_radius_tl` | number | `-1` | Override de radio de esquina TL de thumb del campo SV; -1 hereda gradient_thumb_radius; 0 = recta. |
| `gradient_thumb_radius_tr` | number | `-1` | Override de radio de esquina TR de thumb del campo SV; -1 hereda gradient_thumb_radius; 0 = recta. |
| `gradient_thumb_radius_br` | number | `-1` | Override de radio de esquina BR de thumb del campo SV; -1 hereda gradient_thumb_radius; 0 = recta. |
| `gradient_thumb_radius_bl` | number | `-1` | Override de radio de esquina BL de thumb del campo SV; -1 hereda gradient_thumb_radius; 0 = recta. |
| `gradient_thumb_shadow_preset` | string | `""` | "" hereda el booleano legacy gradient_thumb_shadow; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `gradient_thumb_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `gradient_thumb_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `gradient_thumb_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `gradient_thumb_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `gradient_thumb_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `gradient_thumb_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `gradient_thumb_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `gradient_thumb_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `gradient_thumb_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `gradient_thumb_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `gradient_thumb_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `gradient_thumb_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `gradient_thumb_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `gradient_thumb_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `gradient_thumb_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `gradient_thumb_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `gradient_thumb_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `gradient_thumb_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `gradient_thumb_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `gradient_thumb_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `gradient_thumb_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `gradient_thumb_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `gradient_thumb_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `gradient_thumb_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

### Props de estilo del deslizador de tono

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `hue_height` | number | `-1` | Alto total del carril de tono (track + espacio del thumb); -1 -> 14 compact / 20 normal. |
| `hue_track_height` | number | `-1` | Alto del track; -1 -> 10 compact / 14 normal. |
| `hue_track_radius` | number | `-1` | Radio uniforme del track; -1 -> hue_track_height / 2. Por esquina: hue_track_radius_tl/tr/br/bl. |
| `hue_track_background` | string | `""` | Fondo del carril pintado bajo la rampa de tono; vacío -> surface_alt. |
| `hue_track_border_color` | string | `""` | Color/token de tema; vacío -> border. |
| `hue_track_border_width` | number | `-1` | Ancho de borde del track; -1 -> 1; 0 quita el borde. |
| `hue_thumb_width` | number | `-1` | Ancho del thumb; -1 -> 6 compact / 8 normal. |
| `hue_thumb_height` | number | `-1` | Alto del thumb; -1 -> hue_height resuelto. |
| `hue_thumb_color` | string | `""` | Color del thumb/token de tema; vacío -> fg. |
| `hue_thumb_border_color` | string | `""` | Color del borde del thumb/token; vacío -> surface. |
| `hue_thumb_border_width` | number | `-1` | Ancho de borde del thumb; -1 -> 1. |
| `hue_thumb_radius` | number | `-1` | Radio uniforme del thumb; -1 -> min(width, height) / 2. Por esquina: hue_thumb_radius_tl/tr/br/bl. |
| `hue_thumb_shadow` | boolean | `true` | Toggle legacy de sombra del thumb: true usa shadow_sm del tema; false la desactiva. La sobrescriben hue_thumb_shadow_preset / capa o pila personalizada. |

#### Estilo extendido del track de tono (PartStyle hue_track)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `hue_track_radius_tl` | number | `-1` | Override de radio de esquina TL de track de tono; -1 hereda hue_track_radius; 0 = recta. |
| `hue_track_radius_tr` | number | `-1` | Override de radio de esquina TR de track de tono; -1 hereda hue_track_radius; 0 = recta. |
| `hue_track_radius_br` | number | `-1` | Override de radio de esquina BR de track de tono; -1 hereda hue_track_radius; 0 = recta. |
| `hue_track_radius_bl` | number | `-1` | Override de radio de esquina BL de track de tono; -1 hereda hue_track_radius; 0 = recta. |
| `hue_track_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `hue_track_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `hue_track_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `hue_track_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `hue_track_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `hue_track_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `hue_track_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `hue_track_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `hue_track_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `hue_track_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `hue_track_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `hue_track_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `hue_track_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `hue_track_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `hue_track_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `hue_track_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `hue_track_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `hue_track_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `hue_track_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `hue_track_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `hue_track_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `hue_track_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `hue_track_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `hue_track_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `hue_track_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

#### Estilo extendido del thumb de tono (PartStyle hue_thumb)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `hue_thumb_radius_tl` | number | `-1` | Override de radio de esquina TL de thumb de tono; -1 hereda hue_thumb_radius; 0 = recta. |
| `hue_thumb_radius_tr` | number | `-1` | Override de radio de esquina TR de thumb de tono; -1 hereda hue_thumb_radius; 0 = recta. |
| `hue_thumb_radius_br` | number | `-1` | Override de radio de esquina BR de thumb de tono; -1 hereda hue_thumb_radius; 0 = recta. |
| `hue_thumb_radius_bl` | number | `-1` | Override de radio de esquina BL de thumb de tono; -1 hereda hue_thumb_radius; 0 = recta. |
| `hue_thumb_shadow_preset` | string | `""` | "" hereda el booleano legacy hue_thumb_shadow; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `hue_thumb_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `hue_thumb_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `hue_thumb_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `hue_thumb_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `hue_thumb_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `hue_thumb_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `hue_thumb_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `hue_thumb_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `hue_thumb_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `hue_thumb_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `hue_thumb_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `hue_thumb_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `hue_thumb_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `hue_thumb_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `hue_thumb_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `hue_thumb_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `hue_thumb_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `hue_thumb_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `hue_thumb_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `hue_thumb_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `hue_thumb_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `hue_thumb_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `hue_thumb_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `hue_thumb_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

### Props de estilo del deslizador alpha

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `alpha_height` | number | `-1` | Alto total del carril alpha; -1 -> 14 compact / 20 normal. |
| `alpha_track_height` | number | `-1` | Alto del track; -1 -> 10 compact / 14 normal. |
| `alpha_track_radius` | number | `-1` | Radio uniforme del track; -1 -> alpha_track_height / 2. Por esquina: alpha_track_radius_tl/tr/br/bl. |
| `alpha_track_background` | string | `""` | Fondo del track; vacío -> surface_alt. |
| `alpha_track_border_color` | string | `""` | Color/token de tema; vacío -> border. |
| `alpha_track_border_width` | number | `-1` | Ancho de borde del track; -1 -> 1; 0 quita el borde. |
| `alpha_checker_color_a` | string | `""` | Color A del tablero (también usado por la vista previa); vacío -> surface. |
| `alpha_checker_color_b` | string | `""` | Color B del tablero (también usado por la vista previa); vacío -> surface_alt. |
| `alpha_thumb_width` | number | `-1` | Ancho del thumb; -1 -> 6 compact / 8 normal. |
| `alpha_thumb_height` | number | `-1` | Alto del thumb; -1 -> alpha_height resuelto. |
| `alpha_thumb_color` | string | `""` | Color del thumb/token de tema; vacío -> fg. |
| `alpha_thumb_border_color` | string | `""` | Color del borde del thumb/token; vacío -> surface. |
| `alpha_thumb_border_width` | number | `-1` | Ancho de borde del thumb; -1 -> 1. |
| `alpha_thumb_radius` | number | `-1` | Radio uniforme del thumb; -1 -> min(width, height) / 2. Por esquina: alpha_thumb_radius_tl/tr/br/bl. |
| `alpha_thumb_shadow` | boolean | `true` | Toggle legacy de sombra del thumb: true usa shadow_sm del tema; false la desactiva. La sobrescriben alpha_thumb_shadow_preset / capa o pila personalizada. |

#### Estilo extendido del track alpha (PartStyle alpha_track)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `alpha_track_radius_tl` | number | `-1` | Override de radio de esquina TL de track alpha; -1 hereda alpha_track_radius; 0 = recta. |
| `alpha_track_radius_tr` | number | `-1` | Override de radio de esquina TR de track alpha; -1 hereda alpha_track_radius; 0 = recta. |
| `alpha_track_radius_br` | number | `-1` | Override de radio de esquina BR de track alpha; -1 hereda alpha_track_radius; 0 = recta. |
| `alpha_track_radius_bl` | number | `-1` | Override de radio de esquina BL de track alpha; -1 hereda alpha_track_radius; 0 = recta. |
| `alpha_track_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `alpha_track_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `alpha_track_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `alpha_track_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `alpha_track_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `alpha_track_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `alpha_track_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `alpha_track_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `alpha_track_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `alpha_track_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `alpha_track_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `alpha_track_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `alpha_track_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `alpha_track_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `alpha_track_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `alpha_track_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `alpha_track_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `alpha_track_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `alpha_track_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `alpha_track_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `alpha_track_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `alpha_track_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `alpha_track_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `alpha_track_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `alpha_track_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

#### Estilo extendido del thumb alpha (PartStyle alpha_thumb)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `alpha_thumb_radius_tl` | number | `-1` | Override de radio de esquina TL de thumb alpha; -1 hereda alpha_thumb_radius; 0 = recta. |
| `alpha_thumb_radius_tr` | number | `-1` | Override de radio de esquina TR de thumb alpha; -1 hereda alpha_thumb_radius; 0 = recta. |
| `alpha_thumb_radius_br` | number | `-1` | Override de radio de esquina BR de thumb alpha; -1 hereda alpha_thumb_radius; 0 = recta. |
| `alpha_thumb_radius_bl` | number | `-1` | Override de radio de esquina BL de thumb alpha; -1 hereda alpha_thumb_radius; 0 = recta. |
| `alpha_thumb_shadow_preset` | string | `""` | "" hereda el booleano legacy alpha_thumb_shadow; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `alpha_thumb_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `alpha_thumb_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `alpha_thumb_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `alpha_thumb_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `alpha_thumb_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `alpha_thumb_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `alpha_thumb_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `alpha_thumb_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `alpha_thumb_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `alpha_thumb_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `alpha_thumb_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `alpha_thumb_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `alpha_thumb_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `alpha_thumb_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `alpha_thumb_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `alpha_thumb_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `alpha_thumb_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `alpha_thumb_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `alpha_thumb_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `alpha_thumb_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `alpha_thumb_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `alpha_thumb_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `alpha_thumb_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `alpha_thumb_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

### Props de estilo de la fila hex

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `input_height` | number | `-1` | Alto de la fila hex; -1 -> 26 compact / 40 normal. |
| `input_padding_x` | number | `-1` | Padding horizontal de la fila hex; -1 -> 8 compact / 10 normal. |
| `input_gap` | number | `-1` | Separación entre #, dígitos editables y copiar; -1 -> 6 compact / 8 normal. |
| `input_radius` | number | `-1` | Radio uniforme de la fila hex; -1 -> 6 compact / 9 normal. Por esquina: input_radius_tl/tr/br/bl. |
| `input_border_width` | number | `-1` | Ancho de borde de la fila hex; -1 -> 1 compact / 1.5 normal; 0 quita el borde. |
| `input_background` | string | `""` | Fondo de la fila hex; vacío -> surface_alt. |
| `input_border_color` | string | `""` | Color de borde de la fila hex; vacío -> border. |
| `input_text_color` | string | `""` | Color de los dígitos hex editables; vacío -> fg. |
| `input_prefix_color` | string | `""` | Color del prefijo # / texto atenuado; vacío -> fg_muted. |
| `input_font_size` | number | `-1` | Tamaño de fuente hex; -1 -> 11 compact / 13 normal. |

#### Estilo extendido de la fila hex (PartStyle input)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `input_radius_tl` | number | `-1` | Override de radio de esquina TL de fila hex; -1 hereda input_radius; 0 = recta. |
| `input_radius_tr` | number | `-1` | Override de radio de esquina TR de fila hex; -1 hereda input_radius; 0 = recta. |
| `input_radius_br` | number | `-1` | Override de radio de esquina BR de fila hex; -1 hereda input_radius; 0 = recta. |
| `input_radius_bl` | number | `-1` | Override de radio de esquina BL de fila hex; -1 hereda input_radius; 0 = recta. |
| `input_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `input_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `input_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `input_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `input_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `input_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `input_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `input_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `input_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `input_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `input_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `input_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `input_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `input_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `input_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `input_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `input_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `input_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `input_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `input_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `input_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `input_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `input_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `input_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `input_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

### Props de estilo del botón copiar

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `copy_icon_color` | string | `""` | Tinte del icono SVG copiar; vacío -> fg_muted. |
| `copy_icon_size` | number | `-1` | Tamaño del icono copiar; -1 -> 14 compact / 18 normal. |
| `copy_background` | string | `""` | Fondo del botón copiar; vacío -> transparent. |
| `copy_hover_background` | string | `""` | Fondo hover del botón copiar; vacío -> surface_alt. |
| `copy_radius` | number | `-1` | Radio uniforme del botón copiar; -1 -> theme.radius_xs. Por esquina: copy_radius_tl/tr/br/bl. |
| `copy_border_color` | string | `""` | Color de borde sólido del botón copiar; vacío -> border. |
| `copy_border_width` | number | `-1` | Ancho de borde del botón copiar; -1 -> 0 (auto 1 si hay border_gradient de copiar); 0 quita el borde. |
| `copy_button_size` | number | `-1` | Área clicable cuadrada; -1 -> 24 compact / 28 normal. |

#### Estilo extendido del botón copiar (PartStyle copy)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `copy_radius_tl` | number | `-1` | Override de radio de esquina TL de botón copiar; -1 hereda copy_radius; 0 = recta. |
| `copy_radius_tr` | number | `-1` | Override de radio de esquina TR de botón copiar; -1 hereda copy_radius; 0 = recta. |
| `copy_radius_br` | number | `-1` | Override de radio de esquina BR de botón copiar; -1 hereda copy_radius; 0 = recta. |
| `copy_radius_bl` | number | `-1` | Override de radio de esquina BL de botón copiar; -1 hereda copy_radius; 0 = recta. |
| `copy_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `copy_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `copy_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `copy_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `copy_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `copy_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `copy_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `copy_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `copy_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `copy_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `copy_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `copy_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `copy_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `copy_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `copy_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `copy_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `copy_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `copy_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `copy_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `copy_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `copy_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `copy_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `copy_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `copy_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `copy_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

### Props de estilo de las muestras de presets

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `preset_swatch_size` | number | `-1` | Alto de muestra y ancho mínimo del auto-fill; -1 -> 20 compact / 26 normal. |
| `preset_swatch_radius` | number | `-1` | Radio uniforme de muestra; -1 -> 5 compact / 8 normal. Por esquina: preset_swatch_radius_tl/tr/br/bl. |
| `preset_gap` | number | `-1` | Separación de la rejilla; -1 -> 5 compact / 8 normal. |
| `preset_border_color` | string | `""` | Color de borde de muestra inactiva; vacío -> border. |
| `preset_border_width` | number | `-1` | Ancho de borde de muestra inactiva; -1 -> 1. |
| `preset_active_border_color` | string | `""` | Color de borde de muestra activa; vacío -> primary. |
| `preset_active_border_width` | number | `-1` | Ancho de borde de muestra activa; -1 -> 2. |
| `preset_hover_border_color` | string | `""` | Color de borde hover para muestras inactivas; vacío -> fg_muted. |
| `preset_columns` | number | `0` | 0 = rejilla auto-fill; positivo = columnas explícitas. |

#### Estilo extendido base de muestras (PartStyle preset)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `preset_swatch_radius_tl` | number | `-1` | Override de radio de esquina TL de muestra base; -1 hereda preset_swatch_radius; 0 = recta. |
| `preset_swatch_radius_tr` | number | `-1` | Override de radio de esquina TR de muestra base; -1 hereda preset_swatch_radius; 0 = recta. |
| `preset_swatch_radius_br` | number | `-1` | Override de radio de esquina BR de muestra base; -1 hereda preset_swatch_radius; 0 = recta. |
| `preset_swatch_radius_bl` | number | `-1` | Override de radio de esquina BL de muestra base; -1 hereda preset_swatch_radius; 0 = recta. |
| `preset_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `preset_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `preset_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `preset_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `preset_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `preset_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `preset_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `preset_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `preset_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `preset_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `preset_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `preset_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `preset_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `preset_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `preset_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `preset_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `preset_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `preset_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `preset_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `preset_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `preset_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `preset_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `preset_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `preset_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `preset_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

#### Overrides extendidos hover de muestras (PartStyle preset_hover)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `preset_hover_radius_tl` | number | `-1` | Override de esquina para muestra hover; -1 hereda radio/esquina base; 0 = recta. |
| `preset_hover_radius_tr` | number | `-1` | Override de esquina para muestra hover; -1 hereda radio/esquina base; 0 = recta. |
| `preset_hover_radius_br` | number | `-1` | Override de esquina para muestra hover; -1 hereda radio/esquina base; 0 = recta. |
| `preset_hover_radius_bl` | number | `-1` | Override de esquina para muestra hover; -1 hereda radio/esquina base; 0 = recta. |
| `preset_hover_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `preset_hover_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `preset_hover_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `preset_hover_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `preset_hover_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `preset_hover_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `preset_hover_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `preset_hover_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `preset_hover_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `preset_hover_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `preset_hover_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `preset_hover_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `preset_hover_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `preset_hover_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `preset_hover_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `preset_hover_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `preset_hover_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `preset_hover_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `preset_hover_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `preset_hover_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `preset_hover_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `preset_hover_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `preset_hover_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `preset_hover_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `preset_hover_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

#### Overrides extendidos activos de muestras (PartStyle preset_active)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `preset_active_radius_tl` | number | `-1` | Override de esquina para muestra activa; -1 hereda radio/esquina base; 0 = recta. |
| `preset_active_radius_tr` | number | `-1` | Override de esquina para muestra activa; -1 hereda radio/esquina base; 0 = recta. |
| `preset_active_radius_br` | number | `-1` | Override de esquina para muestra activa; -1 hereda radio/esquina base; 0 = recta. |
| `preset_active_radius_bl` | number | `-1` | Override de esquina para muestra activa; -1 hereda radio/esquina base; 0 = recta. |
| `preset_active_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `preset_active_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `preset_active_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `preset_active_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `preset_active_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `preset_active_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `preset_active_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `preset_active_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `preset_active_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `preset_active_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `preset_active_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `preset_active_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `preset_active_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `preset_active_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `preset_active_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `preset_active_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `preset_active_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `preset_active_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `preset_active_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `preset_active_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `preset_active_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `preset_active_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `preset_active_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `preset_active_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `preset_active_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |

### Props de estilo de la banda de vista previa

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `preview_height` | number | `-1` | Alto de la banda de vista previa; -1 -> 24 compact / 36 normal. |
| `preview_radius` | number | `-1` | Radio uniforme de vista previa; -1 -> 6 compact / 9 normal. Por esquina: preview_radius_tl/tr/br/bl. |
| `preview_border_color` | string | `""` | Color de borde de vista previa; vacío -> border. |
| `preview_border_width` | number | `-1` | Ancho de borde de vista previa; -1 -> 1; 0 quita el borde. |

#### Estilo extendido de la banda de vista previa (PartStyle preview)

| Prop | Tipo | Default | Notas |
| --- | --- | --- | --- |
| `preview_radius_tl` | number | `-1` | Override de radio de esquina TL de vista previa; -1 hereda preview_radius; 0 = recta. |
| `preview_radius_tr` | number | `-1` | Override de radio de esquina TR de vista previa; -1 hereda preview_radius; 0 = recta. |
| `preview_radius_br` | number | `-1` | Override de radio de esquina BR de vista previa; -1 hereda preview_radius; 0 = recta. |
| `preview_radius_bl` | number | `-1` | Override de radio de esquina BL de vista previa; -1 hereda preview_radius; 0 = recta. |
| `preview_shadow_preset` | string | `""` | "" = sin sombra; none/off = sin sombra; sm/md/lg = preset de sombra del tema; custom = usa la capa personalizada única de abajo. |
| `preview_shadow_dx` | number | `0` | Offset X en px de la capa única personalizada. Se usa si shadow_preset está vacío o custom y alguna prop personalizada no es default; PartStyle::shadow_layers tipado admite pilas completas. |
| `preview_shadow_dy` | number | `6` | Offset Y en px de la capa única personalizada (default de capa 6). |
| `preview_shadow_blur` | number | `14` | Blur en px de la capa única personalizada (default de capa 14). |
| `preview_shadow_spread` | number | `0` | Spread en px de la capa única personalizada (default de capa 0). |
| `preview_shadow_color` | string | `""` | Color de la capa personalizada única (hex/token de tema); vacío/inválido -> transparent = Theme::shadow_color. |
| `preview_border_gradient_from` | string | `""` | Color inicial del gradiente de borde (hex/token de tema). from+to = 2 paradas; mid opcional = 3; vacío desactiva. Paradas inválidas se omiten; con menos de 2 válidas cae al borde sólido. |
| `preview_border_gradient_mid` | string | `""` | Parada central opcional del gradiente de borde; vacía = gradiente de dos paradas. |
| `preview_border_gradient_to` | string | `""` | Color final del gradiente de borde (hex/token de tema). Vacío desactiva. |
| `preview_border_gradient_angle` | number | `0` | Ángulo del gradiente de borde en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `preview_bg_gradient_from` | string | `""` | Color inicial del gradiente de fondo; reemplaza el fondo sólido al estar activo con to. Vacío desactiva; el manifiesto admite 2 o 3 paradas (API tipada hasta 4). |
| `preview_bg_gradient_mid` | string | `""` | Parada central opcional del gradiente de fondo; vacía = dos paradas. |
| `preview_bg_gradient_to` | string | `""` | Color final del gradiente de fondo; vacío desactiva. |
| `preview_bg_gradient_angle` | number | `0` | Ángulo del gradiente de fondo en grados: 0 = izquierda a derecha, 90 = arriba a abajo. |
| `preview_opacity` | number | `-1` | Opacidad de la parte 0..1; -1 = sin definir (1). En el panel multiplica el atenuado de disabled (x0.55). |
| `preview_border_beam` | boolean | `false` | true activa el BorderBeam por defecto; cualquier parámetro de haz no default también lo activa; false con parámetros default = apagado. |
| `preview_border_beam_width` | number | `-1` | Grosor del anillo del haz en px; -1 = default BorderBeam 1.5; 0 junto a glow 0 lo desactiva. |
| `preview_border_beam_glow` | number | `-1` | Radio de caída del brillo exterior en px; -1 = default 8; 0 = sin brillo. |
| `preview_border_beam_glow_strength` | number | `-1` | Multiplicador de alpha del brillo; -1 = default 0.5. |
| `preview_border_beam_speed` | number | `-1` | Recorrido del haz en vueltas/s; -1 = default 0.35; 0 = quieto. |
| `preview_border_beam_angle` | number | `0` | Rotación base en grados; default 0. |
| `preview_border_beam_softness` | number | `-1` | Ancho del arco brillante en radianes; -1 = default 0.35. |
| `preview_border_beam_beam` | number | `-1` | Intensidad del arco 0..1; -1 = default 0.8 (0 = solo conic suave). |
| `preview_border_beam_from` | string | `""` | Color inicial del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |
| `preview_border_beam_to` | string | `""` | Color final del gradiente del haz (hex/token de tema); vacío/inválido -> transparent = colores automáticos del tema. |


## Ejemplo de estilo (C++ tipado)

```cpp
using namespace bamboo::colorpicker;

ColorPickerProps props;
props.width = 320;
props.compact = false;
props.show_alpha = true;
props.show_preview = true;
props.presets = {"#ffffff", "#e7e5e4", "#d4b499", "#8a9a6b", "#1c1917"};

ColorPickerStyle& s = props.style;

// ── Panel: radios por esquina, sombras por capas, gradiente, haz ────────
s.panel_background = "surface";
s.panel_border_width = 1.0f;
s.panel_radius = 12.0f;
s.panel.corners.tl = 18.0f;             // el resto hereda 12
s.panel.corners.br = 6.0f;

ShadowLayer ambient;
ambient.dx = 0.0f; ambient.dy = 10.0f; ambient.blur = 28.0f;
ambient.spread = -2.0f; ambient.intensity = 0.9f;
ShadowLayer contact;
contact.dx = 0.0f; contact.dy = 2.0f; contact.blur = 4.0f;
s.panel.shadow_layers = std::vector<ShadowLayer>{ambient, contact};

s.panel.border_gradient = make_gradient("primary", "#8a9a6b", 135.0f);
BorderBeam beam;
beam.width = 1.5f; beam.glow = 8.0f; beam.speed = 0.35f;
s.panel.beam = beam;

// ── Campo SV + thumb ────────────────────────────────────────────────────
s.gradient_height = 160.0f;
s.gradient_radius = 10.0f;
s.gradient_field.border_gradient = make_gradient("#ffffff", "#000000", 45.0f);
s.gradient_thumb_size = 14.0f;
s.gradient_thumb.shadow = contact;      // atajo de único ShadowLayer
s.gradient_thumb.corners.tr = 3.0f;     // esquina superior derecha más recta

// ── Tracks y thumbs de tono / alpha ─────────────────────────────────────
s.hue_track_height = 12.0f;
s.hue_track.shadow_preset = ShadowPreset::Sm;
s.hue_thumb.beam = beam;
s.alpha_track_background = "surface_alt";
s.alpha_thumb.border_gradient = make_gradient("surface", "primary", 90.0f);

// ── Fila hex + botón copiar ─────────────────────────────────────────────
s.input_background = "surface_alt";
s.input_radius = 9.0f;
s.input.corners.tl = 14.0f;
s.input.border_gradient = make_gradient("border", "primary", 0.0f);
s.copy_hover_background = "surface_alt";
s.copy.border_gradient = make_gradient("primary", "#8a9a6b", 90.0f);

// ── Presets (base + overlays hover + active) ────────────────────────────
s.preset_swatch_size = 24.0f;
s.preset_swatch_radius = 7.0f;
s.preset.shadow_preset = ShadowPreset::Sm;
s.preset_hover.border_gradient = make_gradient("fg_muted", "primary", 90.0f);
s.preset_active.border_gradient = make_gradient("primary", "success", 90.0f);
s.preset_active.corners.br = 1.0f;

// ── Banda de vista previa ───────────────────────────────────────────────
s.preview.shadow_preset = ShadowPreset::Lg;
s.preview.border_gradient = make_gradient("border", "primary", 0.0f);
s.preview.opacity = 0.95f;

Element el = build(ui, props);
```

### Encadenado de raíz tras build

```cpp
using namespace bamboo;

Element el = build(ui, props);
const Theme& t = Theme::current();

ShadowLayer soft;
soft.dy = 8.0f; soft.blur = 20.0f;
ShadowLayer tight;
tight.dy = 2.0f; tight.blur = 4.0f;

el.rounded(14.0f)
  .no_shadow()
  .shadow_stack({soft, tight})
  .border_gradient(t.primary, t.success, 90.0f)
  .border_beam(BorderBeam{2.0f, 10.0f, 0.5f, 0.35f, 0.0f, 0.35f, 0.8f, t.primary,
                          colors::transparent});
```

Los métodos `Element` toman `Color` (no strings de token); convierte tokens con
`Theme::current()` o usa `style.panel` con strings. Estas llamadas ocurren
después de `build()`, así que ganan sobre los valores de `style.panel` en el
nodo raíz. Usa `.clear_border_gradient()`, `.no_shadow()` y `.effect(Effect{})`
para limpiar gradiente/sombra/haz de build si hace falta.

### Ejemplo de registro con props planas

```cpp
using namespace bamboo;

Element el = ui.components().create("colorpicker", ui, Props{}
    .set("state_key", "brand")
    .set("value", "#808080")
    .set("show_alpha", true)
    .set("show_preview", true)
    .set("presets", "#ffffff, #8a9a6b, #1c1917")
    .set("panel_radius_tl", 18.0)
    .set("panel_radius_br", 6.0)
    .set("panel_shadow_dy", 10.0)
    .set("panel_shadow_blur", 28.0)
    .set("panel_shadow_color", "#000000")
    .set("panel_border_gradient_from", "primary")
    .set("panel_border_gradient_to", "#8a9a6b")
    .set("panel_border_gradient_angle", 135.0)
    .set("panel_border_beam", true)
    .set("panel_border_beam_width", 1.5)
    .set("panel_border_beam_glow", 8.0)
    .set("gradient_thumb_shadow_preset", "md")
    .set("preset_active_border_gradient_from", "primary")
    .set("preset_active_border_gradient_to", "success")
    .set("preview_shadow_preset", "lg"));
```

Los mismos campos están disponibles por el registro como props planas del
manifiesto (`panel_radius`, `hue_track_height`, `preset_columns`,
`copy_icon_color`, `panel_radius_tl`, `panel_border_gradient_from`,
`panel_border_beam_width`, …). `compact` solo escala los defaults centinela;
cualquier valor explícito de estilo gana.

## Defaults guiados por el tema

Cada color por defecto se resuelve desde `Theme::current()` mediante
`logic::resolve_style`, así que el selector se adapta automáticamente a temas
oscuros y claros. Los strings de color vacíos y valores inválidos caen así:

| Props de estilo | Fallback de tema |
| --- | --- |
| `panel_background` | `surface` |
| `panel_border_color`, `hue_track_border_color`, `alpha_track_border_color`, `input_border_color`, `preset_border_color`, `preview_border_color`, `gradient_border_color`, `copy_border_color` | `border` |
| `gradient_thumb_color`, `hue_thumb_color`, `alpha_thumb_color`, `input_text_color` | `fg` |
| `gradient_thumb_border_color`, `hue_thumb_border_color`, `alpha_thumb_border_color` | `surface` |
| `hue_track_background`, `alpha_track_background`, `input_background`, `copy_hover_background` | `surface_alt` |
| `alpha_checker_color_a` | `surface` |
| `alpha_checker_color_b` | `surface_alt` |
| `input_prefix_color`, `copy_icon_color`, `preset_hover_border_color` | `fg_muted` |
| `preset_active_border_color` | `primary` |
| `copy_background` | `transparent` |
| `copy_radius` | `radius_xs` |
| Color de sombra ShadowLayer/preset (transparent) | `Theme::shadow_color` |
| Blur+dy de preset de sombra `sm`/`md`/`lg` | `Theme::shadow_blur_*` / `Theme::shadow_dy_*` |
| `from`/`to` transparentes de BorderBeam | colores automáticos del tema (primary -> primary más claro) |
| Sombra legacy del panel | `shadow_sm` compact / `shadow_md` normal |
| Sombras legacy de thumbs | `shadow_sm` |

Formatos aceptados en colores de estilo: `#rgb`, `#rrggbb`,
`#rrggbbaa`, `transparent`/`none`, o los tokens `bg`, `surface`,
`surface_alt`, `fg`, `fg_muted`, `border`, `primary`, `primary_fg`,
`danger`, `success`. Los colores inválidos caen al default de tema del campo;
en paradas de gradiente las inválidas se omiten (con menos de 2 válidas se
desactiva el gradiente); en sombras/haces, vacío o inválido resuelve a
transparent (color de sombra del tema / colores automáticos del haz).

## Límites honestos

- El botón copiar copia el hex plano de seis dígitos; el alpha vive aparte en
  `state_key.a` y no se incluye en el string de `colorpicker_selected` ni en
  la copia.
- No hay cuentagotas/muestreo de pantalla; el botón solo copia.
- Las muestras de preset guardan solo RGB (sin alpha por preset).
- BamboUI **no tiene CSS `outline`** ni `outline-offset`. Los anillos de borde
  son bordes normales, gradientes de borde o `BorderBeam` (una pasada de
  `Style::effect`), no una capa de outline separada. `BorderBeam` ocupa la
  única ranura `Style::effect`; usar otro efecto en el mismo nodo lo reemplaza.
- No existe método fluido `Element::clip_path`; usa `PartStyle::clip_path`
  (partes tipadas del selector) o `element.style().clip_path` (raíz o Style
  arbitrario).
- Las props del manifiesto representan como máximo **una** capa de sombra
  personalizada por parte y como máximo 3 paradas de gradiente
  (from/mid/to); las pilas multicapa `ShadowLayer`, `spread_x/y`, `intensity`,
  `opacity` por capa, gradientes de 4 paradas, posiciones explícitas y
  `clip_path` son solo C++ tipado / `Style` de raíz.
- `background_gradient` reemplaza el fondo sólido en vez de superponerse; en
  el campo SV pinta detrás de la superficie fija del lienzo saturación/valor.
- Los overrides de `preset_hover` aplican solo a muestras inactivas (la muestra
  activa conserva `preset_active`); el hover usa la instantánea `hover_style`
  del core (el hover suave animado requiere el soporte normal de transiciones
  del host).
- Los gradientes de borde solo pintan cuando el ancho de borde de la parte es
  > 0. El campo SV y el botón copiar auto-resuelven el ancho a `1` desde el
  centinela `-1` cuando su gradiente de borde está activo; fijar `0`
  explícitamente elimina el anillo.
- El campo hex no tiene override de borde de foco por selector: el foco se
  muestra con el caret/selección editable del core, no con un anillo
  tematizable (el core no expone pseudo-estilo de foco para nodos arbitrarios).
  El prefijo `#` y los dígitos editables son nodos de texto con campos de
  color/tamaño de fuente; no están envueltos en la superficie `PartStyle`.
- Los sliders son por puntero; no hay paso con flechas de teclado ni capa
  ARIA/lector de pantalla.
- La detección de cambio de la prop `value` compara con el último valor
  observado; reenviar el mismo string no distingue "reset controlado" de
  "valor inicial sin cambios", así que el estado manda en ese caso.
- Los nodos decorativos de gradiente/tablero/thumb son transparentes al puntero
  para no bloquear el arrastre; overlays hijos personalizados de apps deberían
  hacer lo mismo con `ignore_pointer()`.
- Las 16 celdas del tablero dentro de `.preview_checker` / `.alpha_checker` son
  rectángulos internos sin clave; todos los nodos significativos listados
  arriba tienen claves estables.

## Animaciones enlazadas

- Rol `enter` → clip `colorpicker/enter/palette_pop` (cableado automático por el registro).
- Rol `click` → clip `colorpicker/click/swatch_pop` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta.
Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md)
y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
- [Sombras](../guides/shadows.md)