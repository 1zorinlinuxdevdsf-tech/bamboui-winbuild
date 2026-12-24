---
title: "API de Element"
group: reference
order: 20
summary: "Todos los mutadores fluidos de Element agrupados por familia, tal como están en include/bamboo/ui/element.hpp, con las primitivas div/row/col/text/spacer."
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

> 🌐 [Read in English](../../en/reference/element-api.md)

# API de Element (referencia)

`Element` (`include/bamboo/ui/element.hpp`) es un handle por valor
hacia un nodo de la arena del frame. Cada mutador escribe en el nodo al
momento y devuelve el propio handle para encadenar. Esta página lista la
superficie pública por familia; la semántica de layout está en la
[guía de Layout](../guides/layout.md).

Primitivas: `div()` (contenedor), `row()` (div en fila),
`col()` (div en columna), `text(s)` (nodo de texto pelado) y
`spacer()` (div con grow). Lectura: `id()`, `valid()`,
`rect()` y `style()`.

## Flex y flujo

`flex()` / `flex_row()`, `flex_col()`, `grow(v)`,
`shrink(v)` (default 1; `shrink(0)` opt-out), `basis(len)`, `wrap()` / `nowrap()`
`items(Align)` + `items_start/center/end/stretch/baseline()`
`justify(Justify)` + `justify_start/center/end/between()`
`gap(v)` + `gap_1..gap_6()` (4 a 24 px por paso de 4)

## Block, grid y orden

`block()`, `grid()`, `grid_cols(n|template)`,
`grid_rows(n|template)`, `grid_auto_fill(min_width)`,
`grid_col(c)`, `grid_row(r)`, `grid_span(cols, rows)`
`order(n)`, `align_content(v)`
`margin_auto_x()` / `margin_auto_y()` (márgenes auto en el eje)

## Tamaño y espaciado

`w(len)`, `h(len)`, `size(w, h)`, `size_full()`,
`full_width()`, `fit_content()`, `fit_width()`, `fit_height()` (intención
explícita `Length::Fit`, no se estiran en el eje cruzado), `aspect_ratio(v)`,
`min_w/min_h(len)`, `max_w/max_h(len)`
`p/px/py/pt/pr/pb/pl(v)` + `p_1/p_2/p_3/p_4/p_5/p_6/p_8()`
`m(v)`, `mx(v)`, `my(v)`

## Posición y capas

`absolute()`, `allow_overlap(bool)` (default: no solapar en flujo)
`top/right/bottom/left(v)` (en flujo relativo desplazan sin mover hermanos; en
absoluto resuelven contra el padding box del contenedor)
`index(n)` — capa de paint del subárbol (0 = orden del árbol; kOverlayIndex = 1000 para overlays de ventana)

## Layout incremental

