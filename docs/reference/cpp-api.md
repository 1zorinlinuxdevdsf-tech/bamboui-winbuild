---
title: "API C++"
group: reference
order: 10
summary: "Mapa de las cabeceras públicas de include/bamboo/: qué incluye cada una, quién la consume y por qué el umbrella header se queda genérico."
---

# API C++ (referencia)

La superficie pública vive en `include/bamboo/`. Esta página es el mapa
honesto de ese directorio: si una cabecera no está aquí, o es interna
(`src/`) o no existe.

## El umbrella

```cpp
#include <bamboo/bamboo.hpp>
using namespace bamboo;

Element view(Ui& ui) {
    return div().flex_col().gap_3().p_6()
        .child(ui.components().create("text", ui, Props{}.set("value", "Hola")));
}
```

`bamboo.hpp` incluye el core genérico (componente, app, eventos, frame,
log, atajos, color, elemento, layout, señal, estilo, scroll, tema, unidades) y **a
ningún componente concreto**. Incluye la cabecera de un componente solo cuando
necesitas su API tipada o su lógica, como hace el ejemplo con
`<bamboo/components/slider/SliderApi.hpp>`.

## Core — `include/bamboo/core/`

| Cabecera | Contenido |
| --- | --- |
| `app.hpp` | `WindowOptions`, la interfaz `Ui` (tema, registro, escala, tamaño, `pointer_position`/`held_modifiers`, repaint/bindings (`refresh_bindings`), foco de editables y de superficies (`request_focus`/`surface_focused`/`focus_edit`), hooks globales de teclado (`add_global_key_handler`/`remove_global_key_handler`, `focused_surface_key`, `text_input_focused`, `caret_visible`), portapapeles completo (`can_*`/`get_clipboard_text`/`set_clipboard_text`), diálogo de fichero (`pick_file`), temporizadores, overlay de ventana, controles de ventana, estado, splits, scroll (`scroll_offset`/`scroll_offset_x`/`set_scroll_offset`/`set_scroll_offset_x`) y anim) y `App::run` (dos sobrecargas). `request_paint`/`set_paint_update`/`find` son escape hatch avanzado/legacy; los bindings (`Element::bind_*` + `Signal`/`State`) son el camino recomendado. |
| `embedded.hpp` | `Embedded`: modos attach/overlay/offscreen, tick/render y reenvío de input del host. |
| `embedded_c.h` | (en la raíz de bamboo) ABI C: handles opacos y helpers de construcción de vistas sin C++. |
| `frame.hpp` | `Frame`, `Node` y `UpdateMode`: la arena por frame, rects (con `kLayoutOverflowEpsilon`/`rect_overflows_parent` para diagnóstico), selección de texto, regiones de enlace, callbacks por nodo, flag `layout_dirty`, bindings pendientes (`BindingSpec`: style/text/bounds + fuentes Signal/State) y el modo de update diagnóstico (`global`/`structural`/`layout-incremental`/`paint(bindings)`/`manual`, `update_mode_name`). `Frame::pointer()` da la posición del puntero que vio el host, para efectos de paint que la usan (luz de cursor del cristal). Lo consumes vía `Element`, rara vez directo. |
| `events.hpp` | `PointerEvent` / `KeyEvent` para hosts que conducen su propio input. |
| `keyboard.hpp` | `KeyMod`, `KeyAction`, `GlobalKeyEvent`, `KeyResult`, `GlobalKeyHandler`: el contrato del hook de teclado global que se registra en `Ui`. |
| `state.hpp` | `State`: el almacén del host (float/int/bool/string por clave, con hook de cambio por clave y tracking de lecturas durante `build()` para bindings retenidos). |
| `dragdrop.hpp` | `DropEvent`, `DragSession` y las consultas dragdrop:: de solo lectura del gesto en curso. |
| `shortcuts.hpp` | `Shortcut` (SelectAll/Copy/Cut/Paste) y la política global en `shortcuts::`. |
| `hot.hpp` / `hot_module.hpp` | Configuración y contrato del módulo recargable (símbolos, ABI, estado de recarga por fases). |
| `inspector.hpp` | `inspect_tree`, `inspect_path_at` e `inspect_update_mode` (modo de update del frame; `InspectOptions::show_update_mode` lo antepone al dump): lectura textual del frame sin ventana. |
| `bench.hpp` | `bench::Snapshot`/`Counters`: el JSON del primer frame para benchmarks. |
| `log.hpp` | Niveles y macros `BAMBOO_TRACE/INFO/WARN/ERROR`, más el sink único para el espejo de devtools. |

