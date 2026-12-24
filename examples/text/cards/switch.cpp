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

// Switch card: pill or square track, rounded or circular thumb, and whatever
// should live inside the thumb.

#include "cards.hpp"

#include <bamboo/components/icon/IconPack.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>

#include <node_modules/@proicons/react>

using namespace bamboo;

namespace text_example {

Element switch_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Switch · radio, colores y contenido configurables"));

    const auto label = [&ui](const char* value) {
        return ui.components().create(
            "text", ui, Props{}.set("value", value).set("size", 13.0));
    };

    // Variant state is host-owned too: a click flips it in State, the next
    // build reads it back and the clip travels between the two targets.
    const auto bind = [&ui](toggle::SwitchProps& props, const char* key, bool initial) {
        props.checked = ui.state().get_bool(key, initial);
        props.on_change = [&ui, key](bool next) { ui.state().set_bool(key, next); };
    };

    // Host-owned values, like the checkbox card.
    const bool wifi = ui.state().get_bool("switch_wifi", true);
    const bool dark = ui.state().get_bool("switch_dark", false);

    Element stateful_row = div().flex().wrap().items_center().gap(16.0f).w(pct(100.0f));

    toggle::SwitchProps wifi_switch;
    wifi_switch.checked = wifi;
    wifi_switch.on_change = [&ui](bool next) { ui.state().set_bool("switch_wifi", next); };
    stateful_row.child(toggle::build(wifi_switch, ui));
    stateful_row.child(label("Wi-Fi"));

    toggle::SwitchProps dark_switch;
    dark_switch.checked = dark;
    dark_switch.track_on_color = "success";
    dark_switch.thumb_on_color = "bg";
    dark_switch.on_change = [&ui](bool next) { ui.state().set_bool("switch_dark", next); };
    stateful_row.child(toggle::build(dark_switch, ui));
    stateful_row.child(label("Modo oscuro"));
    card.child(stateful_row);

    // One variant per knob: track corners, thumb corners, size, border and the
    // content drawn inside the thumb.
    Element variants = div().flex().wrap().items_center().gap(12.0f).w(pct(100.0f));

    toggle::SwitchProps off;
    bind(off, "switch_variant_off", false);
    variants.child(toggle::build(off, ui));

    toggle::SwitchProps on;
    bind(on, "switch_variant_on", true);
    variants.child(toggle::build(on, ui));

    toggle::SwitchProps square;
    bind(square, "switch_variant_square", true);
    square.width = 46.0f;
    square.height = 24.0f;
    square.radius = 0.0f;
    square.thumb_radius = 3.0f;
    square.thumb_color = "surface";
    variants.child(toggle::build(square, ui));

    toggle::SwitchProps with_tick;
    bind(with_tick, "switch_variant_tick", true);
    with_tick.thumb = icons::read_svg(icons::proicons::checkmark.path);
    with_tick.thumb_content_size = 12.0f;
    with_tick.thumb_content_color = "#0b0b0b";
    variants.child(toggle::build(with_tick, ui));

    toggle::SwitchProps thick;
    bind(thick, "switch_variant_thick", true);
    thick.border_width = 2.0f;
    thick.border_color = "border";
    thick.thumb_radius = 6.0f;
    thick.track_color = "#202020";
    variants.child(toggle::build(thick, ui));

    // Same switch, but a plain element occupies the thumb instead of a circle.
    toggle::SwitchProps shaped;
    bind(shaped, "switch_variant_shaped", true);
    shaped.thumb_color = "surface";
    shaped.thumb_radius = 2.0f;
    Element dot = div().w(px(10.0f)).h(px(10.0f)).bg(t.primary).rounded(3.0f);
    variants.child(toggle::build(shaped, dot, ui));

    toggle::SwitchProps disabled;
    disabled.checked = true;
    disabled.disabled = true;
    variants.child(toggle::build(disabled, ui));

    card.child(variants);
    return card;
}

} // namespace text_example
