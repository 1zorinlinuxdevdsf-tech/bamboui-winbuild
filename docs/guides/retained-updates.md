---
title: "Actualizaciones retenidas y bindings"
group: guides
order: 45
summary: "El camino por defecto ya no reconstruye ni hace layout en cada tick: escena retenida, clasificación automática paint/layout/estructural/global, layout incremental en cajas fijas y bindings vivos sobre Signal y State."
---

# Actualizaciones retenidas y bindings

BamboUI sigue teniendo una vista funcional `Element view(Ui&)`, pero el host
ya no tira siempre todo el árbol después de cada cambio. Desde la rama
`feat/paint-only-default`, `App::run()` mantiene una **escena retenida** y
decide automáticamente cuánto trabajo hace falta en cada actualización. Una app
normal no llama a `set_paint_update()` ni a `request_paint()`: si escribe un
estado o un `Signal` que alimenta un binding de pintura, el motor actualiza
solo esos nodos y repinta solo el daño.

## El ciclo de actualización por defecto

```text
rebuild (solo si algo pide rebuild)
  build() ──▶ Frame nuevo (arena reciclada)
  bind_*() ──▶ estilo + texto iniciales (antes del layout)
  RetainedScene::analyze()
      ├─ Skip        → copia geometría/medidas del frame anterior (sin layout)
      ├─ Incremental → relayout de las cajas fijas afectadas
      └─ Full        → layout::compute() completo
  bind_*() de bounds (con rects ya colocados)
  RetainedScene::finalize() ──▶ nueva foto de firmas + geometría
  renderer.render()

tick de binding (Signal/State sin build)
  BindingEngine::evaluate() ──▶ muta nodos retenidos en sitio
      ├─ solo paint/geometría override → damage explícito al renderer
      └─ cambia layout (fuente/gap/ancho…) → layout::compute() sobre el árbol actual
```

La vista sigue siendo pura: el build se ejecuta cuando el host lo pide (estado
leído en build, eventos que cambian estructura, resize, hot reload, etc.). Lo
que cambia es que un rebuild que solo tocó color, radio, sombra, opacidad,
texto con las mismas métricas, etc. **no vuelve a medir ni a colocar**.

## Clasificación automática

`RetainedScene` (`src/core/retained.{hpp,cpp}`) recorre el árbol construido y
compara firmas de layout (no de pintura) con la foto anterior:

| Clase | Qué la dispara | Qué hace el motor |
| --- | --- | --- |
| **Paint** | Solo campos de pintura (`bg`, `radius`, `shadows`, `opacity`, color de texto, `runs` de pintura…). | Copia la geometría retenida (`Skip`) y el renderer repinta el daño. |
| **Layout** | Campo de layout en una caja fija (ancho/alto/padding/gap/fuente dentro de una caja con `width` y `height` definidos y sin cambios propios). | Relayout incremental de esa rama (`Incremental`) y reutiliza el resto. |
| **Layout (global)** | Un cambio de layout que cruza una caja auto-sized o el árbol entero. | `layout::compute()` completo. |
| **Structural** | Cambia el número/orden/claves de hijos. | Reconciliación keyed por ruta persistente (clave o índice): si el cambio cae dentro de una caja fija, relayout solo de esa rama; si toca un borde auto-sized, layout completo. |
| **Global** | Cambia viewport, DPI/escala, generación de fuentes o `theme.font_size`. | Layout completo. |

El texto es un caso especial: si cambia el contenido pero `ancho`–`alto`–`líneas`
medidas no cambian, o si la caja tiene el ancho restringido (columna stretch,
block, ancho definido, o un ancestro con `bind_bounds`), se trata como paint y
se refresca su memo de texto. Si cambian las líneas o un texto auto-sized cambia
de ancho, se vuelve al camino de layout.