## UI — `include/bamboo/ui/`

| Cabecera | Contenido |
| --- | --- |
| `element.hpp` | `Element` fluido y las primitivas `div/row/col/text/spacer`. La referencia de mutadores está en [Element](element-api.md). |
| `layout.hpp` | API del motor: `layout::compute`, `resolve_inheritance`, `run_layout_hooks`, `relayout_subtree`, `relayout_dirty`, `relayout_animated_node`, `set_scroll_offset`, `step_scroll`. Ver [Layout](../guides/layout.md). |
| `transform.hpp` | `Mat4`, `Point3`, `transform_list_matrix`, `project_point` y `style_transform_matrix` para transform 2D/3D con proyección CSS. |
| `filter.hpp` | `FilterList`, `parse_filter_list`, `interpolate_filter_list` y `apply_filter_color`. |
| `clip_path.hpp` | `ClipPath`, `ResolvedClipPath`, `parse_clip_path`, `interpolate_clip_path` y `clip_path_contains`. |
| `cursor.hpp` | `Cursor` (formas del puntero, `Auto` y `Hidden`) y `CursorSet` (conjunto de formas para prohibir). Se usan con `Element::cursor` y `Element::disable_cursor(s)`. |
| `style.hpp` | `Style` (el bloque POD por nodo) y los enums de layout/pintura: FlexDirection, Align, Justify, Display, GridTemplate y tracks, TextWrap, Gradient, Effect. |
| `theme.hpp` | `Theme` con los presets dark/light y el acceso global current()/set(). |
| `color.hpp` | `Color`, rgb/rgba/oklch/with_alpha/mix y colors::transparent/white/black. |
| `signal.hpp` | `SignalBase`, `Signal<T>` y `SignalHook` (hook global legacy + hook con fuente para el host retenido). |
| `units.hpp` | `Length` (px/pct/auto/fit; `fit_length()`), `Edges`, `Radius4` y kAuto. |
| `shadow.hpp` | `ShadowLayer/Stack`, constantes de cota y geometría de sombra compartida con el renderer. |
| `scroll.hpp` | `ScrollOptions` y los enums de barra/eje/reveal, más el default global de reveal. |
| `text_run.hpp` | `TextRun`: un tramo de texto con estilo (peso, cursiva, código, enlace, chip) y `background` rectangular para celdas/resaltados. |

## Sistema de componentes — `include/bamboo/component/`

| Cabecera | Contenido |
| --- | --- |
| `props.hpp` | `Props`: la bolsa string/number/boolean que el registro distribuye (setters fluidos y lectores con fallback). |
| `manifest.hpp` | `Manifest/PropSpec` y `parse_manifest`. |
| `registry.hpp` | `ComponentRegistry`: install/update_manifest/register_builder/create/animation/defaults, y load_components (la tabla generada). Registro perezoso: `install` guarda manifiesto + entry C sin parsear; el manifiesto se parsea en su primer uso y el entry solo se llama en el primer `create` de ese id; `preload_parsed()` calienta los manifiestos tras cargar la app. |
| `entry.hpp` | El macro `BAMBOO_COMPONENT_ENTRY` que exporta el símbolo C de cada componente. |

## Animaciones — `include/bamboo/anim/`

| Cabecera | Contenido |
| --- | --- |
| `AnimClip.hpp` | `Clip`, `Channel`, `parse_clip` (schema 1 y 2) y `Clip::css`/`is_css`. |
| `anim.hpp` | `Ui::anim()`: `Anim`, `AnimStep` (incluye `play_css`, `css_local_ms`, `css_apply`, `css_spec`, reloj falso, `active()`, `mix()`). |
| `Motion.hpp`, `Lift.hpp` | Helpers paint-only (`motion_hover/press/click/loop/enter/manual`) y `lift()`. |
| `Timing.hpp` | `TimingFunction`: keywords CSS, `cubic-bezier`, `steps`, `linear()`, easings legacy y springs. |
| `CssProperties.hpp` | Registro `CssProperty`, `CssValue`, transforms, parser de valores CSS e interpolación/composición; puente a `Style`. |
| `CssAnimation.hpp` | `Keyframe`, `AnimationSpec`, `CssAnimationData` y parser de shorthand `animation`. |
| `CssEffect.hpp` | Fase CSS (`compute_css_phase`), muestreo de keyframes y `apply_css_layers` para múltiples animaciones por nodo. |
| `CssTransitions.hpp` | `TransitionList`, parseo shorthand/longhands y `blend_transition_style`. |
| `CssLayout.hpp` | Clasificación layout/paint, `capture_css_layout_base`, `sample_css_layout_layers` y `CssLengthContext` para `auto`. |
| `CssTimeline.hpp` | `TimelineSpec`, parseo `scroll()/view()/animation-range` y `resolve_css_timeline_progress`. |
| `CssEvents.hpp` | `CssEventType`, `CssEvent`, `CssEventTracker` y callbacks de ciclo de vida. |
| `CssTransitionRuntime.hpp` | `CssTransitionRuntime` (transiciones generales por clave estable) y eventos de transición. |
| `Flip.hpp` | `FlipTracker` y `FlipRun` para transiciones FLIP paint-only. |
| `CssParser.hpp` | Convertidor CSS real → JSON schema 2 (`css_to_clip_json`). |

