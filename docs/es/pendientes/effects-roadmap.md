---
title: "Efectos de apps: qué añadir a BamboUI"
group: pendientes
order: 30
summary: "Investigación de los efectos visuales más usados en apps (materiales/vibrancy, grano, shimmer, sombras internas, glow, bordes animados, mallas, tilt, confetti) y plan priorizado para BamboUI: qué encaja en el renderer, qué es componente y en qué orden."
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

> 🌐 [Read in English](../../en/pendientes/effects-roadmap.md)

# Efectos de apps: qué añadir a BamboUI

> **Estado:** plan de investigación. **Vibrancy, grano/dithering y border beam
> ya están implementados** (`EffectKind::Vibrancy`, `Grain`, `BorderBeam`, sus
> elementos y componente `effects`); el resto sigue pendiente.

## Lo que BamboUI ya tiene

| Pieza | Dónde | Qué cubre |
| --- | --- | --- |
| **Blur de fondo** | `EffectKind::Blur` + `src/render/effects/blur` | Backdrop gaussiano con mip chain, máscara vertical, `surface` (color del host) |
| **Liquid glass** | `EffectKind::LiquidGlass` | Lente completa: refracción, dispersión, fresnel, rim, caustic, sombra, cursor light |
| **Sombras** | `ShadowStack` (hasta 4 capas) | Dirección, blur, spread por eje, intensidad, opacidad; solo **exteriores** |
| **Gradiente** | `Style::gradient` | Lineal con ángulo y dos stops; **no radial ni cónico** |
| **Formas** | `ShapePaint` | Rect, círculo, línea, polígono y freeform con SDF |
| **Animación** | `anim_offset`, `anim_scale`, hover, timers, springs en componentes | Movimiento de pintura, no de layout |

Eso deja tres huecos claros: **materiales** (color sobre el backdrop), **textura/ruido**, y **efectos de luz** (glow, sheen, bordes).

## Qué usan las apps (2025–2026)

- **Apple (iOS 26 / visionOS)**: *Liquid Glass* con refracción, dispersión y **specular highlights**; materiales con **vibrancy** (blur + saturación + tinte), y *scroll edge effect* (blur progresivo en el borde).
- **Windows 11**: **Mica** y **Acrylic**: blur + tinte + **ruido**; Mica toma el color del fondo del escritorio.
- **Arc / Linear / Raycast**: **grano** sutil, gradientes malla/aurora, **shimmer** en el logo/botones, glow.
- **Vercel / Linear / Resend**: **spotlight card** (glow radial que sigue al cursor) y bordes iluminados.
- **Apps de IA (ChatGPT, Claude, Copilot)**: **border beam** (luz cónica recorriendo el borde mientras genera), shimmer y caret de streaming.
- **Instagram / YouTube / LinkedIn / Netflix**: **skeleton + shimmer**; **BlurHash** para placeholders de imagen.
- **Material 3 Expressive**: **ripple**, springs, cambios de forma y color.
- **Duolingo / Notion**: **confetti** y micro-interacciones de recompensa.
- **Spotify**: **duotone/halftone** en imagen de marca y Wrapped.
- **Landing pages**: **3D tilt/parallax** y **magnetic buttons**.

## Candidatos y encaje

Escala: **S** < 1 día, **M** 2–4 días, **L** más. Prioridad: **P0** siguiente, **P1** después, **P2** nicho.

| # | Efecto | Visto en | Qué aporta | Encaje en BamboUI | Esfuerzo | Prioridad |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | **Vibrancy / materiales** | Apple, Windows | Blur + saturación/brillo/contraste + tinte; “material” listo | **Hecho:** `EffectKind::Vibrancy` reusa el blur y compone con `fs_vibrancy`; API y registro | S | **Hecho** |
| 2 | **Grano / noise + dithering** | Arc, Linear, Windows | Textura fina y elimina el banding de gradientes | **Hecho:** `EffectKind::Grain` post-contenido + `grain.wgsl` + API y registro | S | **Hecho** |
| 3 | **Shimmer / skeleton** | Instagram, YouTube, IA | Barrido de luz sobre placeholders y botones “generando” | Gradiente animado (ángulo/offset) sobre el nodo; timer del host | S–M | **P0** |
| 4 | **Borde degradado / border beam** | Apps de IA, Linear | Borde cónico animado + glow; el look “IA 2025” | **Hecho:** `EffectKind::BorderBeam` + shader de anillo/glow, sin captura; API y registro | M | **Hecho** |
| 5 | **Inner shadow / inset** | Neumorfismo, clay, inputs | Profundidad hacia dentro, campos hundidos, botones pulsados | Extender el shader SDF del rect (sombra interior con offset/blur) | M | **P1** |
| 6 | **Glow / bloom** | Gaming, focus rings, IA | Halo emisivo alrededor de un nodo o texto | Blur de la silueta/alfa + composición aditiva; los mips ya existen | M | **P1** |
| 7 | **Edge fade / blur progresivo** | iOS 26, listas, headers | El contenido se desvanece o desenfoca hacia el borde | Generalizar la máscara del blur a gradiente multi-stop (lineal/radial) | S | **P1** |
| 8 | **Spotlight / sheen** | Vercel, Linear, Resend | Luz radial que sigue al cursor sobre una card | Ya hay `Frame::pointer` y la luz del liquid glass; extraer un “sheen” genérico | S–M | **P1** |
| 9 | **Malla / aurora gradients** | Stripe, Linear, Arc | Fondos con varios focos de color que derivan | Shader de gradiente multipunto + grano; animar el offset | M | **P1** |
| 10 | **Ripple / press** | Material 3 | Onda al tocar; feedback táctil | Componente/animación sobre el nodo; círculo SDF escalando | S | **P1** |
| 11 | **3D tilt / parallax** | Cards, landings | Rotación leve siguiendo el puntero + glare | Necesita **rotación en pintura** (hoy solo offset/scale) | M–L | **P2** |
| 12 | **Gooey / metaballs** | Menús móviles, blobs | Gotas que se fusionan; el reference de liquid glass lo tiene | Efecto aparte sobre SDFs; los blobs del kit no se portaron | M | **P2** |
| 13 | **Confetti / partículas** | Duolingo, Notion | Recompensa y celebración | Componente/animación, no efecto de renderer | S | **P2** |
| 14 | **Duotone / halftone** | Spotify | Filtro de imagen de dos tintas / tramado | Shader de imagen (tinte + umbral de luminancia) | M | **P2** |
| 15 | **BlurHash / placeholder** | Instagram, Wolt | Imagen borrosa mientras carga | Decodificar el hash a textura pequeña + blur | M | **P2** |
| 16 | **Vignette / color grading** | Cine, fotos | Oscurecer bordes, LUT de color | Post-proceso fullscreen opcional | M | **P2** |
| 17 | **Chromatic aberration** | Glass, glitch | Franjas RGB en los bordes | Ya está la dispersión del glass; falta como post genérico | S–M | **P2** |
| 18 | **Motion blur / DOF / bokeh** | Transiciones, fotos | Desenfoque de movimiento o profundidad | Requiere historial temporal o mapa de profundidad | L | **P2** |
| 19 | **CRT / scanlines / glitch** | Estética retro | Líneas, desplazamiento, ruido | Post shader; nicho | S | **P2** |
| 20 | **Neumorfismo / clay** | 2019–2025 | Combinación de sombra interna + externa | No es un efecto nuevo: presets sobre #5 y las sombras actuales | S | **P2** |

