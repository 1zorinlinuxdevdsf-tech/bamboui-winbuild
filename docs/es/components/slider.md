---
title: "Slider (slider)"
group: components
order: 200
summary: "Slider nativo de BamboUI para valor único o rango con teclado, rueda, marcas, formato, estado persistente y control total de Style por partes."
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

> 🌐 [Read in English](../../en/components/slider.md)

# Slider — `slider`

Slider nativo de BamboUI de valor único y de rango con dos tiradores. Está
construido íntegramente con `div()` / `text()` nativos de BamboUI (pista,
relleno, tirador(es), anillo de foco, marcas y etiquetas), con foco de teclado,
arrastre de ratón/rueda/doble clic, marcas/etiquetas/lectura/burbuja opcionales,
persistencia en el estado del host y control total del `Style` de BamboUI por
partes: sombras por capas, degradados, `BorderBeam`, radios por esquina,
rutas de recorte, opacidad y valores por defecto derivados del tema claro/oscuro.

- Manifiesto: `components/slider/data/component.json` (id `slider`, versión `0.2.0`)
- API tipada: `bamboo::slider::build(SliderProps)` y `bamboo::slider::build(SliderProps, Ui&)`
- Tipos/estilo: `include/bamboo/components/slider/SliderTypes.hpp`, `SliderStyle.hpp`
- Lógica: `include/bamboo/components/slider/SliderLogic.hpp`
- Ayudas de sintaxis / lectores de estado: `include/bamboo/components/slider/SliderSyntax.hpp`

## Cómo se crea

Los campos originales (`value`, `min`, `max`, `step`, `width`, `height`,
`track_height`, `thumb_size`, `shape`, `radius`, `disabled`, `on_change`,
`orientation`) conservan sus nombres, defaults y comportamiento de valor único.
Los campos nuevos son aditivos.

### Slider de valor único (tipado)

```cpp
#include <bamboo/components/slider/SliderApi.hpp>

bamboo::slider::SliderProps props;
props.value = 40.0f;
props.min = 0.0f;
props.max = 100.0f;
props.step = 1.0f;
props.state_key = "volume";           // persiste en ui.state() con Ui
props.on_change = [](float next) { /* informa del siguiente valor */ };
props.on_change_start = [](float v) {};
props.on_commit = [](float v) {};
props.label = "Volumen";
props.show_value = true;
props.show_value_bubble = true;
props.suffix = "%";
props.decimals = 0;

Element el = bamboo::slider::build(props, ui);
```

Sin `Ui`, `bamboo::slider::build(props)` sigue construyendo un slider
completamente estilizado, arrastrable y operable por teclado, con estado local
de interacción y callbacks tipados; no persiste valores ni consulta el foco.

### Slider de rango (dos tiradores)

Activa `range = true`. En modo rango `value` es el tirador inferior y
`upper_value` el superior. Usa los callbacks de rango (o lee el estado).

```cpp
bamboo::slider::SliderProps band;
band.range = true;
band.value = 20.0f;
band.upper_value = 80.0f;
band.min = 0.0f;
band.max = 100.0f;
band.step = 5.0f;
band.min_separation = 10.0f;          // los tiradores no se acercan más de 10
band.state_key = "band";
band.on_range_change = [](float low, float high) { /* ... */ };
band.on_range_change_start = [](float low, float high) {};
band.on_range_change_end = [](float low, float high) {};
band.on_range_commit = [](float low, float high) {};
Element range = bamboo::slider::build(band, ui);
```

`value` y `upper_value` se ordenan y limitan al resolver (`min > max`
intercambia los límites; `min == max` se expande a `min + 1` por
compatibilidad; `min_separation` se limita al rango). Los tiradores no pueden
cruzarse: arrastrar o mover más allá del otro tirador lo limita a la separación
configurada (alineada a la rejilla de `step` en sliders escalonados). Una
separación cero permite que ambos se toquen. El relleno cubre el tramo visual
entre ambos tiradores.

Los callbacks de rango tienen prioridad: si `on_range_change*` está definido se
llama y no se llama el callback individual correspondiente (sin eventos de
cambio duplicados). Si falta un callback de rango, el callback individual
recibe `lower` como respaldo.

### A través del registro

El registro mezcla los defaults del manifiesto con tus props y llama al mismo
constructor:

```cpp
Element el = ui.components().create("slider", ui, Props{}
    .set("state_key", "volume")
    .set("value", 40.0)
    .set("label", "Volumen")
    .set("show_value", true)
    .set("show_ticks", true)
    .set("ticks", "0:0,50:50,100:100")
    .set("thumb_background", "#112233")
    .set("range", true)
    .set("upper_value", 80.0));
```

Los sliders creados por el registro se integran con `Ui::state()`, así que
arrastrar actualiza el estado aunque no haya callback tipado `on_change`. Léelo
con `slider::slider_state_value(ui, "volume")` o
`slider::slider_state_range(ui, "band")` (o directamente desde `ui.state()`).
Hay ayudas fluidas de `Props` en `SliderSyntax.hpp`:
`slider_start`, `slider_range`, `slider_state`, `slider_vertical`,
`slider_inverted`, `slider_compact`, `slider_disabled`.

## Estado, controlado/no controlado y ciclo de vida

### Distribución del estado

- Clave de estado efectiva: `state_key`, `"slider"` por defecto si está vacía.
- Modo único: `state[state_key]` es un float con el valor actual.
- Modo rango: `state[state_key]` es el valor inferior y
  `state[state_key + ".upper"]` el superior.
- Las claves internas de interacción usan el espacio de la clave raíz:
  `<node_key>.prop_value`, `<node_key>.prop_upper` (últimas props vistas para
  el sembrado controlado), `<node_key>.active` (tirador activo 0/1 en rango),
  `<node_key>.grab` (desplazamiento de agarre durante el arrastre) y
  `<node_key>.dragging` (estado visual pulsado/foco y continuación del gesto
  entre reconstrucciones).

El sembrado del estado sigue el patrón del selector de color: al construir por
primera vez la prop siembra el estado; si el host cambia `value` /
`upper_value` el estado se actualiza; mientras la prop permanezca igual, ganan
las ediciones del usuario (no controlado). Cambiar `min` / `max` /
`min_separation` limita/ordena los valores guardados. El estado vive en
`Ui::state()` y sobrevive a recargas/reconstrucciones. Si los callbacks
escriben su propio estado ante `on_change`, el slider tipado sigue funcionando
porque la prop sin cambios deja de sobrescribir el estado del usuario hasta que
la propia prop cambie.