## Componentes — `include/bamboo/components/<id>/`

Cada carpeta pública refleja un manifiesto. Patrón habitual de un componente:
`<X>Types.hpp` (sus props tipadas), `<X>Api.hpp` (su build tipado),
más `<X>Syntax/Logic` cuando expone esos ayudantes. Los namespaces
no siempre coinciden con el id — tres casos a tatuarse:

| Id | Namespace C++ | Por qué |
| --- | --- | --- |
| switch | `bamboo::toggle` | switch es palabra clave en C++ |
| input | `bamboo::field` | Nombre histórico del campo de texto |
| contextmenu | `bamboo::menu` | El panel y sus filas viven en menu:: |
| markdown | `bamboo::markdown` | `MarkdownApi.hpp` (view/outline/parse/Stream), `MarkdownTypes.hpp` (ViewProps, Parts, eventos) y `MarkdownDocument.hpp` (modelo). Ver [su página](../components/markdown.md). |

`code_editor` es el caso especial: además de Types y CodeSyntax trae
`CodeEditorApi.hpp` (build tipado `code_editor::build(ui, props)`, buffer,
zoom, símbolos) y `SyntaxProvider.hpp` (la interfaz que el host implementa);
ver su página. El texto no tiene build tipado: se crea por registro o con
la primitiva `text()`, y `bamboo::txt::api` cubre medición (incluida la
sobrecarga por familia+peso) y carga de fuentes (`set_default_font`,
`load_font_file`, `scan_system_fonts`, `set_default_family`,
`load_google_fonts`).

`TextRun` incorpora `font_family` desde la llegada de markdown: cualquier run
puede pedir la familia monoespaciada (código inline, kbd) sin cambiar la del
nodo. También incorpora `background` + `background_radius`: un fondo
rectangular por run (radio 0 = cuadrado) que usan las celdas de terminal y
cualquier resaltado rectangular; el `chip` existente sigue siendo el fondo
redondeado de menciones. El índice completo, id a id, está en
[Índice de componentes](../components/README.md).

## Animación — `include/bamboo/anim/`

| Cabecera | Contenido |
| --- | --- |
| `anim.hpp` | `Anim` (step/play/hold/motion/mix/snap, poll_assets, active) y `AnimStep`: lo que un componente consume durante el build. |
| `AnimClip.hpp` | `anim::Clip/Channel` y parse_clip: la forma en runtime de un clip JSON. |
| `Lift.hpp` | `lift(ui, element, opciones)`, LiftTrigger y LiftHandle. |
| `anim.hpp` | Además: `play_css` con `paint_only`, `set_event_callback` y reloj falso `set_clock`. |

## Devtools y JSON

| Cabecera | Contenido |
| --- | --- |
| `devtools/devtools.hpp` | open/close/toggle/attached/port, picker y selección, overlay de layout/overflow (`layout_overlay`/`set_layout_overlay`), publish. |
| `json/json.hpp` | El lector JSON mínimo compartido por manifiestos y clips (sin dependencias). |

`src/json/json.hpp` es la misma pieza en el lado de implementación:
el porter la comparte como único fichero común con el core.

## Módulos internos del motor retenido

No forman parte de la superficie pública, pero son la implementación del camino
por defecto: `src/core/retained.{hpp,cpp}` (clasificación de cambios, escena
retenida, layout incremental y reconciliación keyed), `src/core/bindings.{hpp,cpp}`
(`BindingEngine` y daño de bindings) y `src/render/paint_bounds.hpp` (límites
visuales compartidos para daño y hit-test). Ver
[Actualizaciones retenidas y bindings](../guides/retained-updates.md).

## Siguientes pasos

- [Referencia de Element](element-api.md) — cada mutador fluido.
- [Índice de componentes](../components/README.md) — cabecera por componente.
