# FolioRenderer — réplica visual 1:1 con BamboUI

Recreación **pixel a pixel** de la captura de referencia `reference.png` (1195 × 751)
usando exclusivamente la API pública de BamboUI: `div()`/`text()`, layout absoluto,
tokens de `Theme`, texto FreeType/HarfBuzz de BamboUI e iconos `icon_svg()`.

![Captura de FolioRenderer](screenshots/foliorenderer.png)

## Cómo ejecutar

```bash
# Desde la raíz del repositorio
cmake -S . -B build
cmake --build build --target bamboo_foliorenderer_example -j8

# Ventana frameless de 1195 × 751
./build/bamboo_foliorenderer_example

# Captura headless con el mismo view() (offscreen WebGPU + PNG)
./build/bamboo_foliorenderer_example --capture /tmp/foliorenderer.png

# Verificación numérica contra la referencia
python3 examples/foliorenderer/verify.py \
  examples/foliorenderer/reference.png \
  examples/foliorenderer/screenshots/foliorenderer.png
```

`--capture` también acepta dimensiones opcionales:
`--capture out.png 1195 751`.

## Medidas tomadas de la imagen

### Resolución y superficies

| Elemento | Valor medido |
| --- | --- |
| Ventana / captura | **1195 × 751** (sin barra de título nativa) |
| Fondo barra lateral | `#171717` en x = 0..249 |
| Fondo hoja principal | `#101010` en x = 251..1194 |
| Columna de unión | `#161616` en x = 250, y = 11..739; `#171717` en las esquinas (y = 0..10 y 740..750) |
| Cursor I-beam | sprite exacto de 14 × 25 en (964, 511) |

La hoja principal ocupa 944 px de ancho y la barra lateral 250 px. En la
referencia, la columna x = 250 es la mezcla alfa del borde redondeado de la
hoja; se reproduce con un rect de 1 px para clavar el valor exacto.

### Colores de tinta

| Uso | Hex de la imagen |
| --- | --- |
| Texto principal, iconos, avatar | `#ffffff` |
| Fecha (`16/12/2026`) | `#aeaeae` |
| Placeholder (`Escribe «/» para insertar contenido`) | `#838383` |
| Cursor I-beam | relleno blanco + contorno negro con su antialias original |

Los colores de fecha y placeholder son los valores máximos de los glifos
(174 y 131 en los tres canales), muestreados directamente del PNG.

### Tipografía y posiciones (origen del nodo de texto en px)

La captura original usa **Arial** con ClearType de Windows. Se incluye
`assets/fonts/LiberationSans-Regular.ttf` (SIL OFL 1.1), que reproduce las
mismas métricas y contornos para estas cadenas. Si se define `FOLIO_FONT` o
existe Arial del sistema, se puede usar esa fuente; la captura incluida usa la
fuente empaquetada.

| Texto | Tamaño | Origen | Color |
| --- | --- | --- | --- |
| `Miércoles` | 34 px | (317, 104) | `#ffffff` |
| `16/12/2026` | 16 px | (317, 155) | `#aeaeae` |
| `Escribe «/» para insertar contenido` | 16 px | (319, 203) | `#838383` |
| `Diario` (barra lateral) | 13 px | (49, 58) | `#ffffff` |
| `Cosas xd` | 13 px | (49, 98) | `#ffffff` |
| `Ajustes` | 13 px | (49, 719) | `#ffffff` |
| `Diario` (cabecera) | 14 px | (293, 16) | `#ffffff` |

### Iconos

Todos son SVG en línea de 18 × 18 (avatar 20 × 20, cursor 14 × 25) renderizados
por el `icon_svg()` de BamboUI, con las cajas colocadas en coordenadas enteras:

| Icono | Caja (x, y) | Tamaño |
| --- | --- | --- |
| Panel izquierdo | (23, 15) | 18 |
| Ordenar 1/0 ↓ | (175, 15) | 18 |
| + barra lateral | (208, 15) | 18 |
| Calendario barra lateral | (21, 55) | 18 |
| Carpeta | (21, 95) | 18 |
| Ajustes (engranaje) | (21, 717) | 18 |
| Calendario cabecera izq. | (268, 14) | 18 |
| ‹ anterior | (951, 15) | 18 |
| Calendario cabecera der. | (986, 15) | 18 |
| › siguiente | (1021, 15) | 18 |
| + cabecera | (1054, 15) | 18 |
| Buscar | (1088, 15) | 18 |
| ⋯ más | (1123, 15) | 18 |
| Avatar (anillo + disco) | (1161, 14) | 20 |

Los SVG propios están en `icons.hpp`: trazos redondeados y geometría ajustada
contra la máscara de cobertura alfa de la captura original. El cursor es un
sprite de píxeles en SVG (el puntero I-beam original es un bitmap de Windows).

## Verificación

`verify.py` compara la captura contra `reference.png`:

```text
resolution           : 1195 x 751
mean absolute error  : 0.1746 / 255
RMSE                 : 3.2952 / 255
PSNR                 : 37.77 dB
exact pixels         : 891669/897445 (99.356%)
within +/-2 levels   : 891959/897445 (99.389%)
pixels with diff > 8 : 4784/897445 (0.533%)
background pixels changed: 0
```

- **Fondo, geometría, texto e iconos**: todas las cajas, tamaños y posiciones
  coinciden con la referencia; los píxeles de fondo son idénticos (0 cambios).
- **Cursor**: idéntico píxel a píxel.
- **Diferencia restante**: los glifos de la captura original usan **ClearType
  subpíxel RGB** de Windows (fragmentos de color naranja/azul en los bordes),
  mientras que el rasterizador de texto de BamboUI es antialias en escala de
  grises. Las máscaras de cobertura coinciden (correlación 0.90–0.99) y solo
  difieren los píxeles de borde de los glifos y el antialias de algunos iconos.

## Estructura

| Archivo | Contenido |
| --- | --- |
| `main.cpp` | Ventana 1195 × 751 sin marco, tema, carga de fuente y modo `--capture` headless con `Embedded::offscreen`. |
| `view.cpp` / `view.hpp` | `bamboo_app_view(Ui&)`: composición declarativa con primitivas de BamboUI. |
| `icons.hpp` | SVG en línea de los iconos y del cursor I-beam. |
| `assets/fonts/` | Liberation Sans Regular + licencia SIL OFL 1.1. |
| `reference.png` | Captura original de 1195 × 751. |
| `screenshots/foliorenderer.png` | Captura generada por `--capture`. |
| `verify.py` | Comparador de píxeles (MAE, RMSE, PSNR, exactitud, fondo). |

## Límites honestos

- Es una réplica **visual** estática: no implementa edición, navegación ni
  cambio de fecha; el cursor I-beam forma parte de la escena para reproducir la
  captura original.
- El texto se dibuja con el motor de BamboUI (antialias en escala de grises),
  no con ClearType subpíxel del sistema operativo.
