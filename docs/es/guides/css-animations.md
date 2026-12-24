---
title: "Animaciones y transiciones CSS"
group: guides
order: 101
summary: "Paridad con CSS Animations Level 1 y CSS Transitions Level 1 sobre el runtime de datos de BamboUI: timing functions, esquema v2, composición, transiciones, convertidor CSS a JSON y límites del renderer."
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

> 🌐 [Read in English](../../en/guides/css-animations.md)

# Animaciones y transiciones CSS

BamboUI reproduce el modelo de CSS Animations Level 1 y CSS Transitions Level 1
como **datos**: un clip schema 2 es un JSON con keyframes CSS y una especificación
de timing, y el runtime no conoce ningún clip por nombre. Los 79 clips v1
(`keys`/`channels`) siguen cargando y reproduciéndose igual; los clips v2
conviven con ellos en la misma librería y los mismos roles de manifiesto.

| Módulo | Archivos | Responsabilidad |
| --- | --- | --- |
| Timing functions | `include/bamboo/anim/Timing.hpp`, `src/anim/timing.cpp` | Keywords CSS, `cubic-bezier()`, `steps()`, `linear()` con paradas, easings legacy v1 y muelles; evaluar y validar. |
| Propiedades animables | `include/bamboo/anim/CssProperties.hpp`, `src/anim/css_properties.cpp` | Registro nombre → tipo → campo de `Style`; parser de colores, longitudes, `transform`, sombras y blur; interpolación y composición por valor. |
| Modelo CSS / v2 | `include/bamboo/anim/CssAnimation.hpp`, `src/anim/css_animation.cpp` | `Keyframe`, `AnimationSpec`, `CssAnimationData` y parser del shorthand `animation`. |
| Efecto y timeline | `include/bamboo/anim/CssEffect.hpp`, `src/anim/css_effect.cpp` | Fase local (delay, duración activa, iteraciones, direction, fill, play-state), muestreo de keyframes y composición de múltiples capas por nodo. |
| Transiciones | `include/bamboo/anim/CssTransitions.hpp`, `src/anim/css_transitions.cpp`, `include/bamboo/anim/CssTransitionRuntime.hpp`, `src/anim/css_transition_runtime.cpp` | Parseo de `transition` y longhands; mezcla por propiedad `from` → `to` y runtime general por clave de nodo (hover y cambios de estilo entre frames). |
| Layout animable | `include/bamboo/anim/CssLayout.hpp`, `src/anim/css_layout.cpp` | Canales de layout, captura base `CssBaseLayout`, resolución de `auto` con intrínseco y muestreo separado del paint-only. |
| FLIP | `include/bamboo/anim/Flip.hpp`, `src/anim/flip.cpp` | Captura de rects, diferencias y transform paint-only sin layout por frame (`Element::layout_transition`). |
| Timeline de scroll | `include/bamboo/anim/CssTimeline.hpp`, `src/anim/css_timeline.cpp` | Parseo `scroll()`/`view()`/`animation-range` y resolución del progreso desde `Frame`. |
| Eventos | `include/bamboo/anim/CssEvents.hpp`, `src/anim/css_events.cpp` | `animationstart/iteration/end/cancel` y `transitionrun/end/cancel` con timestamps y reloj falso. |
| Renderer CSS | `include/bamboo/ui/transform.hpp`, `filter.hpp`, `clip_path.hpp`, `shaders/rect.wgsl`, `shaders/filter.wgsl` | Transform 2D/3D proyectado, cadenas de filtros, clip-path SDF, gradientes animables. |
| Convertidor CSS | `include/bamboo/anim/CssParser.hpp`, `src/anim/css_parser.cpp`, `tools/anim_css2json.cpp` | Parser de CSS real (`@keyframes` + regla con `animation`) a JSON v2, con avisos de propiedades no soportadas. |
| Runtime | `include/bamboo/anim/AnimClip.hpp`, `src/anim/clip.cpp`, `include/bamboo/anim/anim.hpp`, `src/anim/anim.cpp` | `schema: 2` en `parse_clip`, `Clip::css`, `Anim::play_css`, players CSS paint-only con reloj/override/wake. |
| Pintura | `src/core/app.cpp` (`advance_motion`), `include/bamboo/ui/style.hpp`, `src/render/renderer.cpp` | Separa canales paint-only y layout; aplica layout antes del relayout incremental y pinta transform 2D/3D, filtros, clip-path y gradientes. Ver [Efectos de renderer CSS](css-render-effects.md). |

