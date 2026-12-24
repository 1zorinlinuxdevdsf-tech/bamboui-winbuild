---
title: "Liquid glass (efecto)"
group: pendientes
order: 10
summary: "Efecto de cristal con refracción real (liquid glass) como un EffectKind más: técnica del kit de referencia, encaje en las barreras de backdrop, API implementada y fases que quedan."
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

> 🌐 [Read in English](../../en/pendientes/liquid-glass.md)

# Liquid glass

> **Estado:** implementado en `master`. `EffectKind::LiquidGlass`, `LiquidGlass`
> en `style.hpp`, `Element::liquid_glass` y `effects::liquid_glass`; el shader es
> el port línea a línea del camino de una lente de la referencia, con mips reales
> (servicio de backdrop), superficie exacta del paint, mirror del entorno, luz de
> cursor, sombra y transición en hover. Verificado contra la demo del botón claro
> del kit renderizada en Chromium headless a la misma escala (ver la card de
> `bamboo_text_example`). Pendiente: cohesión entre lentes, gotas/blobs, bends
> `radial`/`bezel`, luz de pulsación y glow; SDF de formas no rectangulares;
> frost pre-pass para cristales muy grandes.

Efecto de cristal con **refracción real** (no solo blur): el fondo se deforma, se
magnifica en el centro, se dobla en el borde, separa colores y se tiñe, manteniendo
la forma del nodo (radios, clip, formas). La referencia visual es
<https://liquidglass.onemorethink.dev/>; su implementación es open source (MIT):
<https://github.com/bilalgursen/liquid-glass>.

## Cómo lo hace el kit de referencia

Es React + WebGL2, no un filtro CSS. Un solo canvas dibuja todos los "hosts" de
cristal de la página:

- **Dos texturas por host**: `uBack` (la página detrás, con mipmaps para el blur) y
  `uFront` (el contenido del propio host).
- **Un shader por host** con la forma en SDF y el aspecto óptico. El contenido se
  dibuja aparte y el shader compone el cristal con el fondo.
- **Passes**: copia del backdrop a textura + `generateMipmap`; para frosts grandes,
  un pre-pass a baja resolución (`FROST_PASS`); el shader principal dibuja un quad
  con scissor al rect del host. `BACK_SKIP` baja niveles de mip para el fondo.
- **Componentes** (`GlassButton`, `GlassInput`, `GlassCard`, etc.) solo aportan
  layout y un `GlassLayer` como primer hijo; el motor lee los `data-glass-*` y
  dibuja. El material es `clear` o `tinted`, con `tint` y `blur` como props.

### Núcleo óptico (lo que importa copiar)

1. **SDF de la forma**: `roundRect` con radio por esquina; `melt` (smooth-union)
   para unir gotas/blob. De ahí salen `dist`, `edge = 1 - smoothstep(0, bevel, -dist)`
   y `dir = normalize(grad(dist))`.
2. **Altura y normal del bisel**: un campo de altura `height(local, bevel)`;
   `normal = normalize(vec3(-grad * 42 * scale, 1))`. Alimenta fresnel, rim y luces.
3. **Refracción**:
   - `magnified = local / (uMag * h + 1.0)` — zoom del centro.
   - `bend = -dir * refract * pow(edge, bendCurve)` — el borde dobla hacia dentro.
   - `split = dispersion * 0.35 * (1 - own)` — separación cromática.
   - `lod = mix(blurCenter, blurEdge, pow(edge, 1.3))` — más blur en el borde.
   - `bent(p, bend, split, lod)` muestrea el backdrop **tres veces** (R, G, B con
     offsets distintos) usando `textureLod`.
4. **Frost**: 32 taps en espiral de ángulo dorado, con peso gaussiano y mip LOD
   proporcional a sigma (`frosted(p, sigma)`).
5. **Bezel** (variante "Glisse", MIT): `x = clamp(-dist / bevel)`,
   `pull = bevel.y * (1 - sqrt((2 - x) * x))`,
   `base = centro + local/zoom - way * pull`, `spread = way * pull * split`.
6. **Acabado**: tinte, saturación, fresnel, rim/rim shine, caustic, sombra, glow.
7. **Futuro, fuera de v1**: cohesión/melting entre lentes vecinas, gotas/droplets,
   sweep de página.

