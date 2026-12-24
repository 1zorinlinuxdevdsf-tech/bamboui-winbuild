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

// Discord example · channel sidebar
//
// Server header, quick search, the scrolling channel groups and the account
// panel pinned to the bottom. Switching server in the rail reuses this file:
// the rows simply read the selected server from host state.

#include "ui.hpp"

#include <bamboo/components/overlay/OverlayApi.hpp>

using namespace bamboo;

namespace discord_example {

namespace {

Element category(Ui& ui, const char* title) {
    Element row = div()
                      .flex()
                      .items_center()
                      .justify_between()
                      .px(8.0f)
                      .pt(14.0f)
                      .pb(4.0f)
                      .full_width();
    row.child(label(ui, title, 11.0f, dc::kMuted, "semibold"));
    row.child(icon(ic::kPlus, 14.0f, dc::kMuted));
    return row;
}

Element channel_row(Ui& ui, const std::string& name, bool selected, bool unread) {
    Element row = div()
                      .flex()
                      .items_center()
                      .gap(6.0f)
                      .h(px(32.0f))
                      .px(8.0f)
                      .full_width()
                      .rounded(4.0f)
                      .bg(selected ? dc::kActive : colors::transparent);

    row.child(label(ui, "#", 18.0f, selected ? dc::kText : dc::kFaint));
    Element title = label(ui, name, 15.0f, selected ? dc::kText : dc::kMuted,
                          selected ? "medium" : "regular");
    title.grow(1.0f);
    row.child(title);

    if (unread) {
        row.child(div().size(px(8.0f), px(8.0f)).rounded_full().bg(dc::kText));
    }



    row.on_click([&ui, name] {
        ui.state().set_string(kChannel, name);
        ui.state().set_string(kFriend, "");
    });
    return row;
}

Element voice_row(Ui& ui, const ServerDef& server, const char* name) {
    Element row = div()
                      .flex()
                      .items_center()
                      .gap(6.0f)
                      .h(px(32.0f))
                      .px(8.0f)
                      .full_width()
                      .rounded(4.0f);
    row.child(icon(ic::kVolume, 18.0f, dc::kFaint));
    Element title = label(ui, name, 15.0f, dc::kMuted);
    title.grow(1.0f);
    row.child(title);



    row.on_click([&ui, voice_name = std::string(name)] {
        ui.state().set_string(kCallPlace, voice_name);
        overlay::show(ui, kCall);
        ui.state().set_bool(kMuted, false);
        ui.state().set_bool(kDeafened, false);
        ui.state().set_bool(kCamera, false);
        ui.state().set_bool(kShare, false);
    });
    return row;
}

Element account_panel(Ui& ui) {
    const bool muted = ui.state().get_bool(kMuted, false);
    const bool deafened = ui.state().get_bool(kDeafened, false);

    Element panel = div()
                        .flex()
                        .items_center()
                        .gap(8.0f)
                        .h(px(52.0f))
                        .px(8.0f)
                        .full_width()
                        .bg(dc::kPanelAlt);

    panel.child(avatar(ui, "JU", dc::kBlurple, 32.0f, dc::kPanelAlt, 0));

    Element identity = div().flex_col().grow(1.0f).gap(0.0f);
    identity.child(label(ui, "julian", 14.0f, dc::kText, "semibold"));
    identity.child(label(ui, "#0001", 11.0f, dc::kMuted));
    panel.child(identity);

    panel.child(icon_button(ic::kMic, 17.0f, 28.0f,
                            muted ? dc::kRed : dc::kChannel, dc::kHover,
                            [&ui, muted] { ui.state().set_bool(kMuted, !muted); }));
    panel.child(icon_button(ic::kHeadphones, 17.0f, 28.0f,
                            deafened ? dc::kRed : dc::kChannel, dc::kHover,
                            [&ui, deafened] {
                                ui.state().set_bool(kDeafened, !deafened);
                            }));
    panel.child(icon_button(ic::kSettings, 17.0f, 28.0f, dc::kChannel, dc::kHover));
    return panel;
}

} // namespace

Element channel_sidebar(Ui& ui) {
    const ServerDef& server = current_server(ui);
    const std::string active_channel = selected_channel(ui);
    const bool dm_open = selected_friend(ui) != nullptr;

    Element sidebar = div().flex_col().w(px(240.0f)).bg(dc::kPanel);

    // Server name and the chevron that would open the server menu.
    Element header = div()
                         .flex()
                         .items_center()
                         .gap(6.0f)
                         .h(px(48.0f))
                         .px(16.0f)
                         .full_width();
    header.child(label(ui, server.name, 15.0f, dc::kText, "semibold"));
    header.child(icon(ic::kChevronDown, 16.0f, dc::kMuted));
    header.child(div().grow(1.0f));
    sidebar.child(header);

    // Quick switcher look-alike; the real one is a command palette, here it is
    // just the familiar surface so the column reads as Discord.
    Element search = div()
                         .flex()
                         .items_center()
                         .gap(4.0f)
                         .h(px(30.0f))
                         .mx(8.0f)
                         .px(8.0f)
                         .rounded(4.0f)
                         .bg(dc::kRail);
    search.child(icon(ic::kSearch, 14.0f, dc::kMuted));
    search.child(label(ui, "Buscar", 13.0f, dc::kMuted));
    sidebar.child(search);

    ScrollOptions options;
    options.enabled = true;
    options.mode = ScrollbarMode::Auto;
    options.width = 4.0f;
    options.hover_width = 8.0f;
    options.inset = 2.0f;
    options.reserve_space = false;
    options.thumb_color = dc::kTone;

    Element list = div().flex_col().grow(1.0f).basis(px(0.0f)).gap(2.0f).px(8.0f);
    list.scroll_options(options);

    list.child(category(ui, "CANALES DE TEXTO"));
    for (const char* channel : server.channels) {
        const bool selected = !dm_open && active_channel == channel;
        list.child(channel_row(ui, channel, selected, false));
    }

    list.child(category(ui, "CANALES DE VOZ"));
    for (const char* voice : server.voice) {
        list.child(voice_row(ui, server, voice));
    }

    // A small hint of who is already sitting in the first voice room.
    if (&server == &servers().front()) {
        Element inside = div()
                             .flex()
                             .items_center()
                             .gap(4.0f)
                             .pl(28.0f)
                             .pt(2.0f)
                             .pb(6.0f);
        inside.child(avatar(ui, "AR", friends()[0].color, 20.0f, dc::kPanel, 0));
        inside.child(avatar(ui, "MC", friends()[1].color, 20.0f, dc::kPanel, 0));
        inside.child(label(ui, "3 en llamada", 11.0f, dc::kMuted));
        list.child(inside);
    }

    sidebar.child(list);
    sidebar.child(account_panel(ui));
    return sidebar;
}

} // namespace discord_example
