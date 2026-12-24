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

// Discord example · fake voice call
//
// A real modal: the scrim lives in the top paint layer and the panel is centred
// inside it, so it covers all four columns. The buttons only toggle host state,
// which is exactly what keeps the call and the account panel in sync.

#include "ui.hpp"

#include <bamboo/components/overlay/OverlayApi.hpp>

#include <functional>
#include <string>

using namespace bamboo;

namespace discord_example {

namespace {

Element control_button(Ui& ui, const char* svg, const char* text, bool active,
                       Color active_background, std::function<void()> on_click) {
    Element column = div().flex_col().items_center().gap(6.0f);
    Element circle = div()
                         .size(px(52.0f), px(52.0f))
                         .rounded_full()
                         .bg(active ? active_background : dc::kTone)
                         .flex()
                         .items_center()
                         .justify_center()
                         .child(icon(svg, 22.0f, colors::white));

    circle.on_click(std::move(on_click));

    column.child(circle);
    column.child(label(ui, text, 10.5f, active ? dc::kText : dc::kMuted, "medium"));
    return column;
}

} // namespace

Element call_overlay(Ui& ui) {
    const FriendDef* friend_def = selected_friend(ui);
    const ServerDef& server = current_server(ui);
    const bool muted = ui.state().get_bool(kMuted, false);
    const bool deafened = ui.state().get_bool(kDeafened, false);
    const bool camera = ui.state().get_bool(kCamera, false);
    const bool sharing = ui.state().get_bool(kShare, false);

    overlay::OverlayProps scrim;
    scrim.index = kOverlayIndex;
    scrim.background = "#000000";
    scrim.opacity = 0.66f;
    scrim.padding = 24.0f;
    scrim.background = "#000000";
    scrim.state_key = kCall;
    Element root = overlay::build(scrim);

    Element panel = div()
                        .flex_col()
                        .items_center()
                        .gap(12.0f)
                        .w(px(440.0f))
                        .p(24.0f)
                        .rounded(16.0f)
                        .bg(dc::kChat)
                        .border(1.0f, dc::kRail);
    panel.shadow(44.0f, 18.0f, rgba(0x000000, 190));

    panel.child(label(ui, "Llamada de voz", 12.0f, dc::kMuted, "semibold"));

    const std::string title = friend_def ? friend_def->name : server.name;
    const std::string place =
        ui.state().get_string(kCallPlace, friend_def ? "Mensaje directo" : "Sala de voz");

    Element ring = div()
                       .size(px(108.0f), px(108.0f))
                       .rounded_full()
                       .bg(dc::kGreen)
                       .flex()
                       .items_center()
                       .justify_center();
    ring.child(friend_def
                   ? avatar(ui, friend_def->initials, friend_def->color, 96.0f,
                            dc::kGreen)
                   : avatar(ui, server.initials, server.color, 96.0f, dc::kGreen));
    panel.child(ring);

    panel.child(label(ui, title, 22.0f, dc::kText, "bold"));
    if (!place.empty()) panel.child(label(ui, place, 13.0f, dc::kMuted));

    Element status = div().flex().items_center().gap(6.0f);
    status.child(div().size(px(8.0f), px(8.0f)).rounded_full().bg(dc::kGreen));
    status.child(label(ui, "Conectado · 00:42", 13.0f, dc::kChannel));
    panel.child(status);

    // Participants: three demo friends, or you and the friend in a DM call.
    Element participants = div().flex().items_center().gap(6.0f);
    if (friend_def) {
        participants.child(avatar(ui, "JU", dc::kBlurple, 24.0f, dc::kChat, 0));
        participants.child(avatar(ui, friend_def->initials, friend_def->color, 24.0f,
                                  dc::kChat, friend_def->status));
        participants.child(label(ui, "2 participantes", 11.0f, dc::kMuted));
    } else {
        participants.child(avatar(ui, friends()[0].initials, friends()[0].color, 24.0f,
                                  dc::kChat, 0));
        participants.child(avatar(ui, friends()[1].initials, friends()[1].color, 24.0f,
                                  dc::kChat, 0));
        participants.child(avatar(ui, friends()[3].initials, friends()[3].color, 24.0f,
                                  dc::kChat, 0));
        participants.child(label(ui, "4 participantes", 11.0f, dc::kMuted));
    }
    panel.child(participants);

    Element divider = div().h(px(1.0f)).w(pct(100.0f)).bg(dc::kBorder);
    panel.child(divider);

    Element controls = div().flex().items_start().justify_center().gap(10.0f);
    controls.child(control_button(
        ui, ic::kMic, muted ? "Silenciado" : "Silenciar", muted, dc::kRed,
        [&ui, muted] { ui.state().set_bool(kMuted, !muted); }));
    controls.child(control_button(
        ui, ic::kHeadphones, deafened ? "Sordo" : "Ensordecer", deafened, dc::kRed,
        [&ui, deafened] { ui.state().set_bool(kDeafened, !deafened); }));
    controls.child(control_button(
        ui, ic::kVideo, camera ? "Cámara on" : "Cámara", camera, dc::kGreen,
        [&ui, camera] { ui.state().set_bool(kCamera, !camera); }));
    controls.child(control_button(
        ui, ic::kMonitor, sharing ? "Compartiendo" : "Pantalla", sharing, dc::kGreen,
        [&ui, sharing] { ui.state().set_bool(kShare, !sharing); }));
    controls.child(control_button(ui, ic::kClose, "Colgar", true, dc::kRed, [&ui] {
        overlay::hide(ui, kCall);
    }));
    panel.child(controls);

    overlay::dismiss_on_outside(panel, ui, kCall);
    root.child(panel);
    return root;
}

} // namespace discord_example