Cualquier duda (tema nuevo, tamaño de ventana, cambio de fuentes, campos no
soportados, scroll con offset distinto al retenido, efecto de backdrop) cae al
camino seguro de layout/paint completo. Los efectos de backdrop y las
mutaciones desconocidas siguen usando el snapshot de daño clásico del renderer.

## Bindings vivos: `Element::bind_*`

Un binding es un valor declarativo adjunto a un nodo durante el build. Se
re-evalúa en sitio sobre el árbol retenido cuando cambia una de sus fuentes
(`Signal` o clave de `State`), sin volver a llamar a `view()`.

```cpp
Signal<int> tick{0};
Element pill = div().flex().items_center().h(px(28)).px(10).rounded(8)
                    .bg(rgb(0x121B26)).key("pill");
Element label = text("FRAME 0000").key("pill_label");
label.bind_text([&tick] {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "FRAME %04d", tick.get());
    return std::string(buf);
}, {&tick});
label.bind_bounds([&tick](const Rect& cur, const Rect& parent) {
    Rect out = cur;
    out.x = parent.x + parent.w - measure_text_width(/* texto actual */, 12.0f);
    return out;
}, {&tick});
pill.child(label);
```

API disponible en `include/bamboo/ui/element.hpp`:

| Método | Efecto |
| --- | --- |
| `bind_style(fn( Style& ), {&señales}, {"claves"})` | Muta una copia del estilo; si toca un campo de layout el motor hace layout solo, si no repinta daño. |
| `bind_bg(fn()->Color)`, `bind_opacity`, `bind_text_color`, `bind_border_color` | Atajos de pintura sobre `bind_style`. |
| `bind_text(fn()->std::string)` | Cambia el texto; clasifica paint-only si las métricas de layout se conservan. |
| `bind_bounds(fn(Rect actual, Rect padre)->Rect)` | Override de geometría retenida para barras de progreso, pills, sliders, etc. dentro de una caja fija. No mueve los hijos del nodo por sí solo. |

Las fuentes se declaran como punteros a `Signal<T>` (base `SignalBase`) y como
claves de `State`. Un binding sin fuentes se re-evalúa con
`ui.refresh_bindings()` o en el siguiente rebuild.

### Integración con `Signal`

`Signal<T>::set()` notifica al host con el puntero de la señal. Si algún
binding depende de ella, el host encola una **actualización retenida** y no
marca el árbol para rebuild. Si la señal no está ligada a ningún binding, se
mantiene el comportamiento clásico (dirty → rebuild). Los hosts headless o
tests que instalan `SignalHook::install(fn)` siguen funcionando igual.

### Integración con `Ui::state()`

`State` notifica la clave escrita (`on_key_change`). El host comprueba si la
clave está ligada a algún binding y si la vista la leyó durante el último
`build()`:

- Si **no** se leyó en build (solo la usan bindings), la escritura actualiza los
  nodos ligados en sitio, sin rebuild.
- Si **sí** se leyó en build, se reconstruye la vista como siempre para no
  dejar lecturas obsoletas.

```cpp
Element text_node = text(ui.state().get_string("status", "listo"));
text_node.bind_text([&ui] { return ui.state().get_string("status", "listo"); },
                    {}, {"status"});
```

### Temporizadores y animaciones

Un temporizador declarativo ya no necesita pedir paint-only a mano: actualiza
tu modelo y escribe una `Signal`; los bindings hacen el resto.

```cpp
ui.schedule_after(1.0f / 60.0f, [&ui, &tick] {
    ++frame;
    tick.set(frame);          // notifica solo a los nodos ligados
    // ... reagendar el timer ...
});
```

Los benchmarks `examples/random_bench` y `examples/deep_tree_bench` usan este
camino por defecto (layout estable + bindings de texto/bounds sobre una señal
de tick). Conservan `BENCH_LEGACY_REBUILD=1` para comparar contra el rebuild
por tick histórico; no hay lógica de benchmark en `src/`.