## Orden recomendado

**Ahora (P0):**

1. **Vibrancy/materials** — es el mayor salto visual con el menor código: el blur ya tiene backdrop y máscara; falta saturación, brillo, contraste y tinte.
2. **Grano + dithering** — barato, arregla el banding de los gradientes y da la textura de Arc/Linear.
3. **Shimmer/skeleton** — se usa en todas las apps y valida el gradiente animado.
4. **Border beam** — el efecto “IA” más reconocible; obliga a tener gradiente cónico y máscara de borde, piezas reutilizables.

**Después (P1):** inner shadow, glow, edge fade, spotlight/sheen, mesh gradients, ripple.

**Nicho (P2):** tilt 3D, gooey, confetti, duotone/halftone, BlurHash, vignette, aberración, motion blur, CRT.

## Decisiones de arquitectura

- **Un solo efecto por nodo se queda corto.** El look moderno combina blur + tinte + grano + borde + glow. Conviene un **`Material`/effect stack** en `Style` (lista corta de 3–4 capas) en vez de un `EffectKind` por cada efecto nuevo. El pase de backdrop ya es genérico; el stack solo encadena parámetros.
- **La matriz de color es la pieza compartida**: vibrancy, duotone, grayscale y color grading son la misma operación (saturación, contraste, tinte). Implementarla una vez.
- **Ruido con dithering** antes de cualquier cuantización; opacidad y escala por nodo y una versión fullscreen para fondos.
- **Máscaras de gradiente** (lineal/radial, multi-stop) reemplazan la máscara vertical actual del blur y sirven para edge fade, shimmer y spotlight.
- **Gradiente cónico + máscara SDF del borde** habilita border beam, bordes degradados y focus rings.
- **Inner shadow** va en el shader del rect (inset), no como nodo aparte; así respeta radios y clip.
- **Glow/bloom** puede reusar el mip chain del backdrop o un blur de alfa propio; composición aditiva.
- **Tilt 3D** requiere transformación de pintura (rotación) y decidir si el hit-testing la sigue; es el cambio más estructural de la lista.
- **Ripple, confetti, shimmer de contenido y typewriter** son componentes/animaciones, no efectos del renderer: no deben inflar `EffectKind`.

## Fuentes

- Apple Materials / Vibrancy: <https://developer.apple.com/design/human-interface-guidelines/materials>
- iOS 26 Liquid Glass (specular, dispersión): <https://github.com/aryankholqi/liquid-glass-showcase>
- Windows materials (Mica/Acrylic): <https://learn.microsoft.com/en-us/windows/apps/design/signature-experiences/materials>
- Material 3 Expressive: <https://m3.material.io/blog/building-with-m3-expressive>
- Shimmer/skeleton: <https://medium.com/@ramadan123sayed/building-a-production-ready-shimmer-loading-effect-in-jetpack-compose-skeleton-screens-animated-5bc0d2e3984a>
- Spotlight card (Vercel/Linear/Resend): <https://uitweak.com/gallery/spotlight-card>
- Border beam (apps de IA): <https://ai-patterns.app/patterns/effects/border-beam>
- 3D tilt: <https://motion.dev/examples/js-tilt-card>
- Confetti (Duolingo/Notion): <https://dev.to/dangote/making-react-apps-delightful-with-confetti-effects-1ag5>
- BlurHash: <https://blurha.sh/>
- Duotone/halftone (Spotify): <https://befunky.com/learn/halftone-duotone>