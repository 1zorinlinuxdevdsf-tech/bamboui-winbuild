---
title: "Imágenes, iconos y formas"
group: guides
order: 110
summary: "Media en la UI: imagecontainer y gifviewer con fit y radios por esquina, el pack de iconos SVG con handles en tiempo de compilación, shapes analíticas y el blur de fondo de effects."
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

> 🌐 [Read in English](../../en/guides/images-icons-shapes.md)

# Imágenes, iconos y formas

Tres sistemas distintos pintan «cosas» en BamboUI, y cada uno tiene su
camino óptimo: raster para fotos, SVG para iconos y SDF analítica para
geometría simple. Elegir bien el camino es la mitad del rendimiento.

## Imágenes raster: imagecontainer

```cpp
Element photo = ui.components().create("imagecontainer", ui,
    Props{}.set("src", "assets/images/bamboo-garden.png")
           .set("width", 120.0).set("height", 140.0)
           .set("fit", "cover").set("radius", 12.0));
```

- `fit` es cover (default), contain o stretch. Ancho o alto a 0 deriva el
  otro eje del aspecto natural; ambos a 0 usan el tamaño nativo en píxeles.
- Radios por esquina (`radius_tl/tr/br/bl`, −1 = usa `radius`), borde y
  fondo como cualquier superficie, más `opacity`.
- Una textura por fuente, mostrada a cualquier tamaño; PNG, JPEG y WebP están
  ejercitados en la card de media del ejemplo con los tres fits en escena.

En el nodo a mano existe el mismo camino: `image_path(ruta)` e
`image_fit(Stretch/Contain/Cover)`.

## GIF animado: gifviewer

Mismo modelo de tamaño y fit, con el reloj de frames en el renderer: la app
solo despierta en la siguiente deadline del GIF
(`Renderer::next_animation_time` ), no en cada frame. La card de media lo
muestra a 24 frames con paneo animado; el componente no pide ningún tick
manual.

## Texturas dinámicas: dynamicimage

Para lo que cambia en vivo —preview de captura, cámara, video, canvas— no
hay archivo que decodificar: el host alimenta una `DynamicTexture` desde su
hilo productor y el componente la presenta desde una textura GPU persistente
que sólo se re-sube cuando la generación del frame avanza:

```cpp
#include <bamboo/components/dynamicimage/DynamicImageApi.hpp>

auto preview = std::make_shared<bamboo::dynamicimage::DynamicTexture>();
// Hilo productor: sólo el último frame cuenta (mailbox).
preview->update(frame.data, frame.width, frame.height, frame.stride,
                bamboo::dynamicimage::PixelFormat::BGRA8);

// En la vista: se muestrea en cada build; repintá cuando generation() cambie.
bamboo::dynamicimage::DynamicImageProps props;
props.texture = preview;
props.fit = bamboo::dynamicimage::Fit::Contain;
root.child(bamboo::dynamicimage::build(props));
```

El contrato completo (hilos, formatos, límites) está en la página del
componente [DynamicImage](../components/dynamicimage.md); el ejemplo
`examples/dynamic_texture` lo ejercita a 60 fps con dos texturas (RGBA8 y BGRA8).
## Iconos SVG: el pack

`imagecontainer` rasteriza una textura; los iconos viven de otra vía,
pensada para miles de SVG instalados de los que una UI usa un puñado. El pack
(`icons::IconPack`) registra nombre → fichero sin leer el contenido hasta
la primera resolución, y acepta paquetes tipo lucide, tabler o heroicons
instalados en `node_modules`:

```cpp
#include <bamboo/components/icon/IconApi.hpp>

// Handles en tiempo de compilación generados desde node_modules (ver nota abajo).
for (const icon::Icon& h : {home, folder, search}) {
    box.child(icon::set(h).size(20.0f));
}
box.child(icon::set(heart).size(20.0f).color("#68D391")); // tinte: hex o token
box.child(icon::set(star_svg).size(20.0f));                 // o un SVG en línea
```

- Los nombres son insensibles a mayúsculas y admiten la forma con prefijo de
  paquete (lucide:house) y la forma desnuda cuando es inequívoca (house).
- El tinte multiplica el glifo: un solo SVG monocromo cubre cualquier acento.
- En el primer uso, el pack descubre `./node_modules` (o lo que fije
  `BAMBOO_NODE_MODULES`). Con cargado explícito:
  `icons::load_node_modules(root)` / `load_directory(dir, prefix)` /
  `add(nombre, svg)`.
- Los handles en tiempo de compilación (como `icons::proicons::home` en el
  ejemplo) vienen de cabeceras generadas por CMake desde los SVG instalados:
  cada constante conoce su propio asset, así que el arranque no escanea ningún
  paquete. Son un include generado, no parte del core (ver
  `examples/text/cards/icons.cpp`).
- Un nombre irresoluble pinta el placeholder del pack, no un hueco en
  silencio.

En un nodo a mano, `icon_svg(svg)` adjunta el markup (el hash se calcula
una vez al fijarlo) y `icon_tint(color)` lo tiñe; `icon_stretch()`
ignora el aspecto natural del SVG.

## Formas analíticas: shapes

Cuadrados, líneas a cualquier ángulo, triángulos, polígonos regulares y
círculos son **una** instancia SDF más: cuestan exactamente lo que un rect
redondeado y nunca se convierten en pilas de quads (`shapes::ShapePaint`). El
componente los expone con props; el elemento, con `shape(paint)`.

```cpp
shapes::ShapesProps hex;
hex.shape = shapes::Shape::Polygon;
hex.sides = 6; hex.angle = 15.0f;
hex.fill = "none"; hex.thickness = 2.5f; hex.stroke = "fg";
solids.child(shapes::build(hex));

shapes::ShapesProps line;
line.shape = shapes::Shape::Line;
line.width = 112.0f; line.height = 34.0f;
line.angle = 25.0f; line.thickness = 3.0f; line.stroke = "fg";
lines.child(shapes::build(line));
```

El grosor es el ancho de la línea en las líneas y un anillo interior en el
resto; grosor 0 rellena por completo. Fill vacío significa el fg del tema y
stroke vacío el primary, por lo que un contorno se escribe como fill none más
grosor y stroke.

## Blur de fondo: effects

El primer efecto de la familia es un blur de lo ya pintado detrás del nodo
(el backdrop-filter de CSS), con una máscara vertical opcional. Se adjunta a
cualquier elemento:

```cpp
effects::blur(bar, 12.0f);                    // sigma gaussiano en px lógicos
effects::blur(bar, 12.0f, 0.0f, 0.6f);        // máscara: opaco arriba, se desvanece
bar.blur(8.0f);                               // atajo en Element
```

La máscara va de 0 a 1 de la altura del nodo: opaco por encima de mask_top y
transparente linealmente hasta mask_bottom; stops iguales la desactivan. El
renderer ejecuta el blur como una barrera sobre una copia de la escena ya
pintada, con texturas scratch compartidas por tamaño (ver
[Renderer](../architecture/renderer.md)).

## Siguientes pasos

- [Estilo y tema](styling-and-theme.md) — gradientes sobre estas superficies.
- Páginas: [imagecontainer](../components/imagecontainer.md) · [gifviewer](../components/gifviewer.md) · [icon](../components/icon.md) · [shapes](../components/shapes.md) · [effects](../components/effects.md)