Las animaciones `motion` / `lift` existentes siguen siendo paint-only por el
camino de `advance_motion`. Los clips de estado que un componente muestrea
durante `build()` (p. ej. switch/checkbox) siguen pidiendo rebuild mientras
`ui.anim().active()` sea cierto: es la parte que queda pendiente de migrar a
bindings sin cambiar la API de esos componentes.

## Renderer: daño explícito y heurística

Cuando el update trae un `Update::damage` (rects visuales ya expandidos por
sombras/beam), `Renderer::render(..., &DamageHint)` evita el snapshot global
por nodo y repinta solo esos rects sobre la textura retenida. Si el daño cubre
más del 60 % del viewport, el hint pide frame completo o si el frame tiene
efectos de backdrop se cae al snapshot/full clásico. Si el contexto global
(viewports, fuentes, caret, tema) o el tamaño de la textura retenida cambiaron,
se fuerza un frame completo seguro.

- Frame completo por hint: se dibuja directo al target (sin copiar la textura
  retenida completa).
- Frame parcial: se dibuja al target retenido con scissor por rect de daño y se
  copia/compositea al swapchain.
- Sin hint (rebuild, hover, caret, scroll, efectos): se mantiene el snapshot
  por ruta estructural y la reutilización por traslación del scroll.

Cachés acotadas: el snapshot retenido se encoge si el árbol cae a menos de un
cuarto de su capacidad; el text layout cache global mantiene su límite de
16384 entradas con eviction por mitades; la caché de imágenes conserva su LRU
de 64 MiB.

## Escape hatches y depuración

| API / variable | Uso |
| --- | --- |
| `Ui::set_paint_update(cb)` + `Ui::request_paint()` / `Element::find` | Escape hatch manual de bajo nivel; se conserva por compatibilidad. |
| `Ui::refresh_bindings()` | Re-evalúa todos los bindings en el siguiente frame. |
| `BAMBOO_REBUILD_TRACE=1` | Añade `mode=skip/incremental/full class=paint/layout/structural/global roots=N dirty=N` a la línea `[rebuild]`. |
| `BAMBOO_UPDATE_TRACE=1` | Tiempos de evaluación de bindings + resolución de herencia y daño por tick. |
| `BAMBOO_BINDING_TRACE=1` | Desglose por tipo (text/bounds/style) de la evaluación de bindings. |
| `BAMBOO_LAYOUT_INCREMENTAL=0` | Desactiva el relayout incremental (siempre full si hay layout). |
| `BAMBOO_LAYOUT_REUSE=0` | Fuerza layout completo en cada rebuild (verificación A/B). |
| `BAMBOO_PARTIAL=0` | Fuerza redraw completo directo (verificación A/B). |
| `BAMBOO_DAMAGE_DEBUG=1` | Vuelca rects de daño y si el frame fue partial/full. |

## Límites conocidos

- `bind_bounds` es un override explícito: no recalcula el flujo flex ni mueve
  hijos; úsalo en hojas/indicadores dentro de una caja cuyo padre ya coloca.
- El layout incremental solo se aplica cuando el cambio queda dentro de una
  caja con `width` y `height` definidos y sus propiedades externas no cambiaron.
  Un cambio de gap/fuente en un contenedor auto-sized hace layout completo.
- La reconciliación estructural keyed reutiliza ramas dentro de cajas fijas; un
  alta/baja fuera de ellas hace layout completo (seguro).
- Los bindings se destruyen en cada rebuild y en hot reload; no capturen
  punteros a nodos (`Element`) ni a estado del módulo descargado.
- Los benches rivales v1–v3 se conservaron tal cual; la comparativa v4 y sus
  notas de escena están en [BamboUI vs iced (v4)](../benchmarks/vs/iced/iced_04.md).

## Siguientes pasos

- [Estado](state.md) — `Ui::state()` frente a `Signal<T>`.
- [Animaciones](animations.md) — clips y motion paint-only.
- [Benchmarks](benchmarks.md) — medir el antes/después.
