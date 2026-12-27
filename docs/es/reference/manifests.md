---
title: "Referencia de manifiestos"
group: reference
order: 30
summary: "Cada campo de component.json y de un clip de animación: qué valida el build, qué lee el parser y qué pasa cuando algo está mal."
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

> 🌐 [Read in English](../../en/reference/manifests.md)

# Referencia de manifiestos

Hay dos manifiestos en BamboUI y ambos son datos, no código:
`components/<id>/data/component.json` (identidad y props de un
componente) y `animations/<scope>/<name>.json` (un clip). Esta página es
su esquema completo; el contrato de carpetas está en
[Crear un componente](../components/creating-a-component.md).

## component.json

| Campo | Tipo | Requerido | Qué valida / lee el sistema |
| --- | --- | --- | --- |
| `id` | string | Sí | Debe casar con el nombre de la carpeta y con el patrón minúscula_guion_bajo (letra inicial seguida de [a-z0-9_]). Sin id válido, parse_manifest devuelve vacío y CMake aborta la configuración con la ruta del fichero. |
| `name` | string | No | Nombre legible para logs. Default: el id. |
| `version` | string | No | Versión del manifiesto. Default: 0.0.0. Informativo para el registro. |
| `entry` | string | No | Sufijo del símbolo C del entry point. Debe coincidir con el id (el símbolo deriva de él). Default: el id. |
| `description` | string | No | Informativo. Es la frase que las páginas de componentes de esta doc reproducen. |
| `props` | objeto | Sí en la práctica | Esquema de props: clave → especificación (abajo). |
| `animations` | objeto | No | Mapa rol → id de clip (p. ej. state → switch/state/thumb). El registro lo expone por animation(id, rol). Nada se reproduce automáticamente al crear un componente. Componentes y hosts leen cualquier rol con `ui.components().animation(id, rol)` y lo reproducen explícitamente mediante `<bamboo/anim/Motion.hpp>` (`motion_hover`, `motion_press`, `motion_click`, `motion_loop`, `motion_enter`, `motion_manual`) o `ui.anim()` (`step`, `play`, `play_css`). Roles como `state`, `caret`, `caret_loop`, `menu_drop`, `hover_thumb`, `press_thumb`, `hover_dots`, `press_dot`, `press_capsule` y `btn_hover` los consume el propio componente con esa misma API. |

Cada entrada de `props`:

| Campo | Valores | Significado |
| --- | --- | --- |
| `type` | string, number, boolean | Tipo del valor en la bolsa `Props`. |
| `default` | del tipo declarado | Valor que el registro aplica cuando el llamante no pasa la clave. |
| `required` | boolean | Si falta y no hay default, el registro avisa al crear. |

Comportamientos verificados en el sistema:

- **Defaults + override**: el registro rellena los defaults del manifiesto y
  luego superpone las props del llamante (merge gana el llamante). El core
  nunca interpreta el significado de una clave.
- **Recarga en caliente**: con la ventana abierta, editar defaults o bindings
  de animación se aplica en el siguiente build sin recompilar (el vigilante
  de manifiestos conserva el último manifiesto bueno ante una edición rota o
  un id que ya no casa con su carpeta). Añadir o quitar un componente sí
  pide rebuild: la identidad no es dato.
- **Validación en CMake**: carpeta sin alguna de data/api/syntax/logic/ui,
  id distinto del nombre de carpeta o formato inválido abortan la
  configuración señalando el componente.

Los componentes editables (`input`, `multilineinput`, `code_editor`,
`terminal`) declaran además el prop booleano `ime_enabled` (default `true`),
leído en su `api/ui` y aplicado con `Element::ime_enabled()`; apagarlo deja el
campo sin cliente IME sin cambiar el teclado normal. Es el único dato de
manifiesto relacionado con IME; la configuración del servicio (backend,
timeouts, preedit) vive en `ImeConfig` (JSON/env, ver
[Entrada IME](../guides/input-ime.md)), no en `component.json`.

## Clips de animación

