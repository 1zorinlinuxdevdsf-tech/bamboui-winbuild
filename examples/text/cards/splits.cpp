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

// Resize card: three split bars, each between two independent containers.

#include "cards.hpp"

#include <bamboo/components/resize/ResizeApi.hpp>

using namespace bamboo;

namespace text_example {

Element split_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);

    // Split bars are standalone components: each one sits between two
    // separate containers in a row or column. The bar owns no panel and
    // applies the shared borderless, rounded pane treatment at use time.
    const auto add_pane = [&](Element& split, const char* title, const char* note) {
        Element pane = ui.components().create(
            "containers", ui,
            Props{}
                .set("padding", 14.0)
                .set("gap", 5.0)
                .set("background", "#1b1b1b")
                .set("border", true)
                .set("border_width", 1.0)
                .set("border_color", "#666666")
                .set("radius", 0.0));
        pane.child(ui.components().create(
            "text", ui,
            Props{}
                .set("value", title)
                .set("size", 13.0)
                .set("weight", "semibold")
                .set("wrap", "ellipsis")
                .set("line_clamp", 1)));
        Element note_text = ui.components().create(
            "text", ui,
            Props{}
                .set("value", note)
                .set("size", 10.5)
                .set("wrap", "ellipsis")
                .set("line_clamp", 1));
        note_text.text_color(t.fg_muted);
        pane.child(note_text);
        split.child(pane);
    };

    card.child(caption(
        ui, t, "Resize · horizontal · una raya · paneles sin borde"));

    Element split_h = div().flex().gap(2.0f).w(pct(100.0f)).h(px(150.0f)).grow(1.0f);
    add_pane(split_h, "Panel A", "Contenedor independiente");
    resize::ResizeProps horizontal_bar;
    horizontal_bar.axis = resize::ResizeAxis::Horizontal;
    horizontal_bar.handle = resize::ResizeHandle::Line;
    horizontal_bar.thickness = 8.0f;
    horizontal_bar.ratio = 0.55f;
    horizontal_bar.radius = 14.0f;
    horizontal_bar.key = "example_horizontal";
    split_h.child(resize::build(horizontal_bar));
    add_pane(split_h, "Panel B", "Arrastra la raya central");
    card.child(split_h);

    card.child(caption(
        ui, t, "Resize · vertical · tres puntos · paneles sin borde"));

    Element split_v = div().flex_col().gap(2.0f).w(pct(100.0f)).h(px(168.0f)).grow(1.0f);
    add_pane(split_v, "Panel superior", "Contenedor A");
    resize::ResizeProps vertical_bar;
    vertical_bar.axis = resize::ResizeAxis::Vertical;
    vertical_bar.handle = resize::ResizeHandle::Dots;
    vertical_bar.thickness = 8.0f;
    vertical_bar.ratio = 0.5f;
    vertical_bar.radius = 14.0f;
    vertical_bar.key = "example_vertical";
    split_v.child(resize::build(vertical_bar));
    add_pane(split_v, "Panel inferior", "Contenedor B");
    card.child(split_v);

    card.child(caption(
        ui, t, "Resize · horizontal · cápsula corta · paneles sin borde"));

    Element split_c = div().flex().gap(2.0f).w(pct(100.0f)).h(px(116.0f)).grow(1.0f);
    add_pane(split_c, "Panel A", "Asa cápsula centrada");
    resize::ResizeProps capsule_bar;
    capsule_bar.axis = resize::ResizeAxis::Horizontal;
    capsule_bar.handle = resize::ResizeHandle::Capsule;
    capsule_bar.thickness = 8.0f;
    capsule_bar.ratio = 0.45f;
    capsule_bar.radius = 14.0f;
    capsule_bar.key = "example_capsule";
    split_c.child(resize::build(capsule_bar));
    add_pane(split_c, "Panel B", "Misma proporción persistente");
    card.child(split_c);

    return card;
}

} // namespace text_example
