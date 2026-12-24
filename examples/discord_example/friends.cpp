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

// Discord example · friends panel
//
// The right column: heading, filter tabs and the scrollable friend list. A row
// opens a direct message in the chat column, which also highlights the row.

#include "ui.hpp"

#include <string>

using namespace bamboo;

namespace discord_example {

namespace {

const char* const kTabs[] = {"En línea", "Todos", "Pendientes", "Bloqueados"};

bool visible_in_tab(const FriendDef& friend_def, const std::string& tab) {
    if (tab == "Todos") return true;
    if (tab == "Pendientes" || tab == "Bloqueados") return false;
    return friend_def.status != 3;
}

Element friend_row(Ui& ui, const FriendDef& friend_def, bool selected) {
    Element row = div()
                      .flex()
                      .items_center()
                      .gap(10.0f)
                      .p(8.0f)
                      .full_width()
                      .rounded(6.0f)
                      .bg(selected ? dc::kActive : colors::transparent);
    row.child(avatar(ui, friend_def.initials, friend_def.color, 32.0f, dc::kPanel,
                      friend_def.status));

    Element body = div().flex_col().gap(1.0f).grow(1.0f).basis(px(0.0f));
    body.child(label(ui, friend_def.name, 14.5f, dc::kText, "semibold"));
    Element activity = label(ui, friend_def.activity, 12.0f, dc::kMuted);
    activity.line_clamp(1);
    body.child(activity);
    row.child(body);

    row.child(icon(ic::kMessage, 16.0f, dc::kMuted));



    const std::string name = friend_def.name;
    row.on_click([&ui, name] {
        ui.state().set_string(kFriend, name);
        ui.state().set_string(kChannel, selected_channel(ui));
    });
    return row;
}

} // namespace

Element friends_panel(Ui& ui) {
    std::string tab = ui.state().get_string(kFriendsTab, "En línea");
    bool known_tab = false;
    for (const char* candidate : kTabs) {
        if (tab == candidate) known_tab = true;
    }
    if (!known_tab) tab = kTabs[0];

    const FriendDef* open_dm = selected_friend(ui);
    int online_count = 0;
    for (const FriendDef& friend_def : friends()) {
        if (friend_def.status != 3) ++online_count;
    }

    Element panel = div().flex_col().w(px(300.0f)).bg(dc::kPanel);

    Element header = div()
                         .flex()
                         .items_center()
                         .gap(8.0f)
                         .px(16.0f)
                         .pt(16.0f)
                         .pb(4.0f)
                         .full_width();
    header.child(label(ui, "Amigos", 16.0f, dc::kText, "semibold"));
    header.child(div().grow(1.0f));
    header.child(label(ui, std::to_string(online_count) + " en línea", 12.0f,
                       dc::kMuted));
    panel.child(header);

    Element tabs = div().flex().items_center().gap(2.0f).px(12.0f).pb(8.0f).full_width();
    for (const char* candidate : kTabs) {
        const bool selected = tab == candidate;
        Element item = div()
                           .px(6.0f)
                           .py(4.0f)
                           .rounded(4.0f)
                           .bg(selected ? dc::kActive : colors::transparent)
                           .child(label(ui, candidate, 11.0f,
                                        selected ? dc::kText : dc::kMuted,
                                        selected ? "medium" : "regular"));
        if (!selected) {

        }
        const std::string next_tab = candidate;
        item.on_click([&ui, next_tab] {
            ui.state().set_string(kFriendsTab, next_tab);
        });
        tabs.child(item);
    }
    panel.child(tabs);

    ScrollOptions scroll;
    scroll.enabled = true;
    scroll.mode = ScrollbarMode::Auto;
    scroll.width = 4.0f;
    scroll.hover_width = 8.0f;
    scroll.inset = 2.0f;
    scroll.reserve_space = false;
    scroll.thumb_color = dc::kTone;

    Element list = div().flex_col().grow(1.0f).basis(px(0.0f)).gap(2.0f).px(8.0f);
    list.scroll_options(scroll);

    int shown = 0;
    for (const FriendDef& friend_def : friends()) {
        if (visible_in_tab(friend_def, tab)) ++shown;
    }

    Element group = div().flex().items_center().full_width().px(8.0f).pt(8.0f).pb(2.0f);
    const std::string heading =
        (tab == "En línea" ? std::string("EN LÍNEA — ") : std::string(tab) + " — ") +
        std::to_string(shown);
    group.child(label(ui, heading, 11.0f, dc::kMuted, "semibold"));
    list.child(group);

    for (const FriendDef& friend_def : friends()) {
        if (!visible_in_tab(friend_def, tab)) continue;
        const bool selected = open_dm && std::string(open_dm->name) == friend_def.name;
        list.child(friend_row(ui, friend_def, selected));
    }

    if (shown == 0) {
        Element empty = div()
                            .flex_col()
                            .items_center()
                            .gap(6.0f)
                            .p(24.0f)
                            .full_width();
        empty.child(icon(ic::kUsers, 28.0f, dc::kFaint));
        empty.child(label(ui, tab == "Pendientes" ? "No hay solicitudes pendientes."
                                                  : "Nadie en esta lista.",
                          13.0f, dc::kMuted, "regular", false));
        list.child(empty);
    }

    panel.child(list);
    return panel;
}

} // namespace discord_example