| Campo | Tipo | Significado |
| --- | --- | --- |
| `schema` | number | Versión del formato del clip: `1` (clips `keys`/`channels`, forma histórica) o `2` (forma CSS: `keyframes` + `animation`). Requerido: sin schema la configuración falla señalando la ruta; un valor distinto de 1 o 2 también. |
| `id` | string | scope/role/name (p. ej. switch/state/thumb). Requerido y único en todo el árbol de clips: un id duplicado aborta la configuración. |
| `scope` | string | Dueño del clip: global o el id del componente. Debe coincidir con el prefijo del id. |
| `target` | string | Quién puede reproducirlo: asterisco para cualquiera, o el id de un solo componente. |
| `role` | string | state, feedback, enter, exit, transition o loop (vocabulario del sistema). |
| `trigger` | string | Opcional en el parser; presente en los 116 clips del árbol (79 v1 + 37 CSS v2). Vocabulario cerrado: `hover`, `press`, `click`, `toggle`, `loop`, `enter`, `exit`, `state`, `manual`. Un valor desconocido lo rechaza el parser y CMake. |
| `description` | string | Obligatorio en los clips del árbol (lo valida CMake). La galería y el catálogo lo leen como texto visible. |
| `inspiration` | string | Opcional, recomendado: etiqueta de la fuente y enlace separados por ` — `. Lo muestran la galería y el catálogo. |
| `tick_rate` | number | Frames por segundo en la tabla almacenada (los clips del árbol usan 120, o 60 en loops). |
| `duration_ms` | number | Duración explícita opcional. Positiva: reescala la línea temporal conservando forma y easings, también en clips densos. |
| `loop` | boolean | Capacidad de repetir. Nunca repite solo: quien reproduce debe pedirlo también. Los clips con `trigger: loop` la declaran. |
| `paint_hz` | number | Opcional, default 0. Cadencia de muestreo (Hz) para clips paint-only en loop (`Element::motion`); 0 = cada frame, p. ej. 30 para fondos. Debe ser >= 0. |
| `direct` | boolean | Opcional, default `false`. `false` = modo progreso (`t` multiplica `offset_x/offset_y/scale` y `opacity` se muestrea sobre `t`); `true` = canales absolutos sobre la fase, para entradas, salidas, loops y pulsos de click. |
| `channels` | objeto | Forma densa horneada: canal → { frames: [...] } uniformemente espaciados y ya eased. |
| `keys` | array | Forma autoral dispersa v1: at (ms) → values por canal, con ease opcional por key. Se hornea a frames al cargar. |
| `keyframes` | objeto | Solo schema 2. Claves selector CSS (`from`, `to`, `50%`, o lista `0%, 100%`) → objeto de declaraciones por propiedad CSS como string o número; admite `animation-timing-function` por keyframe. Propiedades: pintura (`transform` 2D/3D, `opacity`, `background-color`/`background`, `background-image` con gradientes, `color`, `border-color`, `border-radius`, `box-shadow`, `filter`, `backdrop-filter`, `clip-path`), layout (`width`, `height`, `min/max-*`, `padding`/lados, `margin`/lados, `inset`/`top/right/bottom/left`, `gap`/`row-gap`/`column-gap`, `flex-basis`, `flex-grow`, `flex-shrink`, `font-size`, `border-width`) y canales legacy. `width/height/min/max` aceptan `"auto"`. Shorthands `padding/margin/inset/gap` se expanden. Debe ser un objeto no vacío; una propiedad desconocida o un valor inválido hacen fallar el parseo con la ruta del keyframe. |
| `animation` | objeto o string | Solo schema 2. Objeto con `duration_ms`/`duration`, `delay_ms`/`delay`, `timing_function`/`easing`, `iteration_count` (número o `"infinite"`), `direction` (`normal\|reverse\|alternate\|alternate-reverse`), `fill_mode`/`fill` (`none\|forwards\|backwards\|both`), `play_state` (`running\|paused`), `composition` (`replace\|add\|accumulate`), `timeline`/`animation_timeline` (`"scroll(nearest block)"`, `"view()"` o `{"type":"scroll","scroller":"nearest","axis":"block"}`), `range`/`animation_range` (`"entry 0% exit 100%"` o porcentajes) e `interpolate_size` (bool, `allow-keywords` para `auto` en width/height), o string shorthand CSS en cualquier orden (`"600ms ease-in 100ms 2 alternate both"`). Defaults CSS: duración 0, delay 0, `ease`, 1 iteración, `normal`, `none`, `running`, `replace`, timeline time, rango 0..1. |

