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

// Grain card: film noise + ordered dithering over the panel's own painted
// content (gradient + text). The effect is a post-content barrier, so it
// textures exactly what the panel drew; the rounded corners and clip hold.
// The buttons switch presets through the same API any app would use.

#include "cards.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>

using namespace bamboo;

namespace text_example {
namespace {

struct GrainPreset {
    const char* label;
    float intensity;
    float dither;
    float speed;
};

constexpr GrainPreset kPresets[] = {
    {"Off", 0.0f, 0.0f, 0.0f},
    {"Film", 0.10f, 0.0f, 0.0f},
    {"Dither", 0.025f, 0.35f, 0.0f},
    {"Animate", 0.09f, 0.12f, 2.5f},
};

} // namespace

Element grain_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Grano · noise + dithering sobre lo ya pintado"));

    const int mode = std::clamp(ui.state().get_int("grain_mode", 1), 0, 3);
    Element buttons = row().w(pct(100.0f)).gap(6.0f);
    for (int i = 0; i < 4; ++i) {
        Element button = div().px(10.0f).py(4.0f).rounded(7.0f).cursor(Cursor::Hand)
                             .bg(with_alpha(t.primary, mode == i ? 0.20f : 0.06f));
        Element label = text(kPresets[i].label);
        label.text_size(11.5f).font_weight(FontWeight::SemiBold)
            .text_color(mode == i ? t.primary : t.fg_muted)
            .text_selectable(false).disable_cursor(Cursor::IBeam);
        button.child(std::move(label));
        button.on_click([&ui, i]() {
            ui.state().set_int("grain_mode", i);
            ui.request_repaint();
        });
        buttons.child(std::move(button));
    }
    card.child(std::move(buttons));

    Grain grain;
    grain.intensity = kPresets[mode].intensity;
    grain.scale = 1.0f;
    grain.dither = kPresets[mode].dither;
    grain.speed = kPresets[mode].speed;

    Element panel = div().w(pct(100.0f)).h(px(180.0f)).rounded(14.0f).clip()
                        .bg_gradient(rgb(0x11162B), rgb(0x4C3AA8), 25.0f)
                        .p(18.0f).flex_col().gap(8.0f);
    Element title = text("Grano y dithering");
    title.text_size(22.0f).font_weight(FontWeight::Bold).text_color(colors::white)
        .leading(1.2f).text_selectable(false).disable_cursor(Cursor::IBeam);
    panel.child(std::move(title));
    Element body = text(
        "El panel se captura después de pintarse, así que el ruido y el "
        "dithering alcanzan el gradiente y este texto. Los bordes redondeados "
        "se respetan.");
    body.text_size(12.5f).text_color(rgba(0xFFFFFF, 200)).leading(1.5f)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    panel.child(std::move(body));
    Element chip = div().my(2.0f).px(9.0f).py(4.0f).rounded_full()
                       .bg(with_alpha(colors::white, 0.11f)).w(px(148.0f));
    Element chip_text = text(mode == 3 ? "animated · 30 Hz" : "post-content pass");
    chip_text.text_size(10.5f).text_color(rgba(0xFFFFFF, 220))
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    chip.child(std::move(chip_text));
    panel.child(std::move(chip));

    // The API call under test: one struct, no renderer changes in the app.
    panel.grain(grain);
    card.child(std::move(panel));

    Element note = text("intensity " + std::to_string(grain.intensity).substr(0, 4) +
                        " · dither " + std::to_string(grain.dither).substr(0, 4) +
                        " · speed " + std::to_string(grain.speed).substr(0, 3));
    note.text_size(10.5f).text_color(t.fg_muted).leading(1.4f)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    card.child(std::move(note));
    return card;
}

} // namespace text_example