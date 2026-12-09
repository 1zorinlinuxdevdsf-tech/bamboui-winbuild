---
title: "Setup de desarrollo"
group: dev
order: 10
summary: "Compilar el árbol, correr los tests reales de ctest (text_break, hot_reload, repl_reload) y los targets de benchmark, con las flags que importan."
---

# Setup de desarrollo

```bash
cmake -S . -B build -G Ninja
cmake --build build -j8
ctest --test-dir build --output-on-failure
```

## Targets que produce el build

Declarados en `CMakeLists.txt`:

| Target | Qué es |
| --- | --- |
| `bamboo` (alias `BambooUI::bamboo`) | La librería compartida siempre: `libbamboo.so` con todo dentro. |
| `bamboo_text_example` | Galería de componentes (la que esta doc cita). Con hot-reload: su vista compila además como módulo `bamboo_text_example_ui`. |
| `bamboo_discord_example` | Réplica de Discord multi-columna. |
| `bamboo_border_resize_example` | Resize mínimo entre dos paneles. |
| `bamboo_layout_system_example` | IDE de ejemplo completo, **condicional**: solo si existe `examples/layout_system/app/main.cpp` en el árbol (hoy ausente; CMake lo guarda con `if(EXISTS…)`). |
| `bamboo_devtools` | El binario del inspector (proceso propio). |
| `bamboo_wise_port` | Solo si `BAMBOO_HOT` y existe `BAMBOO_WISE_PAGE`: el ejemplo de porte con reload. |
| `bamboo_bake_glyph_atlas` | Herramienta interna: hornea el atlas de glifos en tiempo de build (no es para usar a mano). |
| `bench` | Corre `tools/bench.py` sobre los binarios construidos (si hay Python 3). |

## Tests

Tres ejecutables, registrados en CTest en `CMakeLists.txt`:

| Test ctest | Fuente | Qué ejercita |
| --- | --- | --- |
| `text_break` | `tests/text_break_test.cpp` | Smoke tests de layout/texto sin ventana ni GPU: construye árboles con un Ui de test, corre el pase de layout real y comprueba rects, quiebres y componentes. |
| `hot_reload` | `tests/hot_reload_test.cpp` | Compila módulos reales en tiempo de ejecución, edita la fuente, recompila e intercambia: el mismo camino que una ventana al guardar. |
| `repl_reload` | `tests/repl_reload_test.cpp` | Solo con BAMBOO_HOT y REPL disponibles: abre sesión contra las fuentes reales del ejemplo, edita una declaración y comprueba que solo se re-parseó lo cambiado y que un guardado roto hace rollback. |

`text_break` es el test que corre siempre. Los otros dos dependen de
`BAMBOO_HOT` (y el tercero, del compilador en proceso): si tu build los
omite, ctest lo dice en la lista en vez de fallar en silencio.

Para iterar rápido sobre texto/layout sin abrir ventana:

```bash
cmake --build build --target bamboo_tests && ./build/bamboo_tests
```

## Flags que querrás a mano

- `-DBAMBOO_DAWN_MODE=system|download` — origen de Dawn (ver [Instalación](../getting-started/install.md)).
- `-DBAMBOO_HOT=OFF` — binarios planos sin módulo recargable.
- `-DBAMBOO_HOT_REPL=OFF` — hot-reload solo por build de módulo.
- `-DBAMBOO_CLANG_ROOT=<ruta>` — instalación LLVM/Clang para el REPL en proceso.
- En ejecución: `BAMBOO_DEVTOOLS=1`, `BAMBOO_BENCH=1` y las trazas de
  [Variables de entorno](../reference/environment-variables.md).

## Porter: su propio build

El porter es un proyecto CMake aparte dentro del árbol:

```bash
cmake -S port -B port/build && cmake --build port/build
port/tests/run.sh        # diff dorado + chequeo de sintaxis en ambos modos
```

## Siguientes pasos

- [Reglas de arquitectura](architecture-rules.md) — los invariantes del repo.
- [Benchmarks](../guides/benchmarks.md) — medir el arranque con justicia.
