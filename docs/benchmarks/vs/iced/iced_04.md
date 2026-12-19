---
title: "BamboUI vs iced — árbol profundo (v4, retenido automático)"
group: benchmarks
order: 32
summary: "Comparativa v4 del árbol profundo 383 nodos con el camino retenido automático por defecto de BamboUI (bindings vivos + layout estable, sin set_paint_update/request_paint manual) frente a iced sin tocar. Incluye el modo legacy de rebuild dinámico para A/B y la comparación honesta de escena."
---

# BamboUI vs iced — árbol profundo (v4)

Esta página es la continuación v4 de
[BamboUI vs iced — árbol profundo (v3)](iced_03.md). La diferencia central:
en BamboUI el **camino por defecto ya es automático**. La app del benchmark ya
no llama a `set_paint_update()` ni a `request_paint()`, no usa
`BENCH_PAINT_ONLY` ni claves/ramas especiales dentro de `src/`: declara
bindings vivos (`bind_text` / `bind_bounds`) sobre una `Signal<uint64_t>` de
tick y deja que el motor retenido clasifique y repinte solo el daño.

> Fecha de la corrida: 19 de diciembre de 2026. Rama
> `feat/paint-only-default` (commit `24af8ed` + docs). Cifras relativas a
> esta máquina y sesión X11; los datos crudos están en
> `/tmp/opencode/bench_deep_v4_results.json`,
> `/tmp/opencode/bench_final_auto.json` y
> `/tmp/opencode/bench_baseline/results.json`. La página v3 y sus JSON
> históricos no se han tocado.

## Resumen ejecutivo

| Aspecto | BamboUI automatic v4 | iced (mismo binario v3) | Lectura |
| --- | ---: | ---: | --- |
| Spawn → ventana visible (mediana, 3 arranques) | **274,0 ms** (228,9–274,9) | 542,4 ms (540,8–598,6) | BamboUI ~2× más rápido |
| Primer render reportado (mediana) | **30,3 ms** (26,6–35,6) | 135,3 ms (124,6–140,9) | ~4,5× más rápido |
| CPU hasta ventana visible (mediana) | **0,12 s** | 0,41 s | ~3,4× menos |
| CPU animando 60 Hz (2 muestras de 5 s) | 16,0 % / 14,8 % | 13,0 % / 13,8 % | Empate cercano; iced algo menor |
| Traza 12 s a 60 Hz (mediana) | 16,0 % (rango 14–17) | 12,0 % (rango 11–13) | iced ~25 % menos |
| CPU en reposo (`BENCH_ANIM=0`, 2 muestras) | 0,2 % / 0,2 % | 0,0 % / 0,0 % | Ambos event-driven |
| RSS animada | **43,9 MiB** (43904 kB) | 127,4 MiB (130500 kB) | BamboUI ~2,9× menos |
| PSS animada | **25,3 MiB** (25274 kB) | 79,7 MiB (81655 kB) | BamboUI ~3,2× menos |
| RSS en reposo | **36,6 MiB** (37436 kB) | 127,5 MiB (130528 kB) | ~3,5× menos |
| Hilos (reposo / animación) | 8 / 8 | 12 / 11–12 | — |
| FPS sostenidos (BamboUI, `BENCH_FPS=1`) | ~59,8 fps en régimen | 60,0 fps de v3 (no re-medido) | 60 Hz estables |

## Qué cambió en BamboUI

- **Camino por defecto sin opt-in:** el build crea la escena con layout estable
  y adjunta bindings de texto/bounds a la señal de tick. En cada tick el timer
  hace `tick.set(frame)` y el `BindingEngine` actualiza 4 textos activos, 32
  anchos de barra y el pill de cabecera en sitio. El renderer recibe un
  `DamageHint` explícito; no hay build ni layout por tick.
- **Escena estable:** los gaps y pesos `grow` ya no cambian cada tick en el
  modo por defecto (el layout no tiene sentido rehacerlo 60 veces por segundo
  para una animación que es de pintura/progreso). Las barras de progreso, los
  textos activos y el pill sí cambian todos los ticks. El modo legacy
  `BENCH_LEGACY_REBUILD=1` restaura el rebuild dinámico de v3 (gaps/pesos
  cambiando y `request_repaint()` por tick) para A/B.
- **Sin lógica de benchmark en el core:** `src/` solo conoce bindings,
  clasificación paint/layout/structural/global, layout incremental y daño; no
  hay nombres de escena ni variables `BENCH_*` dentro de `src/`.

### A/B interno (misma sesión, BamboUI)

Muestras de 5–6 s tras 2,5 s de asentamiento; CPU % de un núcleo para todo el
proceso (incluye hilos del driver). Datos en `/tmp/opencode/bench_final_auto.json`.

