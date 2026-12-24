---
title: "DynamicImage (dynamicimage)"
group: components
order: 85
summary: "Live image surface fed by a host-owned DynamicTexture: screen preview, camera, video decoder or canvas updated from a producer thread at 60 fps into one persistent GPU texture."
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

> 🌐 [Read in English](../../en/components/dynamicimage.md)

# DynamicImage — `dynamicimage`

Superficie de imagen viva alimentada por una `DynamicTexture` del host: preview de pantalla, cámara, decoder de video, canvas o framebuffer de juego. El productor actualiza frames desde su hilo; la UI los presenta desde el suyo. No hay archivos intermedios ni texturas nuevas por frame.

- Manifiesto: `components/dynamicimage/data/component.json` (id `dynamicimage`, versión `0.1.0`)
- API tipada: `bamboo::dynamicimage::build(DynamicImageProps)` + `bamboo::dynamicimage::DynamicTexture`
- Cabecera: `include/bamboo/components/dynamicimage/DynamicImageApi.hpp` (tipos en `DynamicImageTypes.hpp`)

## Cómo se crea

La textura es un objeto C++ del host, no un dato de Props: se crea una vez, el productor la alimenta y cada build la muestrea.

```cpp
#include <bamboo/components/dynamicimage/DynamicImageApi.hpp>

auto preview = std::make_shared<bamboo::dynamicimage::DynamicTexture>();

// Hilo productor (captura, cámara, decoder...): sólo el último frame cuenta.
preview->update(frame.data, frame.width, frame.height, frame.stride,
                bamboo::dynamicimage::PixelFormat::BGRA8);

// En la vista:
bamboo::dynamicimage::DynamicImageProps props;
props.texture = preview;
props.width = 860.0f;
props.height = 484.0f;
props.fit = bamboo::dynamicimage::Fit::Contain;
props.radius = 12.0f;
props.background = "#000000";
root.child(bamboo::dynamicimage::build(props));
```

Por el registro (defaults del manifiesto + tus props encima) la superficie se construye **sin frame**, porque la textura es dato tipado C++ y no viaja en `Props` — el mismo aviso que documenta `select` para sus opciones:

```cpp
Element el = ui.components().create("dynamicimage", ui, Props{});
```

Pinta el chrome completo (tamaño, fit, radios por esquina, borde, fondo, opacidad) y queda lista como placeholder hasta que una vista tipada la alimente.

## La textura: DynamicTexture

| Método | Qué hace |
| --- | --- |
| `update(data, width, height, stride_bytes = 0, format = RGBA8)` | Copia un frame a almacenamiento propio RGBA8. `stride_bytes = 0` significa packed. `BGRA8` intercambia rojo/azul durante la copia (el formato de X11 y la mayoría de cámaras). Devuelve `false` sin tocar el frame anterior si la entrada es inválida. |
| `update_rgba(buffer, width, height)` | Adopta un buffer RGBA8 ya empaquetado sin copiarlo. |
| `clear()` | Descarta el frame actual (la generación avanza: el renderer deja de pintar la imagen vieja). |
| `snapshot()` | `FrameSnapshot{ rgba, width, height, generation }` inmutable para el hilo de UI. |
| `generation() / width() / height() / has_frame()` | Estado sin copiar píxeles. `generation() == 0` significa "todavía nada". |
| `key()` | Clave estable y única de la instancia dentro de la caché de imágenes del renderer. |

Semántica de buzón (mailbox): sólo se conserva el último frame. Un productor más rápido que la pantalla descarta intermedios en vez de bloquearse o acumular cola. Todos los métodos son seguros entre hilos; el costo de `update()` es una copia del frame al buffer propio (con swap si es BGRA).

## Productor a 60 fps (ejemplo completo)

El ejemplo `examples/dynamic_texture` alimenta dos texturas desde un hilo (una RGBA8 y otra BGRA8) y repinta sólo cuando la generación avanzó:

