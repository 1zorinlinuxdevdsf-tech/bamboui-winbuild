---
title: "Animaciones y transiciones CSS"
group: guides
order: 101
summary: "Paridad con CSS Animations Level 1 y CSS Transitions Level 1 sobre el runtime de datos de BamboUI: timing functions, esquema v2, composición, transiciones, convertidor CSS a JSON y límites del renderer."
---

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
| Transiciones | `include/bamboo/anim/CssTransitions.hpp`, `src/anim/css_transitions.cpp` | Parseo de `transition` y longhands con listas separadas por comas; mezcla por propiedad `from` → `to`. |
| Convertidor CSS | `include/bamboo/anim/CssParser.hpp`, `src/anim/css_parser.cpp`, `tools/anim_css2json.cpp` | Parser de CSS real (`@keyframes` + regla con `animation`) a JSON v2, con avisos de propiedades no soportadas. |
| Runtime | `include/bamboo/anim/AnimClip.hpp`, `src/anim/clip.cpp`, `include/bamboo/anim/anim.hpp`, `src/anim/anim.cpp` | `schema: 2` en `parse_clip`, `Clip::css`, `Anim::play_css`, players CSS paint-only con reloj/override/wake. |
| Pintura | `src/core/app.cpp` (`advance_motion`), `include/bamboo/ui/style.hpp`, `src/render/renderer.cpp` | Aplica capas CSS al estilo del nodo sin reflow; translate porcentual y scale por eje se pintan; rotate/skew quedan como estado. |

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
| `animation-composition` | Parcial | `replace`, `add` y `accumulate` por propiedad. `accumulate` usa la forma canónica descompuesta del transform (no fusiona funciones homónimas por índice); en escalares/colores/radios/sombras coincide con `add`. |
| Múltiples animaciones por nodo | Soportado completo | Lista ordenada de capas (`apply_css_layers`); cada capa compone sobre el valor subyacente actualizado por las anteriores. En nodos, los slots `motion_key`, `motion_alt_key`, `motion_press_key`, `motion_click_key` se aplican en ese orden. |
| `transform`: `translate()`, `translateX/Y()`, `translate3d()` | Soportado completo (2D) | Acepta px y %; la % se resuelve contra la caja propia al pintar. `translate3d` ignora z con aviso en el convertidor. |
| `transform`: `scale()`, `scaleX/Y()` | Soportado completo | `anim_scale` base por `anim_scale_x`/`anim_scale_y`; escalado alrededor del centro (origen CSS 50% 50%). |
| `transform`: `rotate()` | Parcial (solo estado) | Se parsea, interpola y exponen `Style::anim_rotate_deg` y `apply_css_layers`, pero el renderer de rects/glifos es axis-aligned y **no pinta rotación arbitraria**. |
| `transform`: `skew()`, `skewX/Y()` | Parcial (solo estado) | Igual que `rotate`: `anim_skew_x_deg`/`anim_skew_y_deg` son estado muestreado, no se pinta la deformación. |
| `transform`: `matrix()` | Parcial (solo estado) | Se descompone en translate/scale/rotate/skew; translate y scale se pintan, rotate/skew quedan como estado. |
| `opacity` | Soportado completo | Interpolación lineal; se limita a `[0,1]` al escribir el estilo. |
| `background-color`, `color`, `border-color` | Soportado completo | Hex 3/4/6/8, `rgb()`/`rgba()` (coma o sintaxis moderna con `/`), nombres básicos (`transparent`, `black`, `white`, `red`, `green`, `blue`, `gray/grey`, `yellow`, `orange`, `purple`, `cyan`, `magenta`). Mezcla lineal por canal RGBA como el mixer existente de `Style`. |
| `border-radius` | Soportado completo | 1 a 4 esquinas en px; porcentajes se aproximan como px (el convertidor avisa). |
| `box-shadow` | Soportado completo | Hasta 4 capas (límite `kMaxShadowLayers`), offset/blur/spread/color; `inset` no se soporta (capa descartada con aviso). |
| `backdrop-filter: blur()` | Soportado completo | Se mapea a `Style::effect` (`EffectKind::Blur` + `blur`), el pase de backdrop real del renderer. |
| `filter: blur()` | Parcial | Solo se acepta `blur(Npx)` y se pinta por la misma ruta de backdrop: desenfoca lo que hay detrás del nodo, no el contenido propio del nodo. Otros filtros (`brightness`, `drop-shadow`, `grayscale`, cadenas de filtros) no se soportan. |
| `width`, `height`, `inset`, `top/left/right/bottom`, `margin`, `padding`, `gap`, grid/flex | No soportado | Animar layout obligaría a reflow por frame; las animaciones CSS son paint-only. El convertidor avisa y omite estas propiedades. |
| `clip-path`, `mask`, `background-image`, gradientes animados | No soportado | El renderer no tiene SDF de clip arbitrario ni gradientes por keyframe; `Style::gradient` es estático. |
| Propiedades individuales `translate`, `rotate`, `scale` | No soportado | Usar la función dentro de `transform`; el canal legacy `scale` numérico sigue existiendo para clips v1/v2. |
| 3D (`perspective`, `rotateX/Y`, `translateZ`) | No soportado | Lienzo 2D; el convertidor avisa de funciones de transform desconocidas. |
| Transiciones CSS (shorthand, longhands, listas) | Soportado completo (módulo) / Parcial (runtime) | `parse_transition_css` y `blend_transition_style` cubren propiedad, duración, timing, delay, `all` y listas con ciclado. En runtime se activa con `Element::transition(css)` sobre nodos con `hover_style`; no hay eventos `transitionrun/end` ni transiciones automáticas para cambios de props fuera de hover. |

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

## Límites honestos

- El renderer es 2D y axis-aligned: `rotate`, `skew` y `matrix` se muestrean
  como estado (`Style::anim_rotate_deg`, `anim_skew_*_deg`) pero no se pintan.
  No hay transform-origin configurable ni 3D.
- `filter` solo soporta `blur()` y se pinta como blur de backdrop; no es un
  blur del contenido propio. Las cadenas de filtros y `backdrop-filter`
  con `brightness()`/`saturate()`/`contrast()` no se soportan.
- Layout (`width`, `height`, `inset`, etc.), `clip-path`, `mask`, gradientes
  animados y `background-image` no son animables: el convertidor avisa y el
  parser v2 los rechaza si aparecen escritos a mano en un JSON.
- Las transiciones en runtime se integran por ahora en el cambio de hover
  (`Element::transition` + `hover_style`); el motor de mezcla es público y
  testeable para otros estados.
- `steps()` sigue la definición de CSS Easing Functions Level 1, pero no distingue el
  *before-flag* en el borde exacto `t = 0` de una fase *before* con dirección
  inversa; en ese punto puede haber un salto de un escalón respecto al navegador.
- `play-state: paused` no tiene todavía un control dinámico de pausa/reanudar
  en caliente; se respeta al crear el player o vía timing override.
- El convertidor produce un clip por llamada (una animación); varias
  animaciones simultáneas se expresan como varios clips/capas.