| Modo BamboUI | Random bench (276 nodos) | Deep tree (391 nodos) |
| --- | ---: | ---: |
| **Default automático (bindings retenidos)** | **14,0–14,2 %** | **14,8–15,3 %** |
| Default con `BAMBOO_PARTIAL=0` (full redraw) | 14,2 % | 15,8 % |
| `BENCH_LEGACY_REBUILD=1` (rebuild por tick) | 24,0 % | 31,6 % |
| Reposo `BENCH_ANIM=0` | 0,0 % | 0,2 % |

Referencia de la sesión previa (master antes de la rama, misma máquina):
random con paint-only manual 12,2 %, deep rebuild normal 26,0 %, deep con
`BENCH_PAINT_ONLY=1` estático 13,6 %. La v4 automática queda en la misma
liga que el opt-in manual de deep (~15 % vs 13,6 %, con carga de fondo
levemente distinta) y muy por debajo del rebuild de deep (~26–32 %). El random
automático queda en ~14 % frente al ~12 % del opt-in manual histórico.

## Escena y honestidad de la comparación

- **BamboUI v4** renderiza la misma jerarquía de 383 elementos (391 nodos con
  la raíz interna), mismos colores, textos, barras y datos deterministas
  semilla `0x5EED1234`. La animación por tick actualiza textos de 4 hojas
  activas, las 32 barras de progreso y el pill de frame mediante bindings; los
  gaps/pesos quedan fijos (layout estable).
- **iced** es el binario existente de v3 sin modificar: reconstruye su árbol de
  widgets y aplica diff con gaps/pesos dinámicos cada tick. Por tanto **no es
  la misma carga de layout** que el default v4 de BamboUI; para una comparación
  de carga idéntica está el modo legacy de BamboUI
  (`BENCH_LEGACY_REBUILD=1`, 31,6 % en esta sesión frente al 27,5 % histórico
  v3; iced 12–13 %).
- El benchmark rival no se tocó; el script v4 reutiliza el binario iced de v3
  y guarda sus datos en un JSON nuevo, sin sobrescribir los históricos.

## Entorno de pruebas

| Componente | Detalle |
| --- | --- |
| CPU | Intel Core i3-3240 @ 3.40 GHz (4 hilos) |
| GPU | Intel HD Graphics 2500 (Ivy Bridge), Mesa `hasvk` en BamboUI; OpenGL 4.2 hardware en iced |
| Sesión | X11 `DISPLAY=:1`, Mutter, 1920×1080 |
| Compilador | gcc 13.3.0, CMake Release (`-O3`) |
| Carga de fondo | escritorio activo (loadavg ≈ 2,3–3,4 durante las medidas); las cifras absolutas de CPU varían con la carga |

## Reproducir

```bash
cd /home/julian/Documentos/Proyectos/BamboUI
cmake --build build --target bamboo_deep_tree_bench_example bamboo_random_bench_example -j"$(nproc)"

# Default automático (bindings retenidos, sin opt-in manual)
BENCH_ANIM=1 BENCH_FPS=1 ./build/bamboo_deep_tree_bench_example
BENCH_ANIM=1 ./build/bamboo_random_bench_example

# A/B legacy rebuild dinámico (v3)
BENCH_ANIM=1 BENCH_LEGACY_REBUILD=1 ./build/bamboo_deep_tree_bench_example
BENCH_ANIM=1 BENCH_LEGACY_REBUILD=1 ./build/bamboo_random_bench_example

# Verificación de caminos
BAMBOO_REBUILD_TRACE=1 BENCH_ANIM=1 ./build/bamboo_deep_tree_bench_example
BAMBOO_UPDATE_TRACE=1 BENCH_ANIM=1 ./build/bamboo_deep_tree_bench_example
BAMBOO_PARTIAL=0 BENCH_ANIM=1 ./build/bamboo_deep_tree_bench_example

# Comparativa v4 (secuencial, escribe JSON nuevo)
cp /tmp/opencode/bench_deep_iced.py /tmp/opencode/bench_deep_v4.py
# en la copia: out = "/tmp/opencode/bench_deep_v4_results.json"
STARTUP_RUNS=3 python3 /tmp/opencode/bench_deep_v4.py
```

## Ver también

- [BamboUI vs iced (v3)](iced_03.md) — histórica con rebuild/layout dinámico.
- [BamboUI vs iced (v2)](iced_02.md) y [v1](iced.md) — dashboard plano.
- [Guía de benchmarks](../../guides/benchmarks.md) — fases y variables.
- [Actualizaciones retenidas y bindings](../../guides/retained-updates.md) —
  arquitectura y API que hacen posible el default automático.
