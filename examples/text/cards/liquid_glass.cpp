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

// Liquid glass card: two stages.
// 1 · The reference kit's own button demo (glass-button-clear.tsx), rebuilt
//     1:1: a fine grid faded from the middle on the page colour, and an xl
//     clear GlassButton (64 px pill, tint 0) whose rim bends the grid lines.
// 2 · The kit's components over a photo: a frosted card, pill buttons and an
//     input, each with the kit's own settings, swelling under the pointer.
// The glass is a Style effect: none of these components knows about it.

#include "cards.hpp"

#include <bamboo/components/effects/EffectsApi.hpp>

#include <algorithm>
#include <cmath>

using namespace bamboo;

namespace text_example {
namespace {

// GlassCard: frosted (blur 3), tint 0.85 on a light page; its shadow is CSS.
LiquidGlass card_glass() {
    LiquidGlass g;
    g.blur = 3.0f;
    g.tint = 0.85f;
    g.shadow = 0.0f;
    return g;
}

// GlassButton: the layer's defaults (tint 0.6), or fully clear (tint 0).
LiquidGlass button_glass(float tint = 0.6f) {
    LiquidGlass g;
    g.tint = tint;
    return g;
}

// GlassInput: tint 0.74, blur 3.5.
LiquidGlass input_glass() {
    LiquidGlass g;
    g.tint = 0.74f;
    g.blur = 3.5f;
    return g;
}

// Under the pointer the glass clears a little and magnifies (the kit swells).
Element& swell_on_hover(Element& el, LiquidGlass glass) {
    Style hover = el.style();
    glass.magnify += 0.08f;
    glass.tint *= 0.8f;
    glass.light *= 1.15f;
    hover.effect.glass = glass;
    hover.effect.blur = glass.blur;
    return el.hover_style(hover);
}

Element glass_button(Ui& ui, const char* label, float width, float height, float size,
                     LiquidGlass glass, const char* text_color = "#171717") {
    Element b = ui.components().create(
        "button", ui,
        Props{}
            .set("value", label)
            .set("height", double(height))
            .set("size", double(size))
            .set("weight", "semibold")
            .set("background", "transparent")
            .set("hover_background", "transparent")
            .set("text_color", text_color)
            .set("border", false)
            .set("padding_x", 0.0)
            .set("radius", 999.0));
    b.w(px(width));
    b.liquid_glass(glass);
    swell_on_hover(b, glass);
    return b;
}

// glass-button-clear.tsx: 40 px cells, each drawing its top and left line in
// black/10, fainter the further from the middle; the page colour behind.
Element reference_stage(Ui& ui) {
    constexpr int kCols = 9;
    constexpr int kRows = 7;
    constexpr float kCell = 40.0f;
    Element stage = div()
                        .w(pct(100.0f))
                        .h(px(288.0f))
                        .rounded(14.0f)
                        .clip()
                        .bg(rgb(0xEBEBED));
    const float ox = (kCardInner - kCols * kCell) * 0.5f;
    const float oy = (288.0f - kRows * kCell) * 0.5f;
    for (int i = 0; i < kCols * kRows; ++i) {
        const int col = i % kCols;
        const int row = i / kCols;
        const float distance =
            std::hypot((col - (kCols - 1) * 0.5f) / (kCols * 0.5f),
                       (row - (kRows - 1) * 0.5f) / (kRows * 0.5f));
        const float fade = std::clamp((1.0f - distance) / 0.45f, 0.0f, 1.0f);
        if (fade <= 0.0f) continue;
        const uint8_t a = uint8_t(std::lround(255.0f * 0.10f * fade));
        const float x = ox + col * kCell;
        const float y = oy + row * kCell;
        stage.child(div().absolute().left(x).top(y).w(px(kCell)).h(px(1.0f)).bg(rgba(0x000000, a)));
        stage.child(div().absolute().left(x).top(y).w(px(1.0f)).h(px(kCell)).bg(rgba(0x000000, a)));
    }
    Element play = glass_button(ui, "Play", 132.0f, 64.0f, 18.0, button_glass(0.0f));
    play.absolute().left((kCardInner - 132.0f) * 0.5f).top((288.0f - 64.0f) * 0.5f);
    stage.child(play);
    return stage;
}

Element photo_stage(Ui& ui) {
    // White with fine vertical stripes, like the kit's grid: thin lines are
    // what shows the glass bending at its rim.
    Element stage = div()
                        .w(pct(100.0f))
                        .h(px(300.0f))
                        .rounded(16.0f)
                        .clip()
                        .bg(rgb(0xF5F5F7));
    constexpr float kStripe = 14.0f;
    for (float x = kStripe * 0.5f; x < kCardInner; x += kStripe) {
        stage.child(div().absolute().left(x).top(0.0f).w(px(1.0f)).h(pct(100.0f))
                        .bg(rgba(0x000000, 28)));
    }

    // The plain backdrop blur next to the glass: both effects in one frame.
    Element chip = div()
                       .absolute()
                       .left(268.0f)
                       .top(96.0f)
                       .w(px(92.0f))
                       .h(px(28.0f))
                       .rounded(14.0f)
                       .bg(rgba(0x000000, 10))
                       .flex()
                       .items_center()
                       .justify_center()
                       .blur(8.0f)
                       .blur_mask(0.0f, 0.0f);
    chip.child(text("blur 8").text_size(12.0f).text_color(rgb(0x171717)));
    stage.child(chip);

    Element panel = div()
                        .absolute()
                        .left(18.0f)
                        .top(130.0f)
                        .w(px(196.0f))
                        .h(px(150.0f))
                        .rounded(22.0f)
                        .p(16.0f)
                        .flex_col()
                        .gap(6.0f)
                        .liquid_glass(card_glass());
    panel.child(text("Now playing").text_size(12.0f).text_color(rgba(0x101018, 170)));
    panel.child(text("Bamboo garden").text_size(18.0f).font_weight(FontWeight::SemiBold)
                    .text_color(rgb(0x101018)));
    panel.child(text("The glass frosts and bends the stripes behind it.")
                    .text_size(12.0f)
                    .text_color(rgba(0x101018, 200))
                    .line_clamp(3));
    stage.child(panel);

    Element actions = div().absolute().left(232.0f).top(140.0f).flex_col().gap(12.0f);
    actions.child(glass_button(ui, "Get started", 132.0f, 40.0f, 14.0, button_glass()));
    actions.child(glass_button(ui, "Clear", 132.0f, 40.0f, 14.0, button_glass(0.0f)));
    actions.child(glass_button(ui, "+", 40.0f, 40.0f, 18.0, button_glass()));
    stage.child(actions);

    Element field = ui.components().create(
        "input", ui,
        Props{}
            .set("name", "glass_input")
            .set("placeholder", "Search the garden…")
            .set("height", 40.0)
            .set("background", "transparent")
            .set("text_color", "#101018")
            .set("placeholder_color", "#3A3A4A")
            .set("border", 0.0)
            .set("radius", 999.0));
    field.absolute().left(18.0f).top(46.0f).w(px(kCardInner - 36.0f));
    field.liquid_glass(input_glass());
    swell_on_hover(field, input_glass());
    stage.child(field);
    return stage;
}

} // namespace

Element liquid_glass_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Liquid glass · demo del kit 1:1 (botón claro sobre rejilla)"));
    card.child(reference_stage(ui));
    card.child(caption(ui, t, "Card, botones e input del kit sobre fondo blanco con rayas"));
    card.child(photo_stage(ui));
    return card;
}

} // namespace text_example