### Ciclo de vida de callbacks

Callbacks individuales: `on_change_start(float)`, `on_change(float)`,
`on_change_end(float)`, `on_commit(float)`. Callbacks de rango:
`on_range_change_start(low, high)`, `on_range_change(low, high)`,
`on_range_change_end(low, high)`, `on_range_commit(low, high)`.

- La pulsación llama `dispatch_drag_begin` → `on_change_start` (con el valor
  previo al cambio); después cada cambio distinto llama `on_change` una vez.
  Repetir la misma coordenada nunca duplica el callback de cambio. Soltar llama
  `dispatch_drag_end` → `on_change_end` y luego `on_commit` una vez con el
  valor final.
- Si la pulsación cae sobre un tirador se conserva el desplazamiento de agarre
  (el valor no salta); pulsar en cualquier otro punto de la pista salta al
  valor pulsado. En modo rango se elige el tirador más cercano (queda activo).
- Teclado, rueda y doble clic de reinicio son gestos de un paso: si el valor
  cambia disparan `start` (previo) → `change` → `end` → `commit` de forma
  síncrona. No se disparan callbacks si la tecla/rueda/reinicio no cambian nada.
- `input::dispatch_drag(...)` aislado (pruebas/legado) funciona como una
  interacción completa de un paso (begin + change + end + commit).
- Una reconstrucción en medio de un arrastre conserva el gesto gracias a la
  clave estable del nodo: los callbacks del árbol nuevo terminan el arrastre
  sin un segundo `start` y con un solo `end`/`commit`.

## Matriz de interacción

| Entrada | Activado | Desactivado |
| --- | --- | --- |
| Pulsar/arrastrar en pista/relleno/tirador/overlays | Enfoca la raíz, inicia arrastre, elige tirador de rango / conserva agarre del tirador, actualiza valor, dispara ciclo de vida | Sin manejadores, sin foco, no arrastrable; cursor flecha |
| Clic en etiquetas/marcas/burbuja/anillo hijos | Se enruta a la raíz (texto/marcas decorativas ignoran puntero; el hit-test sube a la raíz) | Ignorado |
| Teclado con foco | Izquierda/Abajo −1 paso, Derecha/Arriba +1 paso, Shift+Flecha = 10× paso grueso, PageUp/Down = `page_step` (10% del rango por defecto redondeado a paso), Home/End = mín/máx, Tab = cambiar tirador activo en rango; funcionan Press y Repeat | Sin `on_key` / no enfocable |
| Rueda sobre el slider | `on_wheel` consume si `wheel_enabled`; dy (respaldo dx), positivo aumenta; `wheel_step` o step (o 1% del rango si es continuo) | Sin manejador; la rueda pasa de largo |
| Doble clic | Si `reset_on_double_click`: único → `reset_value` (por defecto punto medio escalonado); rango → `reset_value`/`reset_upper_value` (por defecto mín/máx); dispara ciclo de vida si cambia | Sin manejador |
| Hover | `hover_style` por parte (cadena hover de BamboUI) más clips de movimiento del manifiesto en el tirador | Estilos desactivados, sin hover |
| Visual pulsado | `PartStyle::press` aplicado mientras el arrastre está activo (reconstrucción por estado de Ui) | `PartStyle::disabled` y `disabled_opacity` |
| Visual foco | Anillo de foco hijo visible en el tirador enfocado/activo; `PartStyle::focus` aplicado cuando `Ui::surface_focused(key)` (clave raíz o del tirador) | Oculto |

Notas:

- Táctil no tiene una API de gestos específica; los hosts que traducen tacto a
  eventos de puntero usan el mismo camino pulsar/arrastrar/soltar. No hay pinch
  ni edición de rango multitáctil.
- El slider consume la rueda sobre sí mismo cuando está activado para evitar
  desplazar la página mientras se ajusta.
- El anillo de foco es un nodo hijo real del tirador activo (así la raíz
  conserva sus dos hijos de legado en modo único); acompaña al tirador al
  moverse.

## Geometría y comportamiento

- **Alineación por centro del tirador**: la pista tiene un margen interior de
  medio tirador en ambos extremos. En `min` el tirador queda a ras del inicio
  del control y su centro coincide con el inicio de la pista; en `max` su
  centro coincide con el final de la pista. Los bordes del relleno se alinean
  con los centros de los tiradores (único: del lado mínimo al valor; rango:
  entre tirador inferior y superior).
- **Orientación**: el recorrido horizontal es `width`; el vertical es `height`
  (`width` es el grosor del control, `track_height` el grosor de la pista).
- **Dirección**: `inverted` invierte la dirección del valor (horizontal mínimo
  a la derecha, vertical mínimo arriba). `rtl` solo refleja sliders
  horizontales (se ignora en vertical). En horizontal, `inverted` y `rtl`
  juntos vuelven a LTR. El mapeo del puntero y los incrementos de teclado
  respetan la dirección resuelta.
- **Paso**: `step > 0` ajusta valores de puntero/teclado/rueda a la rejilla
  desde `min`; `step == 0` es continuo y los valores no se cuantizan. Los
  extremos de gesto alcanzan `min`/`max` aunque `max` no sea múltiplo exacto
  del paso. Un `reset_value` explícito se limita pero no se ajusta al paso; el
  punto medio de reinicio por defecto sí se ajusta al paso.
- **Extremos del tirador**: `logic::visual_fraction` devuelve la fracción del
  eje completo del centro del tirador (incluido el margen de medio tirador) y
  `logic::pointer_fraction` mapea la coordenada normalizada del core
  (horizontal izquierda→derecha, vertical abajo→arriba) a una fracción de valor,
  teniendo en cuenta margen e invertido/rtl.
- **Etiquetas y extras**: `label` no vacío o `show_value` reservan una fila
  superior; `show_value_bubble` reserva espacio de burbuja sobre el tirador;
  las marcas reservan área inferior (horizontal) o derecha (vertical);
  `description` va debajo. La altura/ancho de la raíz crece en consecuencia,
  mientras el recorrido del control sigue siendo `width × height`. El mapeo
  vertical del puntero compensa el desplazamiento del control dentro de la raíz
  más alta.
