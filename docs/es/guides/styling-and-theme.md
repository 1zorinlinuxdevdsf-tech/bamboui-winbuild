---
title: "Estilo y tema"
group: guides
order: 20
summary: "Theme y sus tokens, Color (rgb/oklch), la gramática de colores string de los componentes, gradientes, radios por esquina, bordes y opacidad."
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

> 🌐 [Read in English](../../en/guides/styling-and-theme.md)

# Estilo y tema

La regla corta: **los componentes nunca hardcodean colores; leen el tema**. `Theme` (`include/bamboo/ui/theme.hpp`, valores en `src/ui/theme.cpp`) es un struct de tokens. Cambiar de tema repinta la ventana sin reconstruir componentes que solo leen tokens.

## Los dos temas que trae el árbol

`Theme::dark()` y `Theme::light()` se construyen en OKLCH con croma 0 en los grises (sin fuga azul/violeta) y un único acento con color: el verde bambú en el hue 152. En oscuro, `primary` es ese verde; `shadow_color` es negro premultiplicado con alfa 110, y en claro baja a 45 para no ensuciar sobre blanco.

```cpp
Theme theme = Theme::dark();
theme.bg = rgb(0x0B0B0B);
theme.surface_alt = rgb(0x202020);
Theme::set(theme);
const Theme& t = Theme::current();
```

En una vista recibes el tema por `ui.theme()`. En helpers que no reciben `Ui` (un builder tipado, un sistema de sombras), `Theme::current()` es la lectura correcta, no una variable propia.

## Tokens

| Token | Uso típico |
| --- | --- |
| `bg` / `surface` / `surface_alt` | Fondo de ventana, tarjetas/paneles, superficies elevadas |
| `fg` / `fg_muted` | Texto principal y secundario |
| `border` | Trazo por defecto de paneles, inputs, menús |
| `primary` / `primary_fg` | Acción principal y su texto encima |
| `danger` / `success` | Estados destructivos y de éxito |
| `shadow_color` + blur/dy por preset | El sistema de sombras (ver [Sombras](shadows.md)) |
| `ime_preedit` / `ime_preedit_underline` / `ime_preedit_background` / `ime_preedit_selection` | Texto, subrayado, fondo y selección del preedit IME inline (ver [Entrada IME](input-ime.md)) |
| `ime_candidate_background` / `ime_candidate_text` / `ime_candidate_selected` | Paleta de la lista de candidatos expuesta por `ImeService` |

Radios del tema: `radius_xs/sm/md/lg/xl` (4/6/10/14/20), más dos radii con nombre propio — `radius_panel` (slots de layout) y `radius_input` (campos de texto y selects) — porque visualmente no son el mismo md. Tipografía base: `font_size = 15`, `line_height = 1.35`, y el paso de espaciado `space = 4` (el helper `space(step)` devuelve step por 4 px lógicos).

## Color

`Color` es un struct RGBA8 directo. Las fábricas del core:

```cpp
Color a = rgb(0x2A2A2A);
Color b = rgba(0x000000, 120);
Color c = oklch(0.68f, 0.17f, 152.0f);
Color d = with_alpha(a, 0.5f);
Color e = mix(a, b, 0.5f);
colors::transparent; colors::white; colors::black;
```

## Pintar un elemento a mano

Sobre cualquier `Element` (un `div()` incluido):

```cpp
Element card = div()
    .flex_col().gap(8.0f).p(16.0f)
    .bg(t.surface)
    .rounded_md()
    .border(1.0f, t.border)
    .opacity(0.9f);

card.bg_gradient(rgb(0x68D391), colors::transparent, 90.0f);
card.clip();
```

- `bg_gradient(from, to, angle)` pinta un degradado lineal en la caja del nodo: ángulo en grados, 0 de izquierda a derecha y 90 de arriba abajo. Cada stop conserva su alfa, así que degradar a transparente es el mismo camino que un degradado al uso.
- Radios por esquina: `rounded_tl/tr/br/bl(v)`. La esquina de Discord (superelipse) es `superellipse(power)` con `rounded` a media caja.
- `border(width, color)` y `border_color(color)` para el trazo; el borde conserva su color aunque el fondo sea un degradado.

## La gramática de colores string en componentes

Los props de componente llevan el color como string para que el manifiesto sea agnóstico del renderer. La gramática compartida (la implementa, p. ej., `shadow::detail::themed` en `ShadowProps.hpp`, declarada como la misma de todos los componentes) acepta:

| Forma | Ejemplo |
| --- | --- |
| Hex | `"#1a1a1a"`, `"#fff"`, `"#00000080"` |
| Token del tema | `"primary"`, `"surface_alt"`, `"border"`, `"fg_muted"` |
| Vaciar el efecto | `"none"` o `"transparent"` |
| String vacío | usa el default de este componente (varía por prop: léelo en su página) |

Los tokens reconocidos son los nombres de campo del tema: `bg`, `surface`, `surface_alt`, `fg`, `fg_muted`, `border`, `primary`, `primary_fg`, `danger`, `success`. Así, un botón fantasma es simplemente background transparente con su hover, y un panel con radios por esquina usa los mismos strings que un menú contextual.

## Hover sin pelear con el layout

El hover es una segunda pintura, no un re-layout: el componente guarda un `hover_style` copiado del suyo y el host lo aplica al nodo objetivo (un solo nodo: el hoverable más profundo; ver [Eventos e input](events.md)). El cambio es instantáneo en `App::run`, sin interpolación temporal. A mano:

```cpp
Style hover = card.style();
hover.bg = t.surface_alt;
card.hover_style(hover);
```

Los botones ya lo hacen por ti con `hover_background`, `hover_border_color` y `hover_text_color` (ver la página de `button`). El detalle del sistema está en [Animaciones](animations.md).

El estilo de hover también mezcla el **efecto de fondo** (`Style::effect`): un cristal puede hincharse bajo el puntero cambiando `magnify`, `tint` o `light` en su `hover_style`, y un blur puede subir su sigma. Ver [Effects](../components/effects.md#hover-y-transiciones).

## Límites

- Un color string irreconocible cae al fallback del componente, no rompe nada: si un color no aparece, revisa primero el nombre del token.
- `opacity` en un nodo se cascada a su subárbol (frente a una sombra o el scrim de un overlay, que multiplican solo su propia pintura). Para oscurecer el fondo sin apagar el panel, usa un overlay (ver [Overlays, menús y tooltips](overlays-menus-tooltips.md)).

## Siguientes pasos

- [Sombras](shadows.md) — elevación con la silueta del propio nodo.
- [Texto](text.md) — runs, pesos y escala tipográfica.
