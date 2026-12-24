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

// Vibrancy card: the backdrop photo is blurred and then graded (saturation,
// brightness, contrast) and tinted, the way iOS materials and Windows
// Acrylic/Mica read. The presets only change Style::Vibrancy values; there is
// no color or blur magic in the app.

#include "cards.hpp"

#include <bamboo/ui/cursor.hpp>

#include <algorithm>

using namespace bamboo;

namespace text_example {
namespace {

struct VibPreset {
    const char* label;
    float sigma;
    float saturation;
    float brightness;
    float contrast;
    const char* tint; // empty = no tint
    float tint_opacity;
};

constexpr VibPreset kVib[] = {
    {"Thin", 10.0f, 1.5f, 1.05f, 1.0f, "", 0.0f},
    {"Regular", 18.0f, 1.9f, 1.0f, 1.02f, "", 0.0f},
    {"Tinted", 18.0f, 1.6f, 1.0f, 1.0f, "#6D5BFF", 0.28f},
    {"Dark", 22.0f, 1.2f, 0.78f, 1.05f, "#000000", 0.35f},
};

Color parse_hex(std::string_view text, Color fallback) {
    if (text.size() != 7 || text[0] != '#') return fallback;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    const int r = nibble(text[1]) * 16 + nibble(text[2]);
    const int g = nibble(text[3]) * 16 + nibble(text[4]);
    const int b = nibble(text[5]) * 16 + nibble(text[6]);
    if (r < 0 || g < 0 || b < 0) return fallback;
    return Color{uint8_t(r), uint8_t(g), uint8_t(b), 255};
}

} // namespace

Element vibrancy_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Vibrancy · blur + saturación, brillo y tinte"));

    const int mode = std::clamp(ui.state().get_int("vib_mode", 1), 0, 3);
    Element buttons = row().w(pct(100.0f)).gap(6.0f);
    for (int i = 0; i < 4; ++i) {
        Element button = div().px(10.0f).py(4.0f).rounded(7.0f).cursor(Cursor::Hand)
                             .bg(with_alpha(t.primary, mode == i ? 0.20f : 0.06f));
        Element label = text(kVib[i].label);
        label.text_size(11.5f).font_weight(FontWeight::SemiBold)
            .text_color(mode == i ? t.primary : t.fg_muted)
            .text_selectable(false).disable_cursor(Cursor::IBeam);
        button.child(std::move(label));
        button.on_click([&ui, i]() {
            ui.state().set_int("vib_mode", i);
            ui.request_repaint();
        });
        buttons.child(std::move(button));
    }
    card.child(std::move(buttons));

    Vibrancy vib;
    vib.saturation = kVib[mode].saturation;
    vib.brightness = kVib[mode].brightness;
    vib.contrast = kVib[mode].contrast;
    vib.tint = parse_hex(kVib[mode].tint, colors::transparent);
    vib.tint_opacity = kVib[mode].tint_opacity;

    Element stage = div().w(pct(100.0f)).h(px(236.0f)).rounded(16.0f).clip();
    stage.child(div().absolute().left(0.0f).top(0.0f).size_full()
                    .image_path("assets/images/bamboo-garden.jpg"));

    // The material panel: no background of its own, so the blurred/graded
    // photo behind it is what shows through.
    Element panel = div().absolute().left(24.0f).top(26.0f).w(px(300.0f))
                        .p(16.0f).rounded(16.0f)
                        .vibrancy(kVib[mode].sigma, vib)
                        .border(1.0f, rgba(0xFFFFFF, 48)).flex_col().gap(8.0f);
    Element title = text("Material");
    title.text_size(22.0f).font_weight(FontWeight::Bold).text_color(colors::white)
        .leading(1.2f).text_selectable(false).disable_cursor(Cursor::IBeam);
    panel.child(std::move(title));
    Element body = text(
        "El fondo se desenfoca y después se satura, se ajusta y se tiñe. "
        "El contenido del panel se pinta encima del material.");
    body.text_size(12.0f).text_color(rgba(0xFFFFFF, 220)).leading(1.5f)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    panel.child(std::move(body));
    Element chip = div().my(2.0f).px(9.0f).py(4.0f).rounded_full()
                       .bg(with_alpha(colors::white, 0.12f)).w(px(168.0f));
    Element chip_text = text(mode == 2 ? "tinted material" : "vibrancy composite");
    chip_text.text_size(10.5f).text_color(rgba(0xFFFFFF, 230))
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    chip.child(std::move(chip_text));
    panel.child(std::move(chip));
    stage.child(std::move(panel));
    card.child(std::move(stage));

    Element note = text("blur " + std::to_string(kVib[mode].sigma).substr(0, 4) +
                        " · sat " + std::to_string(vib.saturation).substr(0, 4) +
                        " · tint " + std::to_string(vib.tint_opacity).substr(0, 4));
    note.text_size(10.5f).text_color(t.fg_muted).leading(1.4f)
        .text_selectable(false).disable_cursor(Cursor::IBeam);
    card.child(std::move(note));
    return card;
}

} // namespace text_example