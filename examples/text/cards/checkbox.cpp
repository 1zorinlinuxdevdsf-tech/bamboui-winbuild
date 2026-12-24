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

// Checkbox card: square by default, with configurable corners and any SVG tick.

#include "cards.hpp"

#include <bamboo/components/checkbox/CheckboxApi.hpp>
#include <bamboo/components/icon/IconPack.hpp>

// Generated from node_modules/@proicons/*.svg; the checkmark handle carries
// its own asset path.
#include <node_modules/@proicons/react>

#include <string>

using namespace bamboo;

namespace text_example {

Element checkbox_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Checkbox · cuadrado · radio y tick SVG configurables"));

    const auto label = [&ui](const char* value) {
        return ui.components().create(
            "text", ui, Props{}.set("value", value).set("size", 13.0));
    };

    // Variant state is host-owned too: a click flips it in State, the next
    // build reads it back and the clip grows the tick toward the new target.
    const auto bind = [&ui](checkbox::CheckboxProps& props, const char* key, bool initial) {
        props.checked = ui.state().get_bool(key, initial);
        props.on_change = [&ui, key](bool next) { ui.state().set_bool(key, next); };
    };

    // Host-owned values: the window keeps them across a reload.
    const bool terms = ui.state().get_bool("check_terms", false);
    const bool news = ui.state().get_bool("check_news", false);

    Element stateful_row = div().flex().wrap().items_center().gap(16.0f).w(pct(100.0f));

    checkbox::CheckboxProps terms_box;
    terms_box.checked = terms;
    terms_box.size = 20.0f;
    terms_box.background = terms ? "#f5f5f5" : "";
    terms_box.check_color = "#0b0b0b";
    terms_box.on_change = [&ui](bool next) { ui.state().set_bool("check_terms", next); };
    stateful_row.child(checkbox::build(terms_box, ui));
    stateful_row.child(label("Acepto los terminos"));

    checkbox::CheckboxProps news_box;
    news_box.checked = news;
    news_box.background = news ? "primary" : "";
    news_box.border_color = "primary";
    news_box.check_color = "primary_fg";
    news_box.on_change = [&ui](bool next) { ui.state().set_bool("check_news", next); };
    stateful_row.child(checkbox::build(news_box, ui));
    stateful_row.child(label("Recibir novedades"));
    card.child(stateful_row);

    // Every manifest prop once: corners, border, size, tick side and a tick
    // taken from the icon package instead of the built-in polyline.
    Element variants = div().flex().wrap().items_center().gap(12.0f).w(pct(100.0f));

    checkbox::CheckboxProps square_off;
    bind(square_off, "check_variant_off", false);
    variants.child(checkbox::build(square_off, ui));

    checkbox::CheckboxProps square_on;
    bind(square_on, "check_variant_on", true);
    variants.child(checkbox::build(square_on, ui));

    checkbox::CheckboxProps rounded_on;
    bind(rounded_on, "check_variant_rounded", true);
    rounded_on.radius = 5.0f;
    rounded_on.background = "#202020";
    variants.child(checkbox::build(rounded_on, ui));

    checkbox::CheckboxProps circle_on;
    bind(circle_on, "check_variant_circle", true);
    circle_on.radius = 999.0f;
    circle_on.background = "success";
    circle_on.border_color = "success";
    circle_on.check_color = "bg";
    variants.child(checkbox::build(circle_on, ui));

    checkbox::CheckboxProps thick_border;
    bind(thick_border, "check_variant_thick", false);
    thick_border.border_width = 2.0f;
    thick_border.border_color = "#ffffff";
    variants.child(checkbox::build(thick_border, ui));

    checkbox::CheckboxProps large_on;
    bind(large_on, "check_variant_large", true);
    large_on.size = 26.0f;
    large_on.radius = 7.0f;
    large_on.check_size = 20.0f;
    variants.child(checkbox::build(large_on, ui));

    checkbox::CheckboxProps package_tick;
    bind(package_tick, "check_variant_package", true);
    package_tick.check = icons::read_svg(icons::proicons::checkmark.path);
    package_tick.check_color = "primary";
    variants.child(checkbox::build(package_tick, ui));

    checkbox::CheckboxProps disabled_on;
    disabled_on.checked = true;
    disabled_on.disabled = true;
    variants.child(checkbox::build(disabled_on, ui));

    card.child(variants);
    return card;
}

} // namespace text_example
