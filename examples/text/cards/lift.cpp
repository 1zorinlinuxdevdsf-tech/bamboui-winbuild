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

// Lift card: one paint-only clip, three triggers. The card only decides what
// raises an element; the motion is data in animations/global/lift.json.

#include "cards.hpp"

#include <bamboo/anim/Lift.hpp>

using namespace bamboo;

namespace text_example {

Element lift_card(Ui& ui) {
    const Theme& t = ui.theme();
    Element card = card_surface(t);
    card.child(caption(ui, t, "Levantamiento · hover, click y código sobre el mismo clip"));

    const auto button = [&ui](const char* label) {
        Props props;
        props.set("value", label);
        props.set("compact", true);
        return ui.components().create("button", ui, props);
    };

    Element row = div().flex().wrap().items_center().justify_center().gap(12.0f).w(pct(100.0f));
    card.child(row);

    Element hover = button("Pasa el cursor");
    lift(ui, hover, {.component = "button", .trigger = LiftTrigger::Hover});
    row.child(hover);

    Element click = button("Click para levantar");
    lift(ui, click, {.component = "button", .trigger = LiftTrigger::Click});
    row.child(click);

    // Manual: the handle is captured by the code, so a second control can lift
    // this one without the pointer ever touching it.
    Element manual = button("Levantar desde código");
    const LiftHandle handle =
        lift(ui, manual, {.component = "button", .trigger = LiftTrigger::Manual});
    row.child(manual);

    Element trigger = button("Alternar");
    trigger.on_click([handle] { handle.toggle(); });
    row.child(trigger);

    Element note = ui.components().create(
        "text", ui,
        Props{}
            .set("value", "Solo cambia el paint: el layout y el hit-test no se mueven.")
            .set("size", 11.0)
            .set("align", "center"));
    note.text_color(t.fg_muted).w(pct(100.0f));
    card.child(note);

    return card;
}

} // namespace text_example