Easings conocidos (único vocabulario cerrado en código, junto a los canales):
`linear`; `in_quad`, `out_quad`, `in_out_quad`; `in_cubic`, `out_cubic`,
`in_out_cubic`; `in_quart`, `out_quart`, `in_out_quart`; `in_quint`,
`out_quint`, `in_out_quint`; `in_sine`, `out_sine`, `in_out_sine`;
`in_expo`, `out_expo`, `in_out_expo`; `in_circ`, `out_circ`,
`in_out_circ`; `in_back`, `out_back`, `in_out_back`; `in_elastic`,
`out_elastic`, `in_out_elastic`; `in_bounce`, `out_bounce`,
`in_out_bounce`; `spring_soft` y `spring_snappy` (oscilador amortiguado
normalizado, con overshoot, horneado a la densidad de `tick_rate`). Cualquier
nombre desconocido cae a la identidad. El canal `t` es la curva que todo
componente consume como progreso. Canales de paint que entiende el core:
`offset_x`, `offset_y`, `scale`, `opacity` y `t`; los clips de estado
pueden añadir canales propios que lee su componente (p. ej. `scale` en
`checkbox/state/check`).

Sin `duration_ms`, la duración de un clip denso se deriva como
(frames menos 1) dividido por tick_rate, y la de uno de keys es la última key.
En schema 2 la duración sale de `animation`; `timing_function`/`easing`
acepta keywords CSS (`linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out`,
`step-start`, `step-end`), `cubic-bezier(x1,y1,x2,y2)`,
`steps(n, jump-start|jump-end|jump-none|jump-both)`, `linear()` con paradas,
además de los easings v1 y `spring_soft`/`spring_snappy`. `loop` en un clip
v2 toma el campo superior o, si falta, `true` cuando `iteration_count` es
`infinite` o el trigger es `loop`. La paridad completa y los límites están en
[Animaciones y transiciones CSS](../guides/css-animations.md).

## Manifiestos GPU data-driven

`cmake/BambooShaders.cmake` valida y embebe estos formatos al configurar (rutas y errores claros); `ShaderSurfaceLibrary`, `PostEffectLibrary`, `SceneLibrary` y `CanvasPresetLibrary` los parsean en runtime con las mismas reglas y recargan cambios de disco vía `poll_assets()`.

### Shader surface — `shaders/surfaces/<id>.json` + `<id>.wgsl`

| Campo | Tipo | Requerido | Validación / uso |
| --- | --- | --- | --- |
| `id` | string | Sí | Igual al nombre del fichero, `[a-z][a-z0-9_]*`, único. |
| `schema` | number | Sí | `1`. |
| `name`, `description`, `attribution`, `license` | string | Sí | No vacíos (atribución y licencia obligatorias). |
| `shader` | string | No | Fichero WGSL hermano (default `<id>.wgsl`). |
| `entry` | object | Sí | `{"vertex":"vs_main","fragment":"fs_main"}`; ambas funciones deben existir en el WGSL. |
| `resolution_scale` | number | No | `[0.125, 4]` (default 1). |
| `alpha_mode` | string | No | `straight` (default) o `premultiplied`; los shaders React Bits emiten RGB premultiplicado y el compositor no lo multiplica dos veces. |
| `pointer` | object | No | `{interactive: bool, mode?: "ease"|"spring", ease?: s, enter_ease?: s, leave_ease?: s, stiffness?: number, damping?: number, substeps?: int}`. `ease`/`enter_ease`/`leave_ease` >= 0; en modo `spring` `stiffness > 0`, `damping >= 0`, `substeps` entero 1..16 (default 4). Activa el repintado por puntero y el estado genérico `pointer_smooth`/`pointer_vel`. |
| `time` | object | No | `{speed?: [0,16], offset?: number, intro_ms?: [0,600000]}`. Reloj local desde el montaje; `u.time = clock * time.speed * time_speed + offset + time_offset`, `timing.z` es el progreso de intro. |
| `state` | object | No | `{textures: [ {name, format?: "rgba16float"|"rgba8", filter?: "nearest"|"linear", wrap?: "clamp"|"repeat"|"mirror", width?/height? (1..2048) XOR width_scale?/height_scale? ((0,4]), init?: "zero"|"one"} ]}`; 1..4 texturas únicas. |
| `passes` | array | No | Máximo 8; exige `state`. Cada pase `{id único, target (textura declarada), blend?: "none"|"alpha"|"premultiplied"|"additive", clear?: bool, entry: {vertex?, fragment}}`; el WGSL debe definir las funciones de entrada. Se ejecutan antes del pase final (`entry`). |
| `paint_hz` | number | No | `>= 0` (default 0 = estático; >0 cadencia de frames). |
| `uniforms` | object | Sí | Clave → `{type: number\|color, default, min?, max?, slot 0..15, component 0..3}`; sin solapes slot/componente; colores hex con component 0; `min<=max`. Los números se clampan a `[min,max]`; los colores aceptan hex o token de tema al sobreescribir. El bloque WGSL estándar (`@group(0) @binding(0)`, 448 bytes/112 floats; prefijo retrocompatible de 368/92) tiene `resolution/rect_size/time/scale/pointer/colors[4]/params[16]/pointer_smooth` más `pointer_vel`, `event`, `event_state`, `drag` y `timing`. `surface_tex`/`surface_sampler` están en bindings 1/2 y las texturas de estado en `3..3+N-1` en el orden de `state.textures`. Ver [Shader Surfaces](../guides/shader-surfaces.md). |