- **Compacto**: `compact = true` escala la geometría por defecto heredada solo
  cuando el campo correspondiente sigue igual a su default (control 240×28,
  pista 4, tirador 16 → 180×22, pista 3, tirador 12) y escala defaults de
  texto/marca/burbuja/foco; los valores explícitos no por defecto prevalecen.
- **Configuraciones degeneradas**: `min > max` intercambia; `min == max` se
  expande en 1 (compatibilidad); los rangos negativos funcionan; dimensiones no
  finitas/inválidas se sanean; controles diminutos limitan tirador/pista con
  seguridad.
- **Formas**: `SliderShape::Oval` usa radios de píldora derivados del tamaño de
  pista y tirador; `SliderShape::Cube` usa `radius` (o `Theme::radius_xs` si
  `radius < 0`). `PartStyle::radius/corners` por parte y
  `track_radius/fill_radius/thumb_radius` planos sustituyen el radio de forma.

## Composición nativa, claves estables y encadenado

El slider es un árbol de Elements nativo, no un bitmap ni una vista web:

- Nodo raíz (contenedor) dimensionado a la caja total resuelta.
- Nodo pista con un hijo de relleno.
- Nodo(s) tirador; cada tirador contiene un hijo de anillo de foco.
- Contenedor opcional de marcas (un nodo marca por tick y nodos de etiqueta
  opcionales), etiqueta, descripción, lectura de valor y burbuja de valor.

`build()` devuelve el `Element` raíz real, así que se pueden encadenar métodos
fluidos (`rounded*`, `border()`, `border_gradient()`, `border_beam()`,
`shadow()`, `shadow_add()`, `shadow_stack()`, `no_shadow()`, `bg_gradient()`,
`opacity()`, `style().clip_path`, etc.). El encadenado modifica el mismo nodo
raíz tras construir y gana sobre los defaults de estilo raíz; las partes
internas se estilizan con `SliderStyle` / props del manifiesto.

### Claves estables

Clave raíz: `key` si está definido, si no `state_key` (por defecto
`"slider"`). Si la clave derivada ya existe en el frame actual se añade un
sufijo numérico (`slider.1`, `slider.2`…) para que varios sliders nunca
colisionen en el espacio de claves de nodo (foco/captura de puntero/tematización).
Usa `state_key` distintos si también quieres estado persistente independiente.

| Parte | Clave (relativa a la clave raíz `K`) |
| --- | --- |
| Raíz / control | `K` |
| Pista | `K.track` |
| Relleno (hijo de pista) | `K.fill` |
| Tirador único / inferior | `K.thumb` |
| Tirador superior de rango | `K.thumb_upper` |
| Anillo de foco (único/inferior) | `K.thumb.focus_ring` |
| Anillo de foco (superior) | `K.thumb_upper.focus_ring` |
| Contenedor de marcas | `K.ticks` |
| Marca `i` | `K.tick.<i>` |
| Etiqueta de marca `i` | `K.tick_label.<i>` |
| Etiqueta | `K.label` |
| Descripción | `K.description` |
| Lectura de valor | `K.value` |
| Burbuja de valor | `K.bubble` |
| Texto de burbuja | `K.bubble.text` |

## API de estilos

Se combinan dos capas: campos planos de `SliderStyle` (también expuestos como
props planas del manifiesto) y sobrescrituras extendidas por parte
`PartStyle` (C++ tipado, más una superficie de manifiesto para las props
extendidas comunes). Los campos planos se resuelven primero; los campos
`PartStyle` anidados se superponen y ganan. Todo parte de `Theme::current()`,
así que los temas claro y oscuro se adaptan sin paletas fijas.

### Tokens de tema y colores

Las cadenas de color aceptan hex (`#rgb`, `#rrggbb`, `#rrggbbaa`),
`transparent`/`none`, o tokens de tema: `bg`, `surface`, `surface_alt`, `fg`,
`fg_muted`, `border`, `primary`, `primary_fg`, `danger`, `success`,
`editor_bg`, `indent_guide`. Las cadenas vacías o inválidas caen al default
derivado del tema para esa parte. `Theme::current()` se lee al construir; llama
a `logic::resolve_style(style, theme, compact, track_height, thumb_size, shape,
radius)` directamente para probar la resolución de tema.

### Partes y defaults

| Parte | Estilo tipado | Campos planos del manifiesto | Default (derivado del tema) |
| --- | --- | --- | --- |
| Raíz | `style.root` | `root_*` extendido | transparente, sin borde, radio 0 |
| Pista | `style.track` | `track_background/border_color/border_width/radius` + `track_*` extendido | fondo `surface_alt`, borde `border`, ancho 0, radio de forma |
| Relleno | `style.fill` | `fill_background/border_color/border_width/radius` + `fill_*` extendido | fondo `primary`, borde transparente, ancho 0, radio de pista |
| Tirador (único + inferior de rango) | `style.thumb` | `thumb_background/border_color/border_width/radius` + `thumb_*` extendido | fondo `fg`, borde `border` 1px, radio de forma; borde hover `primary`; fondo/borde pulsado `primary` |
| Tirador superior de rango | `style.thumb_upper` | `thumb_upper_*` extendido | hereda base y estados del tirador; campos explícitos sobrescriben |
| Anillo de foco | `style.focus_ring` | `focus_ring_border_color/width/offset/radius` + `focus_ring_*` extendido | borde `primary`, ancho 2 (compacto 1.5), offset 3 (compacto 2), radio radio tirador + offset |
| Marcas | `style.ticks` | `tick_color/thickness/length/gap` + `ticks_*` extendido | `fg_muted`, grosor 2 (compacto 1.5), largo 6 (compacto 4), hueco 3 (compacto 2) |
| Etiquetas de marca | `style.tick_labels` | `tick_label_color/font_size/gap` + `tick_labels_*` extendido | `fg_muted`, fuente 11 (compacto 9), hueco 3 (compacto 2) |
| Etiqueta | `style.label` | `label_color/font_size/gap` + `label_*` extendido | `fg`, fuente 13 (compacto 11), hueco 4 (compacto 3) |
| Descripción | `style.description` | `description_color/font_size/gap` + `description_*` extendido | `fg_muted`, fuente 11 (compacto 10), hueco 3 (compacto 2) |
| Lectura de valor | `style.value` | `value_color/font_size/gap` + `value_*` extendido | `fg`, fuente 12 (compacto 11), hueco 8 (compacto 6) |
| Burbuja de valor | `style.bubble` | `bubble_background/border_color/text_color/border_width/radius/padding_x/padding_y/font_size/gap` + `bubble_*` extendido | fondo `surface`, borde `border` 1px, texto `fg`, radio `Theme::radius_xs`, padding 8×4 (compacto 6×3), fuente 12 (compacto 10), hueco 6 (compacto 4) |
| Desactivado | `style.disabled_opacity` + estado `disabled` de cada parte | `disabled_opacity`, `thumb_*` etc. | opacidad raíz multiplicada por 0.55 |

