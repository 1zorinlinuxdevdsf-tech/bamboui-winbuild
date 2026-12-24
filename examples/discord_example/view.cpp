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

// Discord example · root view
//
// One row, four columns and one optional overlay. Each column is its own file.
// The columns are nested in rows so every resize bar controls exactly its two
// neighbours: rail | rest, channels | conversation, chat | friends.

#include "ui.hpp"

#include <bamboo/components/overlay/OverlayApi.hpp>
#include <bamboo/components/resize/ResizeApi.hpp>

using namespace bamboo;

namespace discord_example {

namespace {

resize::ResizeProps divider(float ratio, float min_a, float min_b,
                            const char* key) {
    resize::ResizeProps bar;
    bar.axis = resize::ResizeAxis::Horizontal;
    // Single border between the panels: no lane, just the line itself, so the
    // two neighbours sit against each other and the border is the handle.
    bar.handle = resize::ResizeHandle::Hairline;
    // 6 px grab area, 1 px painted border: panels touch (no separation) but
    // the border stays easy to grab.
    bar.thickness = 6.0f;
    bar.line_thickness = 1.0f;
    bar.line_color = "border";
    bar.ratio = ratio;
    bar.min_a = min_a;
    bar.min_b = min_b;
    bar.radius = 0.0f;
    bar.key = key;
    return bar;
}

} // namespace

Element build_discord(Ui& ui) {
    Element root = div().flex().size_full().bg(dc::kChat);

    // The rail sits next to a growing row that owns the three content
    // columns, so dragging its bar never changes the chat/friends ratio.
    Element rest = div().flex().grow(1.0f).basis(px(0.0f));
    Element conversation = div().flex().grow(1.0f).basis(px(0.0f));
    conversation.child(chat_area(ui));
    conversation.child(resize::build(divider(0.684f, 420.0f, 300.0f,
                                            "discord_chat_friends")));
    conversation.child(friends_panel(ui));

    rest.child(channel_sidebar(ui));
    rest.child(resize::build(divider(0.201f, 220.0f, 520.0f,
                                     "discord_channels_chat")));
    rest.child(conversation);

    root.child(server_rail(ui));
    root.child(resize::build(divider(0.0565f, 72.0f, 760.0f,
                                     "discord_rail_channels")));
    root.child(rest);

    // The call lives next to the columns, not inside one, so its scrim covers
    // the whole window and the pointer never reaches the chat underneath.
    if (overlay::open(ui, kCall)) root.child(call_overlay(ui));
    return root;
}

} // namespace discord_example
