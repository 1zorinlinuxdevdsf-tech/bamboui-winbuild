---
title: "Resumen de arquitectura"
group: architecture
order: 10
summary: "El recorrido de un frame en BamboUI: build de la vista a nodos en arena, layout, paint a instancias y un render pass WebGPU. Y qué es deliberadamente simple en cada capa."
---

# Resumen de arquitectura

BamboUI es una librería de UI inmediata con renderer GPU: cada frame se
construye el árbol entero, se coloca y se pinta. No hay árbol retained que
diffear ni DOM virtual. El coste se paga en simplicidad: la vista es una
función pura de (Ui, estado), y el core nunca necesita reconciliar nada.

```text
main ──▶ App::run ──▶ ventana GLFW + superficie Dawn (hilo worker GPU en paralelo)
            │
            ├─ build    view(Ui&) ──▶ Frame (arena reciclada, sin asignaciones en régimen)
            ├─ layout   measure/arrange ──▶ rects finales, scroll resuelto
            ├─ publish  devtools (si abierto) publica el árbol colocado
            └─ paint    instancias rect/texto/imagen/tri ──▶ 1 render pass ──▶ present
```

## Build: handles que escriben en la arena

`Element` no es un objeto con hijos: es un NodeId. Cada mutador
fluido escribe en el `Node` correspondiente del `Frame` actual
(`include/bamboo/core/frame.hpp`) y devuelve el mismo handle. El frame
recicla su capacidad entre frames (los nodos se reutilizan; las callbacks se
descartan al resetear antes de descargar un módulo recargable, para que
ningún std::function apunte a código muerto).

Durante el build, los componentes leen el tema, el estado del host y el
runtime de animación a través de `Ui`, y escriben solo nodos y estilos.
Un componente construido sin `Ui` (tests, headless) queda inerte de
animación por diseño.

## Layout: medir, colocar, desplazar

`layout::compute` (`src/layout/layout.cpp`) recorre el árbol dos
veces: medir (tamaños intrínsecos, con memo por generación y ancho disponible)
y colocar (rects finales). El texto se mide a través de la pila de texto.
El scroll suave no entra aquí: `step_scroll` desplaza rects ya colocados
por el delta eased, sin re-medir nada. Detalle en
[Layout y texto](layout-and-text.md).

## Paint: instancias, un pase

El renderer convierte el árbol colocado en cuatro familias de instancias
(rect SDF, glifos, imágenes, triángulos tessellados) agrupadas por capa de
paint, y las dibuja en un único render pass WebGPU. El orden de capas
(`index`) es ascendente y decide también el hit-test. Los efectos de
blur se ejecutan como barreras sobre la escena ya pintada. Detalle en
[Renderer](renderer.md).

## Lo que corre en paralelo

El arranque solapa el worker de GPU (device, surface y pipelines de Dawn) con
el build+layout del hilo UI: por eso el snapshot de benchmark separa
`gpu_ms` (espera del hilo UI) de device/surface/pipelines (trabajo del
worker). En régimen, un frame sucio reconstruye; sin cambios no se presenta
ningún frame (la presentación es solo ante cambios, como declara
`WindowOptions`), y hover, caret, scroll eased y animación solo-paint
piden repaint sin rebuild.

## Principios de diseño

- **Core genérico, componentes como carpetas.** El core conoce manifiestos,
  props y builders; nunca un id concreto. Añadir un componente no toca el
  core (ver [Sistema de componentes](component-system.md)).
- **Datos, no código, para lo tunable.** Animaciones y manifiestos son JSON;
  el C++ solo conoce el vocabulario cerrado (easings, canales, tipos de prop).
- **Estado en el host.** Lo que debe sobrevivir a un rebuild o a un swap de
  módulo no vive en la vista (ver [Estado](../guides/state.md)).
- **Una librería compartida siempre.** libbamboo.so lleva Dawn, GLFW,
  HarfBuzz, la fuente y el atlas dentro: copiar la .so basta para correr.

## Límites declarados

- Orden de dibujo por capas de paint con instanciado por familia; el
  anti-aliasing es analítico (SDF), sin MSAA.
- Sin diffing retenido todavía: la reactividad es dirty-flag a nivel de
  ventana, no de subárbol.

## Siguientes pasos

- [Renderer](renderer.md) — pipelines, shaders y atlas.
- [Layout y texto](layout-and-text.md) — medir y colocar.
- [Sistema de componentes](component-system.md) — registro y descubrimiento.