### Campos `PartStyle` / `PartPaint`

Cada `PartStyle` tiene campos base más pinturas de estado `hover`, `press`,
`disabled` y `focus`. Las pinturas de estado solo sobrescriben campos
explícitamente definidos:

- Colores: `background`, `border_color`, `text_color` (vacío = heredar/tema).
- `border_width`, `radius` (sentinel uniforme `-1`) y `corners`
  (`CornerRadii{tl,tr,br,bl}`, negativo hereda el radio materializado).
- Sombras: `shadow_layers` (`std::optional<std::vector<ShadowLayer>>`; vector
  vacío activo = explícitamente ninguna), `shadow` (capa única),
  `shadow_preset` (`Inherit/Off/Sm/Md/Lg`). Precedencia: `shadow_layers` >
  `shadow` > `shadow_preset` > default (ninguna). Hasta `kMaxShadowLayers` (4)
  capas; los colores transparentes de capa salen de `Theme::shadow_color`.
- Degradados: `border_gradient` y `background_gradient` son `GradientStyle`
  (2–4 paradas `GradientStopStyle{color, position}` + ángulo; paradas
  inválidas se omiten; menos de 2 válidas lo desactiva). Ayudas tipadas:
  `gradient_stop`, `make_gradient(2/3/4 paradas, ángulo)`. Un border_gradient
  base válido resuelve automáticamente el ancho de borde a 1 cuando su ancho
  sigue en el sentinel `-1`; un `0` explícito lo mantiene apagado.
- `beam`: `std::optional<BorderBeam>` activo fija
  `Style::effect.kind = BorderBeam` + parámetros. BamboUI no tiene outline CSS;
  usa bordes, degradados de borde o beams para anillos/halos.
- `opacity`: `std::optional<float>` limitado 0..1 (la opacidad raíz desactivada
  multiplica).
- `clip_path`: `std::optional<ClipPath>` (inset/circle/ellipse/polygon).
  BamboUI no tiene método fluido `Element::clip_path`; asigna
  `element.style().clip_path` o usa este campo.

Reglas de aplicación de estados:

- `disabled`: base + estado `disabled`; opacidad raíz ×= `disabled_opacity`;
  sin estados hover/press/focus.
- `focus`: se aplica cuando la superficie del slider tiene foco
  (`Ui::surface_focused(node_key)`). El anillo de foco tiene opacidad 0 salvo
  foco en el tirador activo. Sin `Ui` no hay estado de foco al construir.
- `press`: se aplica mientras el gesto de arrastre está activo (clave de estado
  `<node_key>.dragging`, que provoca reconstrucción en un host con Ui). Press
  se superpone a focus; el estilo hover incluye press para que press siga
  visible con hover. Sin `Ui` los estados pulsados no se reconstruyen
  dinámicamente.
- `hover`: se aplica como `hover_style` de BamboUI en cada nodo de parte (hover
  por parte sobre ese nodo); actívalo con `PartStyle::hover`. Desactivado lo
  omite.
- `thumb_upper` hereda la base y estados resueltos de `thumb`; los campos
  explícitos de `thumb_upper` sobrescriben.

### Cascada y precedencia

1. Defaults de tema + compacto (`logic::resolve_style`).
2. Campos planos de `SliderStyle` (y props planas equivalentes del manifiesto).
3. Campos base de `PartStyle` anidado, luego estados (`disabled > press >
   focus`; hover vía `hover_style`).
4. El encadenado del llamador sobre el `Element` raíz devuelto gana para
   propiedades raíz.

Funciones solo tipadas (no todas expuestas como props individuales del
manifiesto): callbacks tipados/`format_value`, construcción de vector
`SliderTick`, estados de interacción `PartStyle`
(`hover`/`press`/`disabled`/`focus`; el manifiesto expone
`thumb_hover_*`/`thumb_press_*` planos y `disabled_opacity`), pilas de sombras
múltiples y `ShadowLayer::spread_x/y/intensity/opacity`, `clip_path`,
degradados de 4 paradas con posiciones explícitas, campos de pintura base
raíz/valor/texto para algunas partes más allá de los colores planos indicados.
Las props extendidas del manifiesto admiten esquinas, una capa de sombra
personalizada o preset, 2–3 paradas para degradados de borde/fondo, opacidad y
todos los parámetros de `BorderBeam` para cada prefijo de parte (`root`,
`track`, `fill`, `thumb`, `thumb_upper`, `ticks`, `tick_labels`, `label`,
`description`, `value`, `bubble`, `focus_ring`).

## Formato, marcas, etiquetas y visualización de valor

- Prioridad de formato: callback `format_value(float) -> std::string` >
  `value_format` estilo printf (p. ej. `"%.1f"`) > `decimals` (`-1`
  automático según step, `0..9` explícito). `prefix` y `suffix` envuelven el
  texto formateado. Los decimales automáticos quitan ceros finales; los
  explícitos los conservan. El formato se aplica a lecturas, burbujas y
  etiquetas de marca formateadas.
- `show_ticks = true` con `ticks` vacío genera automáticamente 5 marcas (o
  `tick_count` marcas) de mín a máx inclusive. `ticks` (o CSV del manifiesto
  `"0,25,50"` / `"0:Min,50:Half,100:Max"`) dibuja marcas personalizadas aunque
  `show_ticks` sea falso. Las etiquetas no vacías de tick siempre se dibujan;
  `show_tick_labels` también formatea ticks sin etiqueta.
