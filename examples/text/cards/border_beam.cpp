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

// Border beam card: a conic gradient border with a travelling bright arc and
// a soft glow. The colors are chosen by the app (the engine leaves them empty
// and falls back to the theme); the mode buttons only change Style::BorderBeam
// parameters through the public API. Post-content and capture-free.

#include "cards.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>

using namespace bamboo;

namespace text_example {
namespace {

struct BeamPreset {
    const char* label;
    float width;
    float glow;
    float speed;
    float softness;
    float beam;
};

constexpr BeamPreset kBeams[] = {
    {"Off", 0.0f, 0.0f, 0.0f, 0.35f, 0.0f},
    {"Gradient", 1.5f, 6.0f, 0.18f, 1.2f, 0.0f},
    {"Beam", 1.5f, 8.0f, 0.45f, 0.35f, 0.9f},
};

} // namespace

Element border_beam_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Border beam · borde degradado + glow"));

    const int mode = std::clamp(ui.state().get_int("beam_mode", 2), 0, 2);
    Element buttons = row().w(pct(100.0f)).gap(6.0f);
    for (int i = 0; i < 3; ++i) {
        Element button = div().px(10.0f).py(4.0f).rounded(7.0f).cursor(Cursor::Hand)
                             .bg(with_alpha(t.primary, mode == i ? 0.20f : 0.06f));
        Element label = text(kBeams[i].label);
        label.text_size(11.5f).font_weight(FontWeight::SemiBold)
            .text_color(mode == i ? t.primary : t.fg_muted)
            .text_selectable(false).disable_cursor(Cursor::IBeam);
        button.child(std::move(label));
        button.on_click([&ui, i]() {
            ui.state().set_int("beam_mode", i);
            ui.request_repaint();
        });
        buttons.child(std::move(button));
    }
    card.child(std::move(buttons));

    BorderBeam beam;
    beam.width = kBeams[mode].width;
    beam.glow = kBeams[mode].glow;
    beam.glow_strength = 0.55f;
    beam.speed = kBeams[mode].speed;
    beam.softness = kBeams[mode].softness;
    beam.beam = kBeams[mode].beam;
    // The engine defaults these to the theme when transparent; here the app
    // picks the violet/cyan pair you see in AI composers.
    beam.from = rgb(0x8B5CF6);
    beam.to = rgb(0x22D3EE);

    // Padding + clip so the glow stays inside the card and does not bleed
    // over its neighbours. The beam node itself is the panel.
    Element stage = div().w(pct(100.0f)).p(20.0f).clip();
    Element panel = div().w(pct(100.0f)).h(px(176.0f)).rounded(18.0f).clip()
                        .bg(rgb(0x0C0E16)).p(18.0f).flex_col().gap(9.0f)
                        .border(1.0f, with_alpha(colors::white, 0.06f));
    Element title = text("Border beam");
    title.text_size(22.0f).font_weight(FontWeight::Bold).text_color(colors::white)
        .leading(1.2f).text_selectable(false).disable_cursor(Cursor::IBeam);
    panel.child(std::move(title));
    Element body = text(
        "Un gradiente cónico recorre el borde; el arco brillante viaja con "
        "speed y el glow cae fuera de la silueta. Todo sale de "
        "Style::BorderBeam, sin tocar el renderer.");
    body.text_size(12.5f).text_color(rgba(0xFFFFFF, 190)).leading(1.5f)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    panel.child(std::move(body));
    Element chip = div().my(2.0f).px(9.0f).py(4.0f).rounded_full()
                       .bg(with_alpha(colors::white, 0.11f)).w(px(170.0f));
    Element chip_text = text(mode == 0 ? "sin efecto" : "post-content · sin captura");
    chip_text.text_size(10.5f).text_color(rgba(0xFFFFFF, 220))
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    chip.child(std::move(chip_text));
    panel.child(std::move(chip));

    panel.border_beam(beam);
    stage.child(std::move(panel));
    card.child(std::move(stage));

    Element note = text("width " + std::to_string(beam.width).substr(0, 3) +
                        " · glow " + std::to_string(beam.glow).substr(0, 3) +
                        " · speed " + std::to_string(beam.speed).substr(0, 4));
    note.text_size(10.5f).text_color(t.fg_muted).leading(1.4f)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    card.child(std::move(note));
    return card;
}

} // namespace text_example