## Tabla de paridad CSS

| Característica CSS | Estado | Detalle |
| --- | --- | --- |
| `@keyframes` con `from`/`to` y porcentajes | Soportado completo | Múltiples selectores por bloque (`0%, 100%`) se expanden a keyframes; offsets duplicados se fusionan con la última declaración. |
| `animation-timing-function` por keyframe | Soportado completo | Aplica del keyframe al siguiente; el timing de la animación es el valor por defecto. |
| `animation-duration`, `animation-delay` | Soportado completo | Números en ms o tiempos CSS (`600ms`, `0.6s`); el delay puede ser negativo (se evalúa como tiempo activo desplazado). |
| `animation-timing-function` (keywords) | Soportado completo | `linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out`, `step-start`, `step-end`. |
| `cubic-bezier(x1, y1, x2, y2)` | Soportado completo | Valida `x1,x2 ∈ [0,1]`; y puede salirse; Newton-Raphson con bisección de respaldo. |
| `steps(n, jump-start\|jump-end\|jump-none\|jump-both)` | Soportado completo | Valida `n > 0` y `n ≥ 2` para `jump-none`; alias `start`/`end`. |
| `linear()` con paradas | Soportado completo | `linear(0, 0.25 75%, 1)`; entradas omitidas distribuidas uniformemente; entradas no decrecientes. |
| Easings v1 y muelles | Soportado completo (extra) | `in_*`, `out_*`, `in_out_*`, `spring_soft`, `spring_snappy` siguen disponibles en v1 y se aceptan en timing de v2. |
| `animation-iteration-count` | Soportado completo | Número (incluye fraccionarios) o `infinite`. |
| `animation-direction` | Soportado completo | `normal`, `reverse`, `alternate`, `alternate-reverse`. |
| `animation-fill-mode` | Soportado completo | `none`, `forwards`, `backwards`, `both`. |
| `animation-play-state` | Parcial | `running`/`paused` se parsean; `paused` congela el tiempo local en `start_ms` (0 por defecto). No hay API de pausa/reanudación dinámica separada del timing override. |
| `animation-timeline: scroll()/view()` y `animation-range` | Soportado (rangos básicos) | Progreso derivado de `scroll_offset/scroll_max` y de la visibilidad del rect en el viewport; rangos porcentuales y nombrados aproximados a fracciones. Ver [Transiciones generales, eventos y timelines de scroll](css-timelines-events.md). |
| Eventos `animationstart/iteration/end/cancel`, `transitionrun/end/cancel` | Soportado | Callbacks `Anim::set_event_callback` y `Element::on_animation_event` con `timestamp_ms`, `elapsed_ms` e `iteration`; deterministas con reloj falso. |
| `animation-composition` | Parcial | `replace`, `add` y `accumulate` por propiedad. `accumulate` usa la forma canónica descompuesta del transform (no fusiona funciones homónimas por índice); en escalares/colores/radios/sombras coincide con `add`. |
| Múltiples animaciones por nodo | Soportado completo | Lista ordenada de capas (`apply_css_layers`); cada capa compone sobre el valor subyacente actualizado por las anteriores. En nodos, los slots `motion_key`, `motion_alt_key`, `motion_press_key`, `motion_click_key` se aplican en ese orden. |
| `transform`: `translate()`, `translateX/Y/Z()`, `translate3d()` | Soportado completo | Acepta px y %, y z en 3D; la % se resuelve contra la caja propia al pintar. La proyección 3D usa matrices 4×4 (`include/bamboo/ui/transform.hpp`). |
| `transform`: `scale()`, `scaleX/Y()` | Soportado completo | `anim_scale` base por `anim_scale_x`/`anim_scale_y`; escalado alrededor del centro (origen CSS 50% 50%). |
| `transform`: `rotate()` | Soportado completo | Se interpola y pinta como quad proyectado en rects, glifos e imágenes (coordenadas locales por fragment shader). Aproximaciones de texto/planos en [Efectos de renderer CSS](css-render-effects.md). |
| `transform`: `skew()`, `skewX/Y()` | Soportado completo | Se pinta con la misma matriz 2D/3D que `rotate`. |
| `transform`: `matrix()`, `matrix3d()` | Soportado completo | `matrix()` se descompone y pinta; `matrix3d()` guarda la matriz 4×4 exacta en `Style::transform_matrix` y se proyecta. |
| `opacity` | Soportado completo | Interpolación lineal; se limita a `[0,1]` al escribir el estilo. |
| `background-color`, `color`, `border-color` | Soportado completo | Hex 3/4/6/8, `rgb()`/`rgba()` (coma o sintaxis moderna con `/`), nombres básicos (`transparent`, `black`, `white`, `red`, `green`, `blue`, `gray/grey`, `yellow`, `orange`, `purple`, `cyan`, `magenta`). Mezcla lineal por canal RGBA como el mixer existente de `Style`. |
| `border-radius` | Soportado completo | 1 a 4 esquinas en px; porcentajes se aproximan como px (el convertidor avisa). |
| `box-shadow` | Soportado completo | Hasta 4 capas (límite `kMaxShadowLayers`), offset/blur/spread/color; `inset` no se soporta (capa descartada con aviso). |
| `backdrop-filter: blur()` | Soportado completo | Se mapea a `Style::effect` (`EffectKind::Blur` + `blur`), el pase de backdrop real del renderer. |
| `filter`, `backdrop-filter` (cadenas) | Soportado completo (pintura aproximada en blur/drop-shadow) | `blur`, `brightness`, `contrast`, `saturate`, `grayscale`, `sepia`, `hue-rotate`, `invert`, `opacity`, `drop-shadow`; hasta 7 funciones, interpolables. `filter` actúa sobre el contenido del nodo y `backdrop-filter` sobre lo pintado detrás mediante un pase de captura modular. Límites de aproximación en [Efectos de renderer CSS](css-render-effects.md). |
| `width`, `height`, `min/max-*`, `inset`/`top/right/bottom/left`, `margin`, `padding`, `gap`/`row-gap`/`column-gap`, `flex-basis/grow/shrink`, `font-size`, `border-width` | Soportado | Canales de layout con relayout incremental por subárbol al inicio del frame; `auto` en width/height/min/max vía `interpolate_size`. Ver [Animaciones de layout, auto y FLIP](css-layout-animations.md). |
| `clip-path`, `background-image` (gradientes) | Soportado (parcial honesto) | `inset`, `circle`, `ellipse`, `polygon` (hasta 6 puntos en shader) y `path` aplanado; `linear-gradient` y `radial-gradient` básicos con paradas/ángulo/colores animables. `mask` no se soporta. Límites en [Efectos de renderer CSS](css-render-effects.md). |
| Propiedades individuales `translate`, `rotate`, `scale` | No soportado | Usar la función dentro de `transform`; el canal legacy `scale` numérico sigue existiendo para clips v1/v2. |
| 3D (`perspective`, `rotateX/Y/Z`, `translateZ`, `scale3d`, `matrix3d`) y `perspective` del padre | Soportado (proyección 2D) | Matriz 4×4 por nodo, origen central 50 % 50 %, proyección de esquinas con `w` homogénea; sin intersección real de planos ni `preserve-3d`. |
| Transiciones CSS (shorthand, longhands, listas) | Soportado completo | `parse_transition_css`, `blend_transition_style` y `CssTransitionRuntime`: cambios de cualquier propiedad animable entre frames (hover mantiene su camino), por-property delay/timing, interrupción desde el valor actual y eventos `transitionrun/end/cancel`. |