- `label` / `description` dibujan texto visible (también como contexto de
  nombre accesible para usuarios videntes). `aria_label` son metadatos para el
  host; no se dibuja.
- `show_value` añade una lectura formateada estática (fila superior).
  `show_value_bubble` añade una burbuja que sigue al tirador activo; en modo
  rango la lectura/burbuja muestra "inferior - superior".

## Accesibilidad y límites

BamboUI **no tiene árbol nativo de lector de pantalla/accesibilidad** (sin
puente ARIA/UI Automation). El slider aporta operación por teclado, anillo de
foco visible, semántica de desactivado, etiqueta/descripción/lectura/burbuja
visibles y metadatos `aria_label` para el host, pero no se anuncia a lectores de
pantalla del sistema operativo y no hay recorrido de tabulación integrado entre
controles. El host puede llamar `Ui::request_focus(node_key)` para enfocar la
superficie del slider; si ninguna clave enfocable tiene foco (la clave raíz, o
para tiradores individuales `<root>.thumb` y `<root>.thumb_upper`), los eventos
de teclado no llegan al slider. En modo rango, Tab/Shift+Tab con el slider enfocado
cambia el tirador activo; no mueve el foco a otro widget. `aria_label` no se
expone por una API de accesibilidad hasta que el host lo haga. Los gestos
táctiles/multitáctiles no están implementados más allá de la traducción de
eventos de puntero del host.

## Animaciones enlazadas

- Rol `state` → clip `slider/state/thumb_glide` (consumido con
  `ui.anim().step("slider", "state", fraction)`; los hosts sin animación/inertes
  aterrizan en la posición final).
- Rol `hover_thumb` → clip `slider/feedback/thumb_hover` (adjunto a cada
  tirador con `anim::motion_hover`).
- Rol `press_thumb` → clip `slider/feedback/thumb_press` (adjunto a cada
  tirador con `anim::motion_press`).

Son datos del manifiesto: cambiarlos recarga en caliente con la ventana abierta.
Los clips de movimiento son aditivos a `SliderStyle`
(`hover_style`/press/focus); no chocan con los nuevos callbacks de interacción.
Catálogo completo e inspiración: [Catálogo de animaciones](../guides/animations-catalog.md)
y [guía de animaciones](../guides/animations.md).

## Props del manifiesto

Todas las props de `components/slider/data/component.json` con su tipo y default
exactos. Las cadenas vacías/`""` y `-1` son defaults sentinel resueltos contra
tema/compacto; `inherit`/`""` en presets de sombra significa sin sobrescritura.
Las props son una superficie plana; los callbacks y `format_value` son solo
tipados.

