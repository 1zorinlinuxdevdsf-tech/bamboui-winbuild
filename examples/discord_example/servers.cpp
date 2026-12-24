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

// Discord example · server rail
//
// The narrow column on the far left: home, one circle per server and the
// add/explore/download actions at the bottom. Selected servers become rounded
// squares and grow the white pill on the rail edge.

#include "ui.hpp"

using namespace bamboo;

namespace discord_example {

namespace {

// A 48 px rail action. The white pill is an absolute child offset left so it
// sits on the rail edge even though the icon itself is centered.
Element server_icon(Ui& ui, const ServerDef& server, int index, bool selected) {
    Element button = div()
                         .size(px(48.0f), px(48.0f))
                         .rounded(selected ? 16.0f : 24.0f)
                         .bg_gradient(server.color,
                                      mix(server.color, colors::black, 0.28f), 135.0f)
                         .flex()
                         .items_center()
                         .justify_center();
    button.child(label(ui, server.initials, 15.0f, colors::white, "semibold"));

    if (selected) {
        button.child(div()
                         .absolute()
                         .left(-12.0f)
                         .top(8.0f)
                         .size(px(4.0f), px(32.0f))
                         .rounded_full()
                         .bg(dc::kText));
    }



    button.on_click([&ui, index] {
        ui.state().set_int(kServer, index);
        ui.state().set_string(kChannel, servers()[size_t(index)].channels.front());
        ui.state().set_string(kFriend, "");
    });
    return button;
}

Element rail_action(const char* svg, Color tint) {
    return div()
        .size(px(48.0f), px(48.0f))
        .rounded_full()
        .bg(dc::kPanel)
        .flex()
        .items_center()
        .justify_center()
        .child(icon(svg, 22.0f, tint));
}

} // namespace

Element server_rail(Ui& ui) {
    const int active = selected_server(ui);

    Element rail = div()
                       .flex_col()
                       .w(px(72.0f))
                       .bg(dc::kRail)
                       .items_center()
                       .py(12.0f)
                       .gap(8.0f);

    // Home opens the first server in this demo, but it keeps its own place in
    // the rail the way Discord's home button does.
    Element home = div()
                       .size(px(48.0f), px(48.0f))
                       .rounded_full()
                       .bg(dc::kPanel)
                       .flex()
                       .items_center()
                       .justify_center();
    home.child(icon(ic::kHome, 24.0f, dc::kTextSoft));
    home.on_click([&ui] {
        ui.state().set_int(kServer, 0);
        ui.state().set_string(kChannel, servers().front().channels.front());
        ui.state().set_string(kFriend, "");
    });

    rail.child(home);

    rail.child(div().size(px(32.0f), px(2.0f)).rounded(1.0f).bg(dc::kPanel));

    for (int index = 0; index < int(servers().size()); ++index) {
        rail.child(server_icon(ui, servers()[size_t(index)], index, index == active));
    }

    rail.child(div()
                   .size(px(48.0f), px(48.0f))
                   .rounded_full()
                   .bg(dc::kPanel)
                   .flex()
                   .items_center()
                   .justify_center()
                   .child(icon(ic::kPlus, 22.0f, dc::kGreen)));

    // Push the lower actions to the bottom of the rail.
    rail.child(div().grow(1.0f));

    rail.child(rail_action(ic::kCompass, dc::kGreen));
    rail.child(rail_action(ic::kDownload, dc::kMuted));

    return rail;
}

} // namespace discord_example