## Nuestro sistema actual (lo que ya hay)

- `Style::Effect` (`include/bamboo/ui/style.hpp`): `EffectKind { None, Blur }`,
  `blur`, `mask_top`, `mask_bottom`. Es una propiedad de **cualquier** `Element`,
  no de un componente.
- `BlurOp` (`src/render/renderer.hpp`): la barrera de backdrop registrada durante
  el paint, con `rect` recortado por clip, `node` (box lógico), `radius` por
  esquina, `sigma`, máscara y los conteos de instancias previas (rects, glyphs,
  images, rasters, tris).
- `execute_effect_op` (`src/render/effects/effect_backend.cpp`) despacha por
  `EffectKind` a una carpeta propia (`blur/`). El comentario del archivo ya define
  la regla de extensión: **nuevo `EffectKind` + `execute_*_op` en su carpeta + un
  case**.
- El blur actual: copia la región con padding, pirámide dual-filter/box, caché por
  frame + parámetros, y compone con `m_composite_layout` (globals de 80 B +
  textura + sampler) aplicando máscara y radios.
- El barrier corta el grupo de dibujo: todo lo pintado antes es el backdrop; el
  nodo y sus hijos se pintan **después** del efecto.

## Cómo encaja liquid glass

No hace falta tocar el motor de barreras. Se añade un efecto más:

1. **`EffectKind::LiquidGlass`** y un `struct LiquidGlass` dentro de `Effect`
   (parámetros abajo). `enabled()` pasa a mirar también este kind.
2. **`BlurOp`** se amplía (o se renombra a `EffectOp`) con el struct de parámetros.
   `rect`, `node`, `radius` y la máscara ya están; el shader necesita `node` para
   la SDF y `radius` para las esquinas.
3. **`src/render/effects/liquid_glass/`**: `liquid_glass_effect.cpp` +
   `liquid_glass.wgsl`, con `execute_liquid_glass_op`. Un case en
   `effect_backend.cpp`. Cero hardcode en `renderer.cpp`.
4. **Shader**: mismo patrón que el blur: copiar el backdrop (con padding) a un
   target temporal, ejecutar el shader de cristal y componer de vuelta al scene.
   El shader evalúa la SDF del rect+radios, calcula normal/bisel, muestrea el
   backdrop con refracción/dispersión y escribe el cristal con blend.
5. **Reutilizar**: `BlurTarget`/pirámide para el fondo cuando `blur > 0`;
   `effect_param_slot()` o un buffer de params propio para los uniforms;
   `m_composite_layout` como base (añadir un bind group de params si no cabe en
   80 B).
6. **Caché**: la clave actual (frame + rect + radios + sigma + máscara + op
   anterior) se amplía con todos los parámetros del cristal. Si el backdrop
   cambia (scroll, animación), la clave ya cambia por frame.

## API propuesta

```cpp
namespace bamboo::effects {

struct LiquidGlass {
    // Óptica
    float refraction = 1.0f;   // intensidad del bend en el borde
    float magnify = 0.0f;      // zoom del centro (0 = sin zoom)
    float dispersion = 0.12f;  // separación cromática en el borde
    float bend_curve = 1.6f;   // caída del bend hacia dentro
    float bevel = 0.0f;        // 0 = bend de borde; >0 = ancho del bisel (modo bezel)
    // Material
    float blur = 0.0f;         // frost (sigma en px); 0 = cristal nítido
    float tint = 0.6f;         // 0..1 cuánto tapa el tinte
    Color tint_color = colors::white;
    float saturation = 1.0f;
    // Luz y acabado
    float rim = 1.0f;
    float fresnel = 1.0f;
    float light = 1.0f;
    float light_angle = 315.0f; // luz desde arriba-izquierda
    // Máscara (misma semántica que blur)
    float mask_top = 0.0f;
    float mask_bottom = 1.0f;
};

// Adjunta el efecto a cualquier Element; no crea un componente.
Element& liquid_glass(Element& element, const LiquidGlass& params = {});

} // namespace bamboo::effects
```