## Esquema v2 (JSON tipo CSS)

Un clip v2 usa `"schema": 2`, un objeto `keyframes` con selectores CSS como
claves y un objeto o string shorthand `animation`. Los metadatos (`id`,
`scope`, `target`, `role`, `trigger`, `description`, `inspiration`,
`paint_hz`, `loop`) son los mismos que en v1 y se validan igual en
`cmake/BambooAnims.cmake` y en `parse_clip`.

```json
{
  "schema": 2,
  "id": "global/css/fade_in_up",
  "scope": "global",
  "target": "*",
  "role": "css",
  "trigger": "enter",
  "description": "Entrada CSS con cubic-bezier personalizada, retardo y fill both.",
  "inspiration": "MDN CSS animations — https://developer.mozilla.org/docs/Web/CSS/CSS_animations",
  "keyframes": {
    "from": { "opacity": 0, "transform": "translateY(18px) scale(0.98)" },
    "60%": { "opacity": 1, "transform": "translateY(-3px) scale(1.005)" },
    "to": { "opacity": 1, "transform": "translateY(0px) scale(1)" }
  },
  "animation": {
    "duration_ms": 560,
    "delay_ms": 80,
    "timing_function": "cubic-bezier(0.22, 1, 0.36, 1)",
    "iteration_count": 1,
    "direction": "normal",
    "fill_mode": "both",
    "play_state": "running",
    "composition": "replace"
  }
}
```

Valores por defecto según CSS Animations Level 1: duración `0`, delay `0`,
timing `ease`, `iteration_count` `1`, direction `normal`, fill `none`,
play-state `running`, composition `replace`. Si `animation` es un string, se
parsea como shorthand CSS en cualquier orden:
`"600ms cubic-bezier(0.2, 0.8, 0.2, 1) 120ms 2 alternate both paused add"`.
Un keyframe admite además `"animation-timing-function"` como declaración.

Defaults y alias aceptados en `animation` objeto: `duration_ms`/`duration`
(número ms o tiempo CSS), `delay_ms`/`delay`, `timing_function`/`easing`,
`iteration_count` (número o `"infinite"`), `direction`, `fill_mode`/`fill`,
`play_state`, `composition`. `loop` se toma del campo superior si existe; si
no, un clip infinito o con `trigger: "loop"` es loopable. Las propiedades de
keyframe usan los nombres CSS del registro (`transform`, `opacity`,
`background-color`, `color`, `border-color`, `border-radius`, `box-shadow`,
`filter`, `backdrop-filter`) y también los canales legacy (`offset_x`,
`offset_y`, `scale`, `opacity`); una propiedad desconocida hace fallar el
parseo con un mensaje claro.

## Timing functions

`parse_timing_function()` acepta keywords CSS, notación funcional y los nombres
legacy v1; `TimingFunction::valid()` rechaza `cubic-bezier` con `x1/x2`
fuera de `[0,1]`, `steps` sin entero positivo y `linear()` con entradas
decrecientes o fuera de `[0,1]`. La evaluación de `cubic-bezier` resuelve
`x(t) = u` con Newton (8 iteraciones) y bisección de respaldo (60
iteraciones), y `steps` implementa las cuatro posiciones de CSS Easing
Functions Level 1. El timing de cada keyframe se aplica al tramo que empieza en
ese keyframe, como en CSS; el timing del efecto es el de los tramos sin
override.

## Propiedades y cómo llegan a Style

| Propiedad CSS | Campo de `Style` | Nota de pintura |
| --- | --- | --- |
| `transform` | `anim_offset_x/y`, `anim_translate_pct_x/y`, `anim_scale`, `anim_scale_x/y`, `anim_rotate_deg`, `anim_skew_x/y_deg` | Translate y scale se pintan; rotate/skew son estado. |
| `opacity` | `opacity` | Limitada a `[0,1]` al escribir. |
| `background-color` | `bg` | Reemplaza el fondo plano; los gradientes no se animan. |
| `color` | `text_color` | Color de texto del propio nodo. |
| `border-color` | `border_color` | Borde plano; `border_gradient` no se anima. |
| `border-radius` | `radius` (`Radius4`) | Cuatro esquinas. |
| `box-shadow` | `shadows` (`ShadowStack`) | Hasta 4 capas. |
| `filter` / `backdrop-filter` | `effect` (`EffectKind::Blur`, `blur`) | Pase de backdrop. |

