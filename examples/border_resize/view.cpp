// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include "view.hpp"

#include <bamboo/components/resize/ResizeApi.hpp>

using namespace bamboo;

Element bamboo_app_view(Ui& ui) {
    const Theme& t = ui.theme();

    auto make_panel = [&](const char* title, const char* body, Color bg) {
        Element p = div()
                        .flex_col()
                        .grow(1.0f)
                        .basis(px(0.0f))
                        .bg(bg)
                        .p(18.0f)
                        .gap(8.0f);

        Element h = ui.components().create(
            "text", ui,
            Props{}.set("value", title).set("size", 18.0).set("weight", "bold"));
        Element b = ui.components().create(
            "text", ui,
            Props{}.set("value", body).set("size", 13.0).set("color", "#BBBBBB"));

        p.child(h);
        p.child(b);
        return p;
    };

    Element root = div().flex().size_full().bg(t.bg);

    // Mismo fondo en ambos paneles: la única separación es la línea de 1 px.
    Element left = make_panel("Panel A", "Arrastra el borde para cambiar el tamaño.",
                              t.surface);
    Element right = make_panel("Panel B", "Sin separación: el borde es el resize.",
                               t.surface);

    // Borde normal entre paneles, convertido en resize con la API.
    // thickness = ancho del agarre (overlay), line_thickness = grosor visible.
    // Los paneles quedan pegados: el borde es el único separador.
    resize::ResizeProps bar;
    bar.axis = resize::ResizeAxis::Horizontal;
    bar.handle = resize::ResizeHandle::Hairline;
    bar.thickness = 6.0f;        // área de agarre
    bar.line_thickness = 1.0f;   // línea visible
    bar.line_color = "border";   // color de borde normal
    bar.ratio = 0.5f;
    bar.min_a = 120.0f;
    bar.min_b = 120.0f;
    bar.radius = 0.0f;
    bar.key = "border_resize_demo";

    root.child(left);
    root.child(resize::build(bar));
    root.child(right);

    return root;
}