### Post effect — `shaders/effects/<id>/effect.json` + pases WGSL

Mismos campos comunes (`id` = carpeta, `schema=1`, `name/description/attribution/license`, `resolution_scale`), más:

| Campo | Tipo | Validación / uso |
| --- | --- | --- |
| `passes` | array | No vacío, máximo 12; cada elemento `{shader, vertex?, fragment?}` con el `.wgsl` hermano existente y las funciones `fn <entry>(` presentes. |
| `uniforms` | object | Igual que shader surfaces (slots 0..7 en post effects, componentes 0..3, sin solapes, defaults obligatorios). |

Cada pase recibe `EffectUniforms` (160 bytes: resolution, texel_size, time, scale, pads, params[8]) y bindings 1 `src_tex`, 2 sampler, 3 `input_tex`; el ejecutor ping-pong está en `src/render/effects/custom_effect.cpp`. Los parámetros de override se pasan a `effects::make_post_effect`/`effects::post_process` o por el componente `effects` (`kind: "custom"`, `custom_effect`, `custom_params` JSON).

### Scene — `scenes/<id>.json`

| Campo | Tipo | Validación / uso |
| --- | --- | --- |
| `id` | string | Igual al nombre del fichero, único. |
| `schema` | number | `1`. |
| `name`, `description` | string | Obligatorios no vacíos. |
| `resolution_scale`, `paint_hz` | number | Opcionales; `[0.125,4]` y `>=0`. |
| `background`, `ambient {color,intensity}` | hex/objeto | Colores hex `#rgb/#rrggbb/#rrggbbaa`. |
| `camera` | object | `projection` `perspective\|ortho`, `fov`, `ortho_height`, `position/target/up` (3 números), `near`, `far`. |
| `lights` | array | `type` `directional\|point`, `direction`/`position`, `color`, `intensity`, `range`; máximo 8 se usan en shader. |
| `objects` | array no vacío | `mesh` en `quad\|cube\|plane\|sphere\|grid`, `name?`, `position/rotation/spin/scale` (3 números), `params[4]`, `material {kind unlit\|lit\|custom, color, metallic, roughness, emissive, fragment_wgsl?}` (custom exige `fn fs_main(`), `instances?` array de `{position,rotation,scale}`. |

### Canvas preset — `canvas/<id>.json`

| Campo | Tipo | Validación / uso |
| --- | --- | --- |
| `id`, `schema`, `name`, `description` | string/number | Igual que los anteriores (`schema=1`). |
| `width`, `height`, `radius`, `paint_hz` | number | Tamaño/radio/cadencia del preset; `paint_hz` >= 0. |
| `commands` | array no vacío | Cada comando `{op, ...}`: `fill_rect`, `round_rect`, `stroke_rect`, `fill_circle`, `circle`, `fill_ellipse`, `ellipse`, `line`, `polygon`, `polyline`, `text`; opcionales `clip:[x,y,w,h]`, `alpha`, `fill`/`stroke` (color string o gradiente `{kind:"linear",from:[x,y],to:[x,y],stops:[{offset,color}]}` / `{kind:"radial",cx,cy,radius,stops}`), `line_width`, `radius`, `closed`, `size`, `bold`, `align` (`left\|center\|right`). Un `op` desconocido falla con error. |