`layout_dirty(bool = true)` — marca este subárbol para
`layout::relayout_dirty()` (`<bamboo/ui/layout.hpp>`): se re-mide/coloca solo
el ancestro con ancho y alto definidos, sin tocar hermanos no sucios. Límites y
fallback en [Layout](../guides/layout.md#relayout-incremental-por-subárboles-sucios).

## Pintura

`bg(color)`, `bg_gradient(from, to, angle)` (0 = izq→der, 90 = arriba→abajo)
`opacity(v)`, `clip()`, `rounded(v)` + `rounded_full/sm/md/lg/xl()`
`rounded_tl/tr/br/bl(v)`, `superellipse(power)`
`border(width, color)`, `border_color(color)`
`effect(Effect)`, `blur(sigma)`, `blur_mask(top, bottom)`, `liquid_glass(LiquidGlass)` (cristal con refracción) y `grain(Grain)` / `grain(intensity, scale, dither, speed)` (grano + dithering post-contenido) y `border_beam(BorderBeam)` (borde degradado animado con glow) y `vibrancy(sigma, Vibrancy)` (blur + saturación/brillo/contraste/tinte; ver [Effects](../components/effects.md)). Para post-procesos WGSL data-driven usa `element.effect(effects::make_post_effect(id, numbers, colors))` o el helper `effects::post_process(element, id, numbers, colors)` (ver [Efectos custom](../guides/custom-effects.md))
`custom_paint(std::shared_ptr<const CustomPaintSource>)` adjunta una superficie GPU (`shader_surface`, `canvas`, `scene3d`) al nodo: el renderer la pinta/compone con el `Style` del nodo y sigue su `content_signature()` para daño local
`text_gradient(Gradient)` / `text_gradient(from, to, angle)` / `disable_text_gradient()` rellena los glifos de un nodo de texto con el gradiente (equivalente a `background-clip:text`); compatible con clips CSS que animan `background-image`
`anim_offset(x, y)`, `anim_scale(s)`, `translate_pct(x, y)`

## Sombras

`shadow(layer)` (reemplaza), `shadow_add(layer)` (apila, máx. 4),
`shadow_stack({...})`, `no_shadow()`
`shadow(blur, dy, color)` (firma de compatibilidad de una capa)
`shadow_sm()` / `shadow_md()` / `shadow_lg()` (presets del tema)
`shadow_hover(layer)` (la sombra cambia en hover; el resto no)
Detalle en [Sombras](../guides/shadows.md).

## Texto (superficie genérica)

`text_size(v)`, `text_color(color)`, `font_weight(w)`, `font_family(name)` (familia por nodo; el manifiesto de `text` no la expone, se fija tras crear)
`letter_spacing(v)`, `leading(v)` (line-height), `text_align(v)`,
`cell_grid(w)` (layout en columnas fijas de `w` px; terminal)
`text_wrap(v)` (Wrap/NoWrap/Ellipsis/Balance), `line_clamp(n)`,
`ellipsis()` (una línea + corte), `text_offset(x, y)`
`text_selectable(bool)`, `text_runs(runs)`, `text_placeholder(bool)`
`shape(ShapePaint)` — forma analítica inscrita en la caja (rect/línea/polígono/elipse)

## Media e iconos en el nodo

`icon_svg(svg)`, `icon_tint(color)`, `icon_stretch()`
`image_path(path)`, `image_fit(Stretch/Contain/Cover)`
`editable(bool)`, `multiline(bool)`, `selection_bezier(bool)` (esquinas redondeadas en la selección)

## IME por nodo

`ime_enabled(bool)` (default `true`) habilita/deshabilita el cliente IME del
campo o superficie. `ime_preedit(text, cursor, underline)` /
`clear_ime_preedit()` escriben el overlay inline en `Node::ime_state`
(`NodeImeState`: `preedit_text`, `preedit_cursor`, selección, visibilidad y
subrayado; el renderer usa los tokens `Theme::ime_preedit*`). Hooks de
superficie enfocable: `on_ime_commit(fn(std::string_view))`,
`on_ime_delete_surrounding(fn(offset, n) -> bool)`, `on_ime_reset(fn)`,
`on_ime_cursor_rect(fn(x, y, w, h) -> bool)` y
`on_ime_surrounding_text(fn(text, cursor, anchor) -> bool)`. Detalle en
[Entrada IME](../guides/input-ime.md).

## Resize y splits

`resizable` / `resize_grip(bool)` / `resize_key(k)` / `resize_limits(min_w, min_h)`
`splitter(FlexDirection)`, `split_ratio(v)`, `split_limits(a, b)`,
`split_radius(v)`, `split_style_panels(bool)`, `split_key(k)`
El componente `resize` es el camino recomendado para barras entre paneles.

## Bindings retenidos (valores vivos)

`bind_style(fn(Style&), {&señales}, {claves_state})`, `bind_bg`,
`bind_opacity`, `bind_text_color`, `bind_border_color`,
`bind_text(fn()->std::string)`, `bind_bounds(fn(Rect actual, Rect padre)->Rect)`.
Adjuntan un valor declarativo al nodo; el host lo reevalúa en sitio cuando
cambia una fuente (`Signal` o clave de `State`) y clasifica automáticamente
paint-only, override de geometría o layout. No hace falta llamar a
`set_paint_update`/`request_paint`. Detalle y ejemplos en
[Actualizaciones retenidas y bindings](../guides/retained-updates.md).

**Camino recomendado:** los bindings son el default automático para toda app
normal (labels, contadores, barras, listas, valores animados); el motor elige
paint-only, geometría retenida, layout incremental o full según corresponda.
Ver [guía de decisión](../guides/paint-only-guide.md).

**Avanzado/legacy (escape hatch):** `Element::text_value(s)`,
`Element::set_bounds(rect)`, `Ui::find(key)`, `Ui::set_paint_update()` y
`Ui::request_paint()`. Solo para hot paths perfilados con layout estático y
caja fija; no actualizan layout/hit-testing/foco/scroll/hijos y pueden dejar
la UI incoherente si se usan mal. Verificá con `BAMBOO_PAINT_AUDIT=1`.
`Ui::refresh_bindings()` reevalúa todos los bindings en el próximo frame.

## Composición

`child(Element)` (por valor y por referencia), `when(cond, fn)`
(condicional fluida), `key(k)` (identidad estable del nodo, p. ej. en drag-and-drop)

## Eventos

`on_click(fn)`, `on_right_click(fn(x, y))`, `on_click_outside(fn)`
`on_hover_enter(fn)`, `on_hover_leave(fn)`, `hover_style(style)`
`on_drag(fn(normalizado))`, `drag_vertical(bool)`, `on_drag_xy(fn(nx, ny))`
`on_text_change(fn(texto))`, `on_enter(fn)`, `on_escape(fn)`
`on_wheel(fn(dx, dy)) -> bool` (rueda cruda antes de los scroll containers;
la usa el terminal para mouse reporting) y `on_layout(fn(Rect))` (caja final
tras cada layout; el terminal deriva su grilla de ahí).
Drag-and-drop de items: `drag_item(key, group)`, `drag_axis(axis)`,
`drag_bounds(bool)`, `drop_target(accepts, on_drop)`, `on_drop(fn)`,
`on_drag_start(fn)` — detalle en [Arrastrar y soltar](../guides/drag-and-drop.md).
`ignore_drag(bool)` saca a un nodo (y todo su subárbol) del hit test que busca
un drag source: un botón o selector dentro de una superficie arrastrable
(titlebar, cabecera de panel) conserva su clic y no inicia el arrastre del
ancestro.

## Enlaces

`on_link(std::function<bool(std::string_view href)>)` intercepta los clics en
runs de enlace (`TextRun::link`) de todo el subárbol. Gana el ancestro más
cercano; devolver `true` consume el clic y `false` lo deja pasar al ancestro
siguiente y, al final, al abridor del sistema. `on_click` sigue siendo para el
nodo; `on_link` es por rango de texto. Detalle en
[Eventos](../guides/events.md#enlaces-en-texto).

## Cursor

`cursor(Cursor)` (fuerza una forma en el subárbol; `Cursor::Auto` = la del host),
`disable_cursor(Cursor)`, `disable_cursors(CursorSet)` (p. ej. `{Cursor::IBeam, Cursor::Hand}`),
`disable_all_cursors()` (oculta el puntero). Una forma prohibida cae a la flecha;
con la flecha prohibida el puntero se oculta. Detalle en
[Eventos e input](../guides/events.md#cursor-del-puntero).

## Scroll en el nodo

`scroll_enabled(bool)`, `scroll_options(ScrollOptions)`
`scroll_reveal(v)`, `scroll_reveal_on_hover(bool)`, `scroll_key(k)`
`virtualized(bool)`, `virtual_row_height(v)`, `virtual_overscan_rows(n)` (filas extra sobre/bajo la ventana virtualizada) — detalle en [Scroll](../guides/scroll.md).

## Superficies enfocables (componentes que son apps)

`focusable(bool)` marca el nodo como superficie con teclado propio (necesita `key()`): un press sobre él o un descendiente le da el foco; `Ui::request_focus(key)` lo enfoca por código y `Ui::surface_focused(key)` lo consulta. Sus handlers, ofrecidos antes que los campos del host:
`on_key(fn(key, action, mods) -> bool consume)`, `on_char(fn(codepoint) -> bool consume)`,
`on_pointer_down/move/up(fn(x, y local))` (down implica captura hasta el release).
Los hooks IME de superficie son `on_ime_commit`, `on_ime_delete_surrounding`,
`on_ime_reset`, `on_ime_cursor_rect` y `on_ime_surrounding_text` (ver
[IME por nodo](#ime-por-nodo)).
Detalle en [Crear un componente](../components/creating-a-component.md).

## Atajos por nodo

`shortcut_enabled(Shortcut, bool)`, `disable_shortcut(Shortcut)`,
`shortcuts_enabled(bool)` (los cuatro de edición a la vez).

## Animación y transiciones

`motion(step)` adjunta un player paint-only (v1 o CSS schema 2) devuelto por
`ui.anim().motion/play/.../play_css`; el core lo muestrea cada frame sin
layout. `hover_transition(clip_id)` activa la mezcla opt-in del estilo de
hover con la curva de un clip. `transition(css)` registra una lista de
transiciones CSS (`"opacity 200ms ease, transform 300ms cubic-bezier(...) 50ms"`)
para que el hover de un nodo con `hover_style` interpole cada propiedad con su
duración, timing y delay; en nodos sin `hover_style` el mismo motor interpola
cambios de estilo entre frames (transiciones generales). Sin llamarlo el hover
sigue siendo instantáneo.
`layout_transition(key, duration_ms = 300, timing = ease())` marca el nodo para
FLIP: el host captura su rect antes del rebuild, deja que el layout real
produzca el rect final y anima la diferencia con translate+scale paint-only sin
layout por frame. `on_animation_event(fn)` registra un callback que recibe
`anim::CssEvent` (`animationstart/iteration/end/cancel` y
`transitionrun/end/cancel`) con timestamps del reloj del runtime.
Detalle en [Animaciones](../guides/animations.md),
[Animaciones y transiciones CSS](../guides/css-animations.md),
[Animaciones de layout, auto y FLIP](../guides/css-layout-animations.md) y
[Transiciones generales, eventos y timelines de scroll](../guides/css-timelines-events.md).

## Siguientes pasos

- [Guía de Layout](../guides/layout.md) — cómo se combinan.
- [API C++](cpp-api.md) — el resto de cabeceras.