El renderer aplica `anim_translate_pct_x/y` contra el tamaño de la caja del nodo
y escala la caja alrededor de su centro con `anim_scale * anim_scale_x/y`;
el desplazamiento se propaga a los hijos igual que `anim_offset`. La captura
base (`CssBasePaint` en `include/bamboo/core/frame.hpp`) restaura los campos pintables antes
de cada muestra, de modo que `fill: none`, la composición y los clips que
terminan vuelven exactamente al estilo construido.

## Composición

Cada capa produce valores de nivel *replace*; `apply_css_layers` los compone en
orden contra el mapa subyacente:

- `replace`: el valor animado sustituye al subyacente.
- `add`: números se suman (`opacity` se limita a `[0,1]`); colores suman
  canales RGBA y se limitan; radios suman por esquina con mínimo 0; sombras
  suman capas; blur suma; transform suma traslación, multiplica escala y suma
  rotación/skew en forma canónica.
- `accumulate`: misma regla canónica que `add` para transform; para el resto
  de propiedades coincide con `add`.

`sample_css_keyframes()` usa el valor subyacente para los keyframes implícitos
0%/100% cuando una propiedad no está declarada en los extremos.

## Transiciones

```cpp
#include <bamboo/anim/CssTransitions.hpp>

// Parseo de shorthand o longhands (listas separadas por comas con ciclado CSS):
auto list = anim::parse_transition_css(
    "transition-property: opacity, transform;"
    "transition-duration: 200ms, 300ms;"
    "transition-timing-function: ease, cubic-bezier(0.2, 0, 0, 1);"
    "transition-delay: 0ms, 50ms;");

// Mezcla determinista por propiedad a un tiempo dado:
bool done = false;
Style current = anim::blend_transition_style(from, to, *list, 150.0, &done);
```

En un nodo se activa de forma opt-in y data-driven con
`Element::transition("opacity 200ms ease, transform 300ms cubic-bezier(...) 50ms")`
sobre un nodo que ya tenga `hover_style` (por ejemplo el estilo de hover de un
componente). Al entrar o salir del hover, `advance_hover` calcula la mezcla por
propiedad con el mismo motor de timing y la pinta sin rebuild; interrumpir la
transición parte del estilo mezclado actual. Sin `transition()` el hover sigue
haciendo snap instantáneo por defecto y `hover_transition(clip)` conserva su
comportamiento anterior. Las propiedades sin especificación saltan al valor
destino como en CSS.

## Convertidor CSS → JSON

```cpp
#include <bamboo/anim/CssParser.hpp>

anim::CssParseOptions options;
options.id = "global/css/fade_in_up";
options.trigger = "enter";
auto result = anim::css_to_clip_json(css_text, options);
// result.ok, result.json (schema 2), result.warnings, result.error
```

El parser acepta comentarios CSS, uno o más bloques `@keyframes` con
selectores `from`/`to`/porcentajes y listas separadas por comas, un shorthand
`animation` o longhands (`animation-name`, `-duration`, `-delay`,
`-timing-function`, `-iteration-count`, `-direction`, `-fill-mode`,
`-play-state`, `-composition`). Las propiedades no soportadas se omiten y se
reportan en `warnings` con el nombre de la propiedad; las funciones de
transform o filtros desconocidos también generan aviso. El resultado se puede
pasar directamente a `parse_clip()`.

CLI de ejemplo (`bamboo_anim_css2json`):

```bash
./build/bamboo_anim_css2json --id global/css/fade_in_up --trigger enter input.css > clip.json
./build/bamboo_anim_css2json --animation "pulse 1.4s ease-in-out infinite alternate" input.css
```

## Runtime: play_css y nodos

```cpp
AnimStep step = ui.anim().play_css("button", "css", "global/css/fade_in_up");
ui.anim().play_css("button", "css", "global/css/pulse_soft",
                   /*start_ms=*/200.0, &timing_override, /*loop=*/true);
```