```cpp
void producer() {
    std::vector<uint8_t> frame;
    uint32_t n = 0;
    auto next = std::chrono::steady_clock::now();
    while (true) {
        next += std::chrono::milliseconds(16); // ~60 fps
        draw_frame(n++, frame, 640, 360);
        preview->update_rgba(
            std::make_shared<const std::vector<uint8_t>>(frame), 640, 360);
        std::this_thread::sleep_until(next);
    }
}

void arm_timer(Ui& ui) {
    ui.schedule_after(1.0f / 60.0f, [&ui, seen = uint64_t{0}]() mutable {
        if (preview->generation() != seen) {
            seen = preview->generation();
            ui.request_repaint();
        }
        arm_timer(ui);
    });
}
```

El renderer crea **una** textura GPU por instancia (clave = `DynamicTexture::key()`) y sólo re-sube el buffer cuando la generación cambió o cambió el tamaño: un frame estático no paga ni la copia de staging ni la subida. El host decide el ritmo de repaint (timer de 1/60, un binding con `Signal`, o el deadline que devuelva el productor); `build()` muestrea la foto vigente en cada reconstrucción.

## Props del manifiesto

Tabla generada desde `components/dynamicimage/data/component.json`: tipo y default exactos del manifiesto. Un color string vacío significa el token de tema que fije el componente para esa prop.

| Prop | Tipo | Default |
| --- | --- | --- |
| `width` | number | `0` |
| `height` | number | `0` |
| `fit` | string | `"contain"` |
| `radius` | number | `0` |
| `radius_tl` | number | `-1` |
| `radius_tr` | number | `-1` |
| `radius_br` | number | `-1` |
| `border` | boolean | `false` |
| `border_width` | number | `1` |
| `border_color` | string | `""` |
| `background` | string | `""` |
| `opacity` | number | `1` |

En la API tipada, `width`/`height` en 0 derivan del aspecto del frame vigente (o del tamaño nativo en píxeles si ambos son 0, con fallback 320×180 sin frame), igual que en `imagecontainer`.

## Rendimiento y límites

- Una textura persistente por instancia: el costo recurrente es el `WriteTexture` del frame visible, sin decode ni creación de recursos. Ocupa `width*height*4` bytes en la caché de imágenes (presupuesto LRU de 64 MiB compartido).
- Mientras un frame contiene una textura dinámica (y el frame siguiente), el renderer repinta completo en vez de usar el camino parcial retenido: el daño por contenido fuera de los inputs de pintura dejaría slices del frame anterior. El costo es un repaint completo por frame presentado, acotado a las apps que usan texturas vivas.
- Sin mipmaps a propósito: para previews y video el filtrado lineal del sampler y el downscale en el productor alcanzan; generar mipmaps por frame costaría más que la subida.
- Formatos de entrada: `RGBA8` y `BGRA8` (conversión en la copia del productor). Frames NV12 de un decoder hardware requerirían pasar por una conversión a RGBA antes de `update_rgba`.
- La subida es del frame completo (sin rects sucios): para canvas gigantes con cambios locales conviene subdividir en varias texturas chicas.
- Sin frame (o tras `clear()`), el nodo pinta sólo fondo/borde/radio: úsalo como placeholder natural mientras el productor arranca.

## Animaciones enlazadas

- Rol `enter` → clip `dynamicimage/enter/fade_scale` (cableado automático por el registro).
- Rol `loop` → clip `dynamicimage/loop/live_breathe` (cableado automático por el registro).

Son datos del manifiesto: cambiarlas recarga en caliente con la ventana abierta. Catálogo completo e inspiración en [Catálogo de animaciones](../guides/animations-catalog.md) y [guía de animaciones](../guides/animations.md).

## Relacionado

- [Índice de componentes](README.md)
- [ImageContainer](imagecontainer.md) · [GIF Viewer](gifviewer.md) — imágenes estáticas y animadas desde archivo
- [Imágenes, iconos y formas](../guides/images-icons-shapes.md) — los tres caminos de media en BamboUI
- [Crear un componente](creating-a-component.md)
- [Referencia de manifiestos](../reference/manifests.md)
