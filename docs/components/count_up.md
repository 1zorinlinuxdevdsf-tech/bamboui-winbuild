---
title: "Count Up (`count_up`)"
group: components
order: 306
summary: "Contador animado con formato configurable y easing data-driven del runtime, portado de React Bits CountUp. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz."
---

# Count Up (`count_up`)

Contador animado con formato configurable y easing data-driven del runtime, portado de React Bits CountUp. Fuente: React Bits, MIT + Commons Clause v1.0, Copyright (c) 2026 David Haz.

- Manifiesto: `components/count_up/data/component.json`
- Cabecera pública: `include/bamboo/components/count_up/`

## Props del manifiesto

| Prop | Tipo | Default |
| --- | --- | --- |
| `name` | string | `"count_up"` |
| `from` | number | `0` |
| `to` | number | `1000` |
| `value` | number | `-1` |
| `duration` | number | `1.6` |
| `delay` | number | `0.2` |
| `easing` | string | `"out_cubic"` |
| `prefix` | string | `""` |
| `suffix` | string | `""` |
| `separator` | string | `","` |
| `decimals` | number | `0` |
| `compact` | boolean | `false` |
| `size` | number | `28` |
| `bold` | boolean | `true` |
| `color` | string | `""` |
| `auto_play` | boolean | `true` |


## Uso y API

```cpp
using namespace bamboo::countup;
Element live = build({.name = "kpi", .from = 0, .to = 12345, .duration = 2.0,
                      .easing = "out_cubic", .prefix = "$", .separator = ","}, ui);
// estático/determinista:
Element fixed = build({.value = 42.0, .prefix = "$"});
std::string text = format_count(1234567.8, {.separator = ",", .decimals = 1}); // 1,234,567.8
double v = sample_count({.from = 0, .to = 100, .easing = "out_cubic"}, 0.5f);
```
El valor se actualiza en un `Signal<double>` enlazado con `bind_text`; en vivo un temporizador `Ui::schedule_after` a 60 Hz llama a `CountUpState::advance_seconds()` con el reloj `ui.anim().now()`. Easings aceptados: `linear`, `ease`, `easeOut`, `expo`, `spring`, `smooth` y cualquier nombre/función CSS de `anim::parse_timing_function` (`out_cubic`, `cubic-bezier(...)`, `spring_soft`…). `compact` añade K/M/B/T; `decimals` controla decimales.

## Fuente y licencia

Port de **React Bits CountUp** — https://reactbits.dev/text-animations/count-up · MIT + Commons Clause License Condition v1.0, Copyright (c) 2026 David Haz. Sin modo `roll` de columnas; ver [Portar React Bits](../guides/porting-reactbits.md).