`play_css(component, role, clip_id, start_ms, timing_override, loop, paint_only)`
crea un player CSS con reloj real o falso (`set_clock`), seek inicial y override
opcional de `AnimationSpec` (duración, delay, timing, dirección, fill, etc.).
El `AnimStep` devuelto expone `css_local_ms()`, `css_apply()`, `css_active()`,
`css_loop()` y `css_spec()`; al adjuntarlo con `Element::motion(step)` (o los
helpers de `Motion.hpp`), `advance_motion` en `src/core/app.cpp` muestrea la
capa CSS cada frame y la pinta sin layout. Con `paint_only = true` (por
defecto) el host despierta por `next_wake()`/`tick()` respetando `paint_hz`;
con `paint_only = false` `active()` informa mientras la animación está activa.
Los clips v2 enlazados por manifiesto usan los mismos roles canónicos que v1:
`hover`, `press`, `click`, `toggle`, `loop`, `enter`. En un nodo, los slots de
motion se combinan como capas en orden; el estado `paused` congela el tiempo
local en `start_ms` (0 si no se pasa seek).

## Rendimiento y visibilidad

Las animaciones paint-only no se muestrean cuando su nodo queda fuera del
viewport visible o tapado por un clip/scroll de un ancestro
(`include/bamboo/ui/paint_visibility.hpp`, `node_paint_visible`): `advance_motion`
salta esos nodos sin tocarlos, de modo que no mantienen `m_needs_render` ni
despiertan el host, y reanudan al entrar en pantalla. Las capas CSS de un nodo
se guardan en un buffer fijo de 4 slots (primary/alt/press/click), sin
`std::vector` por nodo y sin copiar `Style` completo cada frame.

### Scheduling, presupuesto de frames y coste

- **Sólo se pinta cuando algo cambia o vence un deadline.** `Anim::tick()`
  calcula `due()` a partir del próximo `next_wake()` combinado (el mínimo de
  todos los players y de los relojes externos de hover/transiciones/FLIP).
  `advance_motion` compara un hash compacto del estilo animado antes/después de
  muestrear en vez de copiar `ShadowStack`/`FilterList`/`ClipPath`/`Mat4` por
  nodo: si el estilo no cambió no pide frame. El bucle del host duerme hasta el
  deadline (`glfwWaitEventsTimeout`), por lo que un loop ligero no corre a
  cientos de fps ni quema CPU en reposo.
- **`paint_hz` se respeta en el scheduling y en el muestreo.** Un clip
  paint-only con `paint_hz: 30` cuantiza el reloj y despierta sólo en sus
  límites de 1/30 s; los deadlines de varios loops se combinan tomando el
  mínimo (un clip a 30 Hz no añade despertadores propios si ya hay uno a 60 Hz).
  Los clips sin `paint_hz` siguen una cadencia base de 60 Hz.
- **`advance_hover`, `advance_transitions` y `advance_flip` comparten ese
  reloj:** sólo avanzan en frames `due()` y reprograman el siguiente deadline
  mientras quede una transición viva; al terminar no dejan despertadores.
- **Runtime CSS sin allocs en régimen.** `apply_css_layers_paint_only_into()`
  y la variante `apply_css_layers_paint_only()` escriben los canales pintables
  en el `Style`/resultado con buffers fijos (sin `std::map<CssProperty,CssValue>`
  por nodo) y con interpolación de transforms 2D sin `std::vector<TransformOp>`.
  Las claves de `AnimStep` son `std::string_view` sobre la clave estable del
  jugador, así que `Anim::sample()`/`tick()` no reservan memoria por frame.
  `apply_css_layers()` (la variante con layout) conserva su mapa de valores
  para depuración/compatibilidad.
- **Captura de base selectiva.** Cada nodo con CSS guarda su `CssBasePaint` en
  un mapa lateral del host (fuera de `Node`) y restaura sólo las propiedades
  que las capas activas pueden tocar; una animación de opacidad o transform no
  copia filtros/sombras/clip-path.
- **Loops pesados acotados en la galería.** «Reproducir» sobre un loop de
  `filter`/`backdrop-filter`/layout ejecuta una pasada de la duración del clip
  y se apaga solo; los loops ligeros se reinician sin reconstruir el árbol.

### Filtros, clip-path, gradientes y sombras

Una `DynamicTexture` estática o fuera de pantalla no desactiva el repaint
parcial/retenido: sólo un cambio de generación/tamaño de una textura dinámica
**visible** (o su aparición/desaparición visible) fuerza un frame completo
(`src/render/dynamic_tracker.hpp`).