| Prop | Tipo | Default |
| --- | --- | --- |
| `value` | number | `0` |
| `min` | number | `0` |
| `max` | number | `100` |
| `step` | number | `1` |
| `width` | number | `240` |
| `height` | number | `28` |
| `track_height` | number | `4` |
| `thumb_size` | number | `16` |
| `shape` | string | `"oval"` |
| `orientation` | string | `"horizontal"` |
| `radius` | number | `-1` |
| `disabled` | boolean | `false` |
| `state_key` | string | `"slider"` |
| `key` | string | `""` |
| `range` | boolean | `false` |
| `upper_value` | number | `100` |
| `min_separation` | number | `0` |
| `inverted` | boolean | `false` |
| `rtl` | boolean | `false` |
| `compact` | boolean | `false` |
| `show_ticks` | boolean | `false` |
| `ticks` | string | `""` |
| `tick_count` | number | `0` |
| `show_tick_labels` | boolean | `false` |
| `label` | string | `""` |
| `description` | string | `""` |
| `show_value` | boolean | `false` |
| `show_value_bubble` | boolean | `false` |
| `aria_label` | string | `""` |
| `value_format` | string | `""` |
| `decimals` | number | `-1` |
| `prefix` | string | `""` |
| `suffix` | string | `""` |
| `reset_value` | string | `""` |
| `reset_upper_value` | string | `""` |
| `reset_on_double_click` | boolean | `true` |
| `wheel_enabled` | boolean | `true` |
| `wheel_step` | number | `0` |
| `page_step` | number | `0` |
| `focusable` | boolean | `true` |
| `track_background` | string | `""` |
| `track_border_color` | string | `""` |
| `track_border_width` | number | `-1` |
| `track_radius` | number | `-1` |
| `fill_background` | string | `""` |
| `fill_border_color` | string | `""` |
| `fill_border_width` | number | `-1` |
| `fill_radius` | number | `-1` |
| `thumb_background` | string | `""` |
| `thumb_border_color` | string | `""` |
| `thumb_border_width` | number | `-1` |
| `thumb_radius` | number | `-1` |
| `thumb_hover_background` | string | `""` |
| `thumb_hover_border_color` | string | `""` |
| `thumb_press_background` | string | `""` |
| `thumb_press_border_color` | string | `""` |
| `focus_ring_border_color` | string | `""` |
| `focus_ring_width` | number | `-1` |
| `focus_ring_offset` | number | `-1` |
| `focus_ring_radius` | number | `-1` |
| `tick_color` | string | `""` |
| `tick_thickness` | number | `-1` |
| `tick_length` | number | `-1` |
| `tick_gap` | number | `-1` |
| `tick_label_color` | string | `""` |
| `tick_label_font_size` | number | `-1` |
| `tick_label_gap` | number | `-1` |
| `label_color` | string | `""` |
| `label_font_size` | number | `-1` |
| `label_gap` | number | `-1` |
| `description_color` | string | `""` |
| `description_font_size` | number | `-1` |
| `description_gap` | number | `-1` |
| `value_color` | string | `""` |
| `value_font_size` | number | `-1` |
| `value_gap` | number | `-1` |
| `bubble_background` | string | `""` |
| `bubble_border_color` | string | `""` |
| `bubble_text_color` | string | `""` |
| `bubble_border_width` | number | `-1` |
| `bubble_radius` | number | `-1` |
| `bubble_padding_x` | number | `-1` |
| `bubble_padding_y` | number | `-1` |
| `bubble_font_size` | number | `-1` |
| `bubble_gap` | number | `-1` |
| `disabled_opacity` | number | `-1` |
| `root_radius_tl` | number | `-1` |
| `root_radius_tr` | number | `-1` |
| `root_radius_br` | number | `-1` |
| `root_radius_bl` | number | `-1` |
| `root_shadow_preset` | string | `""` |
| `root_shadow_dx` | number | `0` |
| `root_shadow_dy` | number | `6` |
| `root_shadow_blur` | number | `14` |
| `root_shadow_spread` | number | `0` |
| `root_shadow_color` | string | `""` |
| `root_border_gradient_from` | string | `""` |
| `root_border_gradient_mid` | string | `""` |
| `root_border_gradient_to` | string | `""` |
| `root_border_gradient_angle` | number | `0` |
| `root_bg_gradient_from` | string | `""` |
| `root_bg_gradient_mid` | string | `""` |
| `root_bg_gradient_to` | string | `""` |
| `root_bg_gradient_angle` | number | `0` |
| `root_opacity` | number | `-1` |
| `root_border_beam` | boolean | `false` |
| `root_border_beam_width` | number | `-1` |
| `root_border_beam_glow` | number | `-1` |
| `root_border_beam_glow_strength` | number | `-1` |
| `root_border_beam_speed` | number | `-1` |
| `root_border_beam_angle` | number | `0` |
| `root_border_beam_softness` | number | `-1` |
| `root_border_beam_beam` | number | `-1` |
| `root_border_beam_from` | string | `""` |
| `root_border_beam_to` | string | `""` |
| `track_radius_tl` | number | `-1` |
| `track_radius_tr` | number | `-1` |
| `track_radius_br` | number | `-1` |
| `track_radius_bl` | number | `-1` |
| `track_shadow_preset` | string | `""` |
| `track_shadow_dx` | number | `0` |
| `track_shadow_dy` | number | `6` |
| `track_shadow_blur` | number | `14` |
| `track_shadow_spread` | number | `0` |
| `track_shadow_color` | string | `""` |
| `track_border_gradient_from` | string | `""` |
| `track_border_gradient_mid` | string | `""` |
| `track_border_gradient_to` | string | `""` |
| `track_border_gradient_angle` | number | `0` |
| `track_bg_gradient_from` | string | `""` |
| `track_bg_gradient_mid` | string | `""` |
| `track_bg_gradient_to` | string | `""` |
| `track_bg_gradient_angle` | number | `0` |
| `track_opacity` | number | `-1` |
| `track_border_beam` | boolean | `false` |
| `track_border_beam_width` | number | `-1` |
| `track_border_beam_glow` | number | `-1` |
| `track_border_beam_glow_strength` | number | `-1` |
| `track_border_beam_speed` | number | `-1` |
| `track_border_beam_angle` | number | `0` |
| `track_border_beam_softness` | number | `-1` |
| `track_border_beam_beam` | number | `-1` |
| `track_border_beam_from` | string | `""` |
| `track_border_beam_to` | string | `""` |
| `fill_radius_tl` | number | `-1` |
| `fill_radius_tr` | number | `-1` |
| `fill_radius_br` | number | `-1` |
| `fill_radius_bl` | number | `-1` |
| `fill_shadow_preset` | string | `""` |
| `fill_shadow_dx` | number | `0` |
| `fill_shadow_dy` | number | `6` |
| `fill_shadow_blur` | number | `14` |
| `fill_shadow_spread` | number | `0` |
| `fill_shadow_color` | string | `""` |
| `fill_border_gradient_from` | string | `""` |
| `fill_border_gradient_mid` | string | `""` |
| `fill_border_gradient_to` | string | `""` |
| `fill_border_gradient_angle` | number | `0` |
| `fill_bg_gradient_from` | string | `""` |
| `fill_bg_gradient_mid` | string | `""` |
| `fill_bg_gradient_to` | string | `""` |
| `fill_bg_gradient_angle` | number | `0` |
| `fill_opacity` | number | `-1` |
| `fill_border_beam` | boolean | `false` |
| `fill_border_beam_width` | number | `-1` |
| `fill_border_beam_glow` | number | `-1` |
| `fill_border_beam_glow_strength` | number | `-1` |
| `fill_border_beam_speed` | number | `-1` |
| `fill_border_beam_angle` | number | `0` |
| `fill_border_beam_softness` | number | `-1` |
| `fill_border_beam_beam` | number | `-1` |
| `fill_border_beam_from` | string | `""` |
| `fill_border_beam_to` | string | `""` |
| `thumb_radius_tl` | number | `-1` |
| `thumb_radius_tr` | number | `-1` |
| `thumb_radius_br` | number | `-1` |
| `thumb_radius_bl` | number | `-1` |
| `thumb_shadow_preset` | string | `""` |
| `thumb_shadow_dx` | number | `0` |
| `thumb_shadow_dy` | number | `6` |
| `thumb_shadow_blur` | number | `14` |
| `thumb_shadow_spread` | number | `0` |
| `thumb_shadow_color` | string | `""` |
| `thumb_border_gradient_from` | string | `""` |
| `thumb_border_gradient_mid` | string | `""` |
| `thumb_border_gradient_to` | string | `""` |
| `thumb_border_gradient_angle` | number | `0` |
| `thumb_bg_gradient_from` | string | `""` |
| `thumb_bg_gradient_mid` | string | `""` |
| `thumb_bg_gradient_to` | string | `""` |
| `thumb_bg_gradient_angle` | number | `0` |
| `thumb_opacity` | number | `-1` |
| `thumb_border_beam` | boolean | `false` |
| `thumb_border_beam_width` | number | `-1` |
| `thumb_border_beam_glow` | number | `-1` |
| `thumb_border_beam_glow_strength` | number | `-1` |
| `thumb_border_beam_speed` | number | `-1` |
| `thumb_border_beam_angle` | number | `0` |
| `thumb_border_beam_softness` | number | `-1` |
| `thumb_border_beam_beam` | number | `-1` |
| `thumb_border_beam_from` | string | `""` |
| `thumb_border_beam_to` | string | `""` |
| `thumb_upper_radius_tl` | number | `-1` |
| `thumb_upper_radius_tr` | number | `-1` |
| `thumb_upper_radius_br` | number | `-1` |
| `thumb_upper_radius_bl` | number | `-1` |
| `thumb_upper_shadow_preset` | string | `""` |
| `thumb_upper_shadow_dx` | number | `0` |
| `thumb_upper_shadow_dy` | number | `6` |
| `thumb_upper_shadow_blur` | number | `14` |
| `thumb_upper_shadow_spread` | number | `0` |
| `thumb_upper_shadow_color` | string | `""` |
| `thumb_upper_border_gradient_from` | string | `""` |
| `thumb_upper_border_gradient_mid` | string | `""` |
| `thumb_upper_border_gradient_to` | string | `""` |
| `thumb_upper_border_gradient_angle` | number | `0` |
| `thumb_upper_bg_gradient_from` | string | `""` |
| `thumb_upper_bg_gradient_mid` | string | `""` |
| `thumb_upper_bg_gradient_to` | string | `""` |
| `thumb_upper_bg_gradient_angle` | number | `0` |
| `thumb_upper_opacity` | number | `-1` |
| `thumb_upper_border_beam` | boolean | `false` |
| `thumb_upper_border_beam_width` | number | `-1` |
| `thumb_upper_border_beam_glow` | number | `-1` |
| `thumb_upper_border_beam_glow_strength` | number | `-1` |
| `thumb_upper_border_beam_speed` | number | `-1` |
| `thumb_upper_border_beam_angle` | number | `0` |
| `thumb_upper_border_beam_softness` | number | `-1` |
| `thumb_upper_border_beam_beam` | number | `-1` |
| `thumb_upper_border_beam_from` | string | `""` |
| `thumb_upper_border_beam_to` | string | `""` |
| `ticks_radius_tl` | number | `-1` |
| `ticks_radius_tr` | number | `-1` |
| `ticks_radius_br` | number | `-1` |
| `ticks_radius_bl` | number | `-1` |
| `ticks_shadow_preset` | string | `""` |
| `ticks_shadow_dx` | number | `0` |
| `ticks_shadow_dy` | number | `6` |
| `ticks_shadow_blur` | number | `14` |
| `ticks_shadow_spread` | number | `0` |
| `ticks_shadow_color` | string | `""` |
| `ticks_border_gradient_from` | string | `""` |
| `ticks_border_gradient_mid` | string | `""` |
| `ticks_border_gradient_to` | string | `""` |
| `ticks_border_gradient_angle` | number | `0` |
| `ticks_bg_gradient_from` | string | `""` |
| `ticks_bg_gradient_mid` | string | `""` |
| `ticks_bg_gradient_to` | string | `""` |
| `ticks_bg_gradient_angle` | number | `0` |
| `ticks_opacity` | number | `-1` |
| `ticks_border_beam` | boolean | `false` |
| `ticks_border_beam_width` | number | `-1` |
| `ticks_border_beam_glow` | number | `-1` |
| `ticks_border_beam_glow_strength` | number | `-1` |
| `ticks_border_beam_speed` | number | `-1` |
| `ticks_border_beam_angle` | number | `0` |
| `ticks_border_beam_softness` | number | `-1` |
| `ticks_border_beam_beam` | number | `-1` |
| `ticks_border_beam_from` | string | `""` |
| `ticks_border_beam_to` | string | `""` |
| `tick_labels_radius_tl` | number | `-1` |
| `tick_labels_radius_tr` | number | `-1` |
| `tick_labels_radius_br` | number | `-1` |
| `tick_labels_radius_bl` | number | `-1` |
| `tick_labels_shadow_preset` | string | `""` |
| `tick_labels_shadow_dx` | number | `0` |
| `tick_labels_shadow_dy` | number | `6` |
| `tick_labels_shadow_blur` | number | `14` |
| `tick_labels_shadow_spread` | number | `0` |
| `tick_labels_shadow_color` | string | `""` |
| `tick_labels_border_gradient_from` | string | `""` |
| `tick_labels_border_gradient_mid` | string | `""` |
| `tick_labels_border_gradient_to` | string | `""` |
| `tick_labels_border_gradient_angle` | number | `0` |
| `tick_labels_bg_gradient_from` | string | `""` |
| `tick_labels_bg_gradient_mid` | string | `""` |
| `tick_labels_bg_gradient_to` | string | `""` |
| `tick_labels_bg_gradient_angle` | number | `0` |
| `tick_labels_opacity` | number | `-1` |
| `tick_labels_border_beam` | boolean | `false` |
| `tick_labels_border_beam_width` | number | `-1` |
| `tick_labels_border_beam_glow` | number | `-1` |
| `tick_labels_border_beam_glow_strength` | number | `-1` |
| `tick_labels_border_beam_speed` | number | `-1` |
| `tick_labels_border_beam_angle` | number | `0` |
| `tick_labels_border_beam_softness` | number | `-1` |
| `tick_labels_border_beam_beam` | number | `-1` |
| `tick_labels_border_beam_from` | string | `""` |
| `tick_labels_border_beam_to` | string | `""` |
| `label_radius_tl` | number | `-1` |
| `label_radius_tr` | number | `-1` |
| `label_radius_br` | number | `-1` |
| `label_radius_bl` | number | `-1` |
| `label_shadow_preset` | string | `""` |
| `label_shadow_dx` | number | `0` |
| `label_shadow_dy` | number | `6` |
| `label_shadow_blur` | number | `14` |
| `label_shadow_spread` | number | `0` |
| `label_shadow_color` | string | `""` |
| `label_border_gradient_from` | string | `""` |
| `label_border_gradient_mid` | string | `""` |
| `label_border_gradient_to` | string | `""` |
| `label_border_gradient_angle` | number | `0` |
| `label_bg_gradient_from` | string | `""` |
| `label_bg_gradient_mid` | string | `""` |
| `label_bg_gradient_to` | string | `""` |
| `label_bg_gradient_angle` | number | `0` |
| `label_opacity` | number | `-1` |
| `label_border_beam` | boolean | `false` |
| `label_border_beam_width` | number | `-1` |
| `label_border_beam_glow` | number | `-1` |
| `label_border_beam_glow_strength` | number | `-1` |
| `label_border_beam_speed` | number | `-1` |
| `label_border_beam_angle` | number | `0` |
| `label_border_beam_softness` | number | `-1` |
| `label_border_beam_beam` | number | `-1` |
| `label_border_beam_from` | string | `""` |
| `label_border_beam_to` | string | `""` |
| `description_radius_tl` | number | `-1` |
| `description_radius_tr` | number | `-1` |
| `description_radius_br` | number | `-1` |
| `description_radius_bl` | number | `-1` |
| `description_shadow_preset` | string | `""` |
| `description_shadow_dx` | number | `0` |
| `description_shadow_dy` | number | `6` |
| `description_shadow_blur` | number | `14` |
| `description_shadow_spread` | number | `0` |
| `description_shadow_color` | string | `""` |
| `description_border_gradient_from` | string | `""` |
| `description_border_gradient_mid` | string | `""` |
| `description_border_gradient_to` | string | `""` |
| `description_border_gradient_angle` | number | `0` |
| `description_bg_gradient_from` | string | `""` |
| `description_bg_gradient_mid` | string | `""` |
| `description_bg_gradient_to` | string | `""` |
| `description_bg_gradient_angle` | number | `0` |
| `description_opacity` | number | `-1` |
| `description_border_beam` | boolean | `false` |
| `description_border_beam_width` | number | `-1` |
| `description_border_beam_glow` | number | `-1` |
| `description_border_beam_glow_strength` | number | `-1` |
| `description_border_beam_speed` | number | `-1` |
| `description_border_beam_angle` | number | `0` |
| `description_border_beam_softness` | number | `-1` |
| `description_border_beam_beam` | number | `-1` |
| `description_border_beam_from` | string | `""` |
| `description_border_beam_to` | string | `""` |
| `value_radius_tl` | number | `-1` |
| `value_radius_tr` | number | `-1` |
| `value_radius_br` | number | `-1` |
| `value_radius_bl` | number | `-1` |
| `value_shadow_preset` | string | `""` |
| `value_shadow_dx` | number | `0` |
| `value_shadow_dy` | number | `6` |
| `value_shadow_blur` | number | `14` |
| `value_shadow_spread` | number | `0` |
| `value_shadow_color` | string | `""` |
| `value_border_gradient_from` | string | `""` |
| `value_border_gradient_mid` | string | `""` |
| `value_border_gradient_to` | string | `""` |
| `value_border_gradient_angle` | number | `0` |
| `value_bg_gradient_from` | string | `""` |
| `value_bg_gradient_mid` | string | `""` |
| `value_bg_gradient_to` | string | `""` |
| `value_bg_gradient_angle` | number | `0` |
| `value_opacity` | number | `-1` |
| `value_border_beam` | boolean | `false` |
| `value_border_beam_width` | number | `-1` |
| `value_border_beam_glow` | number | `-1` |
| `value_border_beam_glow_strength` | number | `-1` |
| `value_border_beam_speed` | number | `-1` |
| `value_border_beam_angle` | number | `0` |
| `value_border_beam_softness` | number | `-1` |
| `value_border_beam_beam` | number | `-1` |
| `value_border_beam_from` | string | `""` |
| `value_border_beam_to` | string | `""` |
| `bubble_radius_tl` | number | `-1` |
| `bubble_radius_tr` | number | `-1` |
| `bubble_radius_br` | number | `-1` |
| `bubble_radius_bl` | number | `-1` |
| `bubble_shadow_preset` | string | `""` |
| `bubble_shadow_dx` | number | `0` |
| `bubble_shadow_dy` | number | `6` |
| `bubble_shadow_blur` | number | `14` |
| `bubble_shadow_spread` | number | `0` |
| `bubble_shadow_color` | string | `""` |
| `bubble_border_gradient_from` | string | `""` |
| `bubble_border_gradient_mid` | string | `""` |
| `bubble_border_gradient_to` | string | `""` |
| `bubble_border_gradient_angle` | number | `0` |
| `bubble_bg_gradient_from` | string | `""` |
| `bubble_bg_gradient_mid` | string | `""` |
| `bubble_bg_gradient_to` | string | `""` |
| `bubble_bg_gradient_angle` | number | `0` |
| `bubble_opacity` | number | `-1` |
| `bubble_border_beam` | boolean | `false` |
| `bubble_border_beam_width` | number | `-1` |
| `bubble_border_beam_glow` | number | `-1` |
| `bubble_border_beam_glow_strength` | number | `-1` |
| `bubble_border_beam_speed` | number | `-1` |
| `bubble_border_beam_angle` | number | `0` |
| `bubble_border_beam_softness` | number | `-1` |
| `bubble_border_beam_beam` | number | `-1` |
| `bubble_border_beam_from` | string | `""` |
| `bubble_border_beam_to` | string | `""` |
| `focus_ring_radius_tl` | number | `-1` |
| `focus_ring_radius_tr` | number | `-1` |
| `focus_ring_radius_br` | number | `-1` |
| `focus_ring_radius_bl` | number | `-1` |
| `focus_ring_shadow_preset` | string | `""` |
| `focus_ring_shadow_dx` | number | `0` |
| `focus_ring_shadow_dy` | number | `6` |
| `focus_ring_shadow_blur` | number | `14` |
| `focus_ring_shadow_spread` | number | `0` |
| `focus_ring_shadow_color` | string | `""` |
| `focus_ring_border_gradient_from` | string | `""` |
| `focus_ring_border_gradient_mid` | string | `""` |
| `focus_ring_border_gradient_to` | string | `""` |
| `focus_ring_border_gradient_angle` | number | `0` |
| `focus_ring_bg_gradient_from` | string | `""` |
| `focus_ring_bg_gradient_mid` | string | `""` |
| `focus_ring_bg_gradient_to` | string | `""` |
| `focus_ring_bg_gradient_angle` | number | `0` |
| `focus_ring_opacity` | number | `-1` |
| `focus_ring_border_beam` | boolean | `false` |
| `focus_ring_border_beam_width` | number | `-1` |
| `focus_ring_border_beam_glow` | number | `-1` |
| `focus_ring_border_beam_glow_strength` | number | `-1` |
| `focus_ring_border_beam_speed` | number | `-1` |
| `focus_ring_border_beam_angle` | number | `0` |
| `focus_ring_border_beam_softness` | number | `-1` |
| `focus_ring_border_beam_beam` | number | `-1` |
| `focus_ring_border_beam_from` | string | `""` |
| `focus_ring_border_beam_to` | string | `""` |

## Relacionado

- [Índice de componentes](README.md)
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
- [Color Picker](colorpicker.md) (mismo modelo de estilos por partes)
- [Guía de animaciones](../guides/animations.md)