### Atribución en componentes

Los manifiestos `components/<id>/data/component.json` pueden incluir los campos informativos `attribution`, `license` y `source` (usados por los componentes portados de React Bits: MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz). El parser central ignora claves desconocidas; las pruebas y la documentación verifican que esos campos existen en los cinco componentes portados.

## Identidad de app — `app.bamboo.json`

Cada aplicación declara su identidad en `assets/app.bamboo.json` (ruta
configurable en CMake con `bamboo_app_metadata(... MANIFEST ...)`). Es la
fuente única para `.desktop`, iconos, metainfo, `.ico`, `.icns`, `.rc`,
`Info.plist` e identidad embebida. El parser C++ (`AppManifest.hpp`) y la
validación de CMake rechazan claves desconocidas y errores de tipo; la guía
completa está en [Identidad de app e icono de ventana](../guides/app-icon-identity.md).

| Campo | Tipo | Requerido | Validación / uso |
| --- | --- | --- | --- |
| `id` | string | Sí | Reverse-DNS sin `.desktop`; deriva `app_id`, `<id>.desktop`, `Icon=`, `WM_CLASS`, `StartupWMClass` y AppUserModelID. |
| `name` | string | Sí | Nombre visible (`Name=`). |
| `comment` | string | Sí | `Comment=` y `summary` AppStream. |
| `generic_name` | string | No | `GenericName=` del `.desktop`. |
| `categories` | array | No | Categorías freedesktop `[A-Za-z0-9-]+`. |
| `mime_types` | array | No | Tipos `type/subtype` únicos (`MimeType=` y `<mediatype>`). |
| `keywords` | array | No | Palabras sin `;` (`Keywords=` y `<keyword>`). |
| `exec`, `exec_args` | string, array | No | Comando de `Exec=` (default `name`; override `EXEC` en CMake) y argumentos con códigos `%F`/`%U`; `%` literal se escapa `%%`. |
| `actions` | array de objeto | No | `{id, name, args}` únicos; genera `Actions=` y grupos `[Desktop Action <id>]`. |
| `startup_notify`, `terminal`, `install_user_desktop` | bool | No | Defaults nombrados `false`. |
| `version`, `license`, `homepage`, `developer_name` | string | No | Metadatos para AppStream, `Info.plist`, `.rc` y metainfo. |
| `wm_class` | string | No | Override desaconsejado; default último segmento del `id`. |
| `icon` | objeto | Sí | `master` PNG relativo cuadrado de lado potencia de dos; `svg`/`symbolic` SVG opcionales; `sizes` (default `16,24,32,48,64,128,256`); `name` override opcional. |

## Siguientes pasos

- [Crear un componente](../components/creating-a-component.md) — el contrato de carpeta.
- [Animaciones](../guides/animations.md) — cómo se reproducen.
- [Catálogo de animaciones](../guides/animations-catalog.md) — los 116 clips del árbol con enlaces e inspiración.
- [Animaciones y transiciones CSS](../guides/css-animations.md) — schema 2, timing functions, composición, transiciones y convertidor.
- [Animaciones de layout, auto y FLIP](../guides/css-layout-animations.md) — canales de layout, `auto` y transiciones de layout paint-only.
- [Transiciones generales, eventos y timelines de scroll](../guides/css-timelines-events.md) — runtime general, callbacks y `scroll()/view()`.
- [Efectos de renderer CSS](../guides/css-render-effects.md) — transform 3D, filtros, clip-path y gradientes.


### Shader instanciado con AA analítico — `shaders/instanced_shapes.wgsl`

Shader embebido por `cmake/BambooShaders.cmake` (`assets::builtin_instanced_shapes_wgsl()`) para `bamboo::gpu::InstancedShapes` y el batch AA del renderer (`m_aa_instances`). El layout de instancia (`AaGpuInstance`, 240 bytes = 60 floats) y el contrato de cobertura están en `include/bamboo/gpu/InstancedShapes.hpp`; bindings: `0` uniform de resolución (16 bytes), `1` storage read `array<AaInstance>`. Ver [Instancing con AA analítico](../guides/instanced-aa.md).