En el renderer, el snapshot de daño y el retained hasher sólo recorren las
estructuras extendidas (stops de gradiente, radios radiales, lista de filtros,
puntos de clip-path, capas de sombra, matrices 3D) cuando el flag barato
correspondiente está activo (`gradient.enabled`, `count > 0`, `kind != None`,
`transform_matrix_valid`, etc.). El mapa de daño conserva `string_view` hacia
arenas y reutiliza un pool de memoria, y los subtrees sin cambios se indexan
con vectores estampados por generación (sin `unordered_map` por nodo y frame).
Un frame con efectos ya no obliga a repintar todo el viewport: el cálculo de
daño propaga el rect de salida de cada efecto sólo si una rect dañada anterior
intersecta su captura, y el fast-path de traslación de scroll sigue activo
cuando hay efectos fuera del contenido desplazado o dentro de él (los overlays
de efectos se añaden como damage parcial en vez de abortar a repintado
completo).

En la galería, los clips `loop` se activan de forma perezosa al entrar en el
viewport (margen de pre-roll para los ligeros); los pesados (filtros,
backdrop-filter o layout) quedan idle hasta hover o «Reproducir» y declaran
`paint_hz: 30`; los ligeros declaran `paint_hz: 60`. En reposo sin loops
visibles no se fuerza ningún frame. El auto-play y los hovers de estilo de la
galería son paint-only: no reconstruyen el árbol por tick.

### Límites honestos de rendimiento (fase 2)

- `Style` y `Node` siguen siendo structs POD con campos públicos accesibles
  directamente; la captura de base CSS (`CssBasePaint`) salió de `Node` a un
  mapa lateral, pero los campos extendidos (`filter`, `backdrop_filter`,
  `clip_path`, `transform_matrix`, `gradient` extendido y `effect`) continúan
  embebidos en `Style` para no romper componentes/apps. Medido en esta rama:
  `sizeof(Style)=2392 B` (frente a 1328 B de la base), `sizeof(Node)=7160 B`
  (frente a 4928 B); el objetivo de volver a ~1.3–1.6 KB / ~5–5.5 KB no se
  alcanzó sin romper esa API directa.
- El renderer mantiene la instancia completa de 28 `vec4` por rect (incluidos
  campos de clip-path/gradiente extendido); no se añadió un pipeline compacto
  separado para nodos comunes en esta fase.
- `frame_has_any_effect` y `update_visible_dynamic` siguen recorriendo el
  árbol para decidir si hay efectos/texturas dinámicas; el coste es lineal y
  pequeño, pero no es cero cuando el árbol tiene miles de nodos.

## Límites honestos

- El renderer pinta transform 2D/3D como quads proyectados, pero no hay
  `transform-origin` configurable (siempre 50 % 50 %), intersección real de
  planos, `preserve-3d` ni hit-testing transformado. El texto se pinta como
  quads proyectados (aproximación en [Efectos de renderer CSS](css-render-effects.md)).
- `filter` y `backdrop-filter` soportan cadenas de hasta 7 funciones; el blur
  de contenido y `drop-shadow` son aproximaciones acotadas y `clip-path` solo
  recorta la geometría de rects del propio nodo (no glifos/imágenes/hijos).
- `mask`, `conic-gradient`, `repeating-*` y `background-size/position` no se
  soportan.
- El layout animado usa relayout incremental del subárbol; los cambios de flujo
  que deberían mover hermanos fuera de ese subárbol no los reflotan.
- Los timelines de scroll resuelven el progreso desde el estado del `Frame` y
  los rangos nombrados se aproximan a fracciones; no hay CSS scroll-timeline
  ligado a animaciones de layout de ancestros sin relayout.
- `steps()` sigue la definición de CSS Easing Functions Level 1, pero no distingue el
  *before-flag* en el borde exacto `t = 0` de una fase *before* con dirección
  inversa; en ese punto puede haber un salto de un escalón respecto al navegador.
- `play-state: paused` no tiene todavía un control dinámico de pausa/reanudar
  en caliente; se respeta al crear el player o vía timing override.
- El convertidor produce un clip por llamada (una animación); varias
  animaciones simultáneas se expresan como varios clips/capas.