- Props del manifiesto `effects`: `kind = "liquid_glass"`, `refraction`,
  `magnify`, `dispersion`, `bevel`, `blur`, `tint`, `tint_color`, `saturation`,
  `rim`, `fresnel`. Defaults en el manifiesto, no en el código.
- La API tipada (`effects::liquid_glass`) es la vía para callbacks/animación; el
  registro es la vía declarativa.

## Compatibilidad con containers, formas, botones e inputs

- **Containers**: cualquier `Element` puede llevar el efecto; es una propiedad de
  `Style`, no un componente. `panel`, `card`, `resize`, `scroll` etc. funcionan
  igual.
- **Formas**: v1 usa rect + radios por esquina (lo que ya llevan `BlurOp`). v2
  añade `ShapeKind` (rect/línea/polígono/elipse) al op y evalúa la misma SDF en
  WGSL; mientras no exista, el efecto se recorta al box.
- **Botones e inputs**: el efecto se aplica al nodo; el `bg` del nodo debe ser
  translúcido (o el cristal define el fondo) y el contenido (texto/icono) se pinta
  encima, como en el blur actual. La integración por componente es un prop
  `material` (`clear`/`tinted`) + `tint` que configura el efecto, sin hardcodear
  el componente en el renderer.
- **Capas/overlays**: el barrier ya funciona en cualquier `index`; el cristal se
  ejecuta en el grupo correspondiente.
- **Clip y rounded**: `rect` recortado y `radius` ya viajan en el op; el shader
  debe usarlos para la SDF y la máscara.

## Fases

0. **Prototipo visual offline**: shader WGSL aislado contra una textura de prueba
   (sin integrar), calibrar `refraction`, `magnify`, `dispersion`, `bevel`,
   `blur` y el tinte.
1. **Infraestructura**: `EffectKind`, struct, op, carpeta, pipeline, shader base
   (SDF rect+radios, refracción + blur LOD), API y manifiesto.
2. **Óptica**: normal/bisel, fresnel, rim, dispersión, tinte/saturación,
   highlight; comparación lado a lado con la referencia.
3. **Formas**: SDF poligonal/elipse, clip, superellipse, bordes por lado.
4. **Componentes**: `button`, `input`, `card`, `panel` con `material`/`tint`;
   ejemplos en `examples/text`.
5. **Rendimiento**: caché, downscale, frost pass, presupuesto GPU y benchmarks
   (`frame`, `idle`, startup) en la iGPU.
6. **Docs y tests**: `docs/es/components/effects.md`, tests headless/PNG y
   comparación visual.

## Riesgos y decisiones

- **Coste en iGPU (HD 2500)**: el shader con 3 muestras + blur es caro. Usar
  blur cache/pirámide, LOD y limitar taps; medir antes de generalizar.
- **Samplear y escribir el scene**: no se puede en el mismo pass. Copiar a un
  target temporal (patrón del blur) y componer; el padding debe cubrir el
  desplazamiento máximo de la refracción.
- **Tamaño de `Effect`/`BlurOp`**: añadir ~40 B por nodo/op; aceptable, pero
  medir el impacto en el árbol y en la memoria.
- **Legibilidad**: la dispersión y el tinte pueden bajar el contraste; límites
  por defecto y aviso en docs.
- **Formas no rectangulares**: sin SDF compartida, el efecto se recorta al box;
  documentarlo hasta la fase 3.
- **Fuera de v1**: cohesión/melting, gotas, sweep, `uFront` (refractar el
  contenido del propio nodo). Se pueden añadir después sin cambiar la API base.

## Criterios de aceptación

- Un `button`, un `input`, una `card` y un container con `liquid_glass` se ven
  con refracción y blur, sin código específico del componente en el renderer.
- Funciona con `rounded`, `clip`, `index`, scroll y overlays.
- Sin regresiones en `frame` p95 ni en startup; el coste del efecto queda medido.
- Tests y documentación actualizados.

## Referencias

- Demo: <https://liquidglass.onemorethink.dev/>
- Código (MIT): <https://github.com/bilalgursen/liquid-glass>
- Bezel: Glisse (<https://github.com/0kzh/glisse>, MIT)
- Nuestro sistema: `docs/es/components/effects.md`, `include/bamboo/ui/style.hpp`,
  `src/render/effects/`, `src/render/renderer.hpp` (`BlurOp`).