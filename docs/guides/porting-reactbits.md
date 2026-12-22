---
title: "Portar componentes de React Bits a BamboUI"
group: guides
order: 175
summary: "Cinco componentes reales portados de React Bits (Aurora, TiltedCard, ShinyText, CountUp, SpotlightCard): fuente, licencia MIT + Commons Clause v1.0, autoría, mapeo a primitivas BamboUI, animaciones, pruebas y showcase."
---

# Portar componentes de React Bits

Esta rama integra **cinco componentes reales** adaptados de [React Bits](https://reactbits.dev) (repositorio [DavidHDev/react-bits](https://github.com/DavidHDev/react-bits), autor **David Haz**). Los ports son reimplementaciones en C++20 sobre las primitivas de BamboUI (no copias literales de JSX/CSS); cada manifiesto `components/<id>/data/component.json` y su página documentan fuente, licencia y autoría.

## Licencia y atribución

React Bits se distribuye bajo **MIT + Commons Clause License Condition v1.0** (`LICENSE.md` del repo, Copyright (c) 2026 David Haz). La Commons Clause añade a MIT la restricción de no vender los componentes en sí (por ejemplo, como librería/plantilla empaquetada); su uso dentro de apps y productos es libre. En BamboUI:

- Cada `component.json` incluye los campos informativos `attribution`, `license` y `source` (además de la descripción), y los JSON de animación/shader inspirados incluyen `inspiration`/`attribution`.
- Cada página de componente tiene una sección de Fuente y licencia.
- El showcase y esta guía repiten la atribución.

## Los cinco componentes

| Id | Origen React Bits | Implementación en BamboUI | Animaciones / datos |
| --- | --- | --- | --- |
| `aurora` | [Aurora](https://reactbits.dev/backgrounds/aurora) (WebGL2 fragment con stops OKLCH, ruido simplex y capas) | Componente sobre `shader_surface` preset `aurora` (nuestro WGSL con ruido/cortinas y colores configurables; `color_a/b/c`, `background`, `speed`, `amplitude`, `density`, `intensity`, `pointer_follow`) | `enter → global/enter/fade_up`; preset JSON con `paint_hz`/`resolution_scale` |
| `tilted_card` | [TiltedCard](https://reactbits.dev/components/tilted-card) (spring de tilt 3D, glare, sombra, flip) | Tarjeta con `Style::anim_rotate_x/y`, `anim_perspective_px`, `anim_scale`, `anim_translate_z` reales en el renderer; glare radial sobre `Gradient`; `Signal` + `bind_style` para actualizar sin rebuild; hover `on_hover_move/leave` | `press → global/click/tap_pop`, `enter → global/enter/pop_in` |
| `shiny_text` | [ShinyText](https://reactbits.dev/text-animations/shiny-text) | Texto con `Style::text_gradient` (relleno de glifos por gradiente vía storage buffer de gradientes en `text.wgsl`); el clip CSS v2 `shiny_text/loop/shine` anima `background-image` (gradiente lineal) por frame sin rebuild | Clip propio `shiny_text/loop/shine` (schema 2, loop 2.4s) enlazado por rol `loop` |
| `count_up` | [CountUp](https://reactbits.dev/text-animations/count-up) (formato, compacto, easing, roll) | Contador con formato (prefijo/sufijo/separador/decimales/compacto K/M/B/T), easing desde `anim::TimingFunction` (`out_cubic`, `expo`, `spring`, `linear`, CSS `parse_timing_function`), estado `Signal<double>` + `bind_text` retenido y temporizador `Ui::schedule_after` a 60 Hz | `enter → global/enter/fade_up`; easing data-driven por prop string |
| `spotlight_card` | [SpotlightCard](https://reactbits.dev/components/spotlight-card) (luz radial que sigue el puntero, borde/glow) | Tarjeta con gradiente radial SDF (`Gradient` radial de 3 paradas) movido por `Signal` + `bind_style`; hover callbacks actualizan posición/presencia; halo/glare y borde del tema | `enter → global/enter/fade_up`, `click → global/css/ripple_expand` |

### Qué se adaptó (no copia literal)

- **Aurora**: en vez de portar el shader WebGL2 con OKLCH exacto, se creó un preset WGSL propio (`shaders/surfaces/aurora.wgsl`) con la misma idea visual (cortinas de aurora por ruido + 3 colores + blend) y uniforms equivalentes en espíritu (`color_a/b/c`, `speed`, `amplitude`, `density`, `intensity`). Se documenta la inspiración y la licencia.
- **TiltedCard**: se mantiene el gesto (tilt según puntero, escala/lift en hover, glare que sigue al puntero), usando el sistema 3D del renderer y bindings retenidos; no se portan flips con contenido trasero/giroscopio ni la física de spring por frame (el tilt sigue al puntero directamente y el `click` usa el clip de pulso global).
- **ShinyText**: en lugar de background-clip:text con CSS en DOM, se añadió relleno de glifos por gradiente en `shaders/text.wgsl` y un `Gradient` animado por el runtime CSS schema 2 (`background-image`). El clip fija la paleta gris/blanco; las props `color`/`shine_color` aplican al modo estático y al gradiente inicial.
- **CountUp**: se conserva el formato y el easing data-driven, pero el motor de animación es el `TimingFunction` de BamboUI y el valor se actualiza con un `Signal` + `bind_text`; no se implementa el modo "roll" de columnas ni `format: compact` con redondeo automático de decimales más allá de `decimals` explícito.
- **SpotlightCard**: luz radial 2D con gradiente SDF y bindings retenidos; no se portan el `shape: "beam"` superior ni el grano SVG, pero se conserva la intensidad/presencia y el borde del tema.

## Uso por registro y por API tipada

```cpp
#include <bamboo/components/aurora/AuroraApi.hpp>
#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
#include <bamboo/components/count_up/CountUpApi.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardApi.hpp>

// Registro genérico (defaults del manifiesto + wiring de animaciones):
Element aurora_el = ui.components().create("aurora", ui,
    Props{}.set("width", 300.0).set("height", 160.0).set("speed", 1.2));

// API tipada (estado/reactividad accesible):
auto tilted = tiltedcard::build_with_state({.width = 280, .height = 160});
tilted.state->move(x, y, 280, 160); // o lo hacen los callbacks de hover
auto spot = spotlightcard::build_with_state({.width = 280, .height = 160});
Element shiny = shinytext::build({.text = "Shiny", .size = 28}, &ui);
Element count = countup::build({.name = "kpi", .from = 0, .to = 12345,
                                .prefix = "$", .easing = "out_cubic"}, ui);
```

## Pruebas y verificación visual

- `tests/ported_components_test.cpp` (`ctest -R ported_components`) verifica registro/manifiestos, atribución/licencia/source en los JSON, bindings de animación, clip `shiny_text/loop/shine`, estado determinista de Tilted/Spotlight/CountUp, gradiente de texto y builds tipados.
- `examples/gpu_showcase` muestra los cinco componentes junto a los módulos GPU; capturas en `examples/gpu_showcase/screenshots/`.

## Cómo portar otro componente

1. Identifica la fuente y su licencia; añade `attribution`, `license` y `source` al `component.json` y crea su página con la sección de Fuente y licencia.
2. Mapea el comportamiento a primitivas reales: `shader_surface` para fondos WGSL, `scene3d` para 3D, `canvas` para vectores, `Effects` para blur/glow/post, `Signal` + `bind_*` para interacción sin rebuild, `anim`/clips JSON para movimiento.
3. Separa `data/ api/ syntax/ logic/ ui/`; deja la lógica pura en `logic/` (testeable sin GPU) y la UI en `ui/`.
4. Añade pruebas en `tests/` y una demo en el showcase; evita hardcodear colores (usa `Theme::current()` y tokens) y tamaños (props por manifiesto).

## Límites honestos

- Los ports no son 1:1 pixel-perfect de los componentes React/CSS; priorizan comportamiento, integración con el framework y atribución correcta.
- El clip de ShinyText usa una paleta fija gris/blanco; para otros colores animados se puede añadir otro clip JSON o usar `text_gradient` estático con las props.
- CountUp en modo live usa `Ui::schedule_after`; en hosts headless sin temporizadores muestra el valor final/fijo y debe testearse/controlarse por `value` o por la lógica `CountUpState`.
