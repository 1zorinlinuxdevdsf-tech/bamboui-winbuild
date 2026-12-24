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

// Discord example · shared chrome and demo data
//
// Everything that more than one panel needs lives here: the palette in ui.hpp,
// the host-state lookups, the avatar/icon helpers and the demo servers and
// friends. Each panel is a separate translation unit, so editing the chat does
// not recompile the call overlay.

#include "ui.hpp"

#include <bamboo/components/icon/IconApi.hpp>

#include <algorithm>

using namespace bamboo;

namespace discord_example {

namespace {

std::vector<ServerDef> make_servers() {
    return {
        {"Bamboo Studio", "BS", dc::kBlurple,
         "Diseño y código nativo, sin Rust.",
         {"general", "anuncios", "diseno", "backend", "random"},
         {"Sala de voz", "Pair programming"}},
        {"Pixel Forge", "PF", dc::kOrange,
         "Sprites, tiles y shaders.",
         {"general", "arte", "sprites", "feedback"},
         {"Estudio"}},
        {"Café Código", "CC", dc::kGreen,
         "Café, dudas y memes de compilación.",
         {"general", "memes", "preguntas", "recursos"},
         {"Tertulia"}},
        {"Game Night", "GN", dc::kPink,
         "Partidas y clips de la semana.",
         {"general", "clips", "lfg", "torneos"},
         {"Party 1", "Party 2"}},
    };
}

std::vector<FriendDef> make_friends() {
    return {
        {"Alex Rivera", "AR", "alex", "Jugando a Hollow Knight", dc::kBlue, 0},
        {"Mia Chen", "MC", "mia", "Programando en C++20", dc::kPink, 0},
        {"Theo Grant", "TG", "theo", "Viendo BamboUI · release", dc::kGreen, 0},
        {"Noah Diaz", "ND", "noah", "En llamada en Sala de voz", dc::kOrange, 0},
        {"Ivy Ross", "IR", "ivy", "Estudiando WGSL", dc::kPurple, 0},
        {"Luna Park", "LP", "luna", "Escuchando lofi beats", dc::kYellow, 1},
        {"Kai Mori", "KM", "kai", "No molestar", dc::kRed, 2},
        {"Sam Lee", "SL", "sam", "Sin conexión", dc::kFaint, 3},
    };
}

} // namespace

const std::vector<ServerDef>& servers() {
    static const std::vector<ServerDef> value = make_servers();
    return value;
}

const std::vector<FriendDef>& friends() {
    static const std::vector<FriendDef> value = make_friends();
    return value;
}

int selected_server(Ui& ui) {
    const int count = static_cast<int>(servers().size());
    return std::clamp(ui.state().get_int(kServer, 0), 0, count - 1);
}

const ServerDef& current_server(Ui& ui) { return servers()[size_t(selected_server(ui))]; }

std::string selected_channel(Ui& ui) {
    const ServerDef& server = current_server(ui);
    std::string channel = ui.state().get_string(kChannel, "");
    const auto found = std::find(server.channels.begin(), server.channels.end(), channel);
    if (!channel.empty() && found != server.channels.end()) return channel;
    return server.channels.front();
}

const FriendDef* find_friend(std::string_view name) {
    if (name.empty()) return nullptr;
    for (const FriendDef& friend_def : friends()) {
        if (name == friend_def.name) return &friend_def;
    }
    return nullptr;
}

const FriendDef* selected_friend(Ui& ui) {
    return find_friend(ui.state().get_string(kFriend, ""));
}

Element label(Ui& ui, std::string value, float size, Color color, const char* weight,
              bool markdown) {
    Element node = ui.components().create(
        "text", ui,
        Props{}
            .set("value", std::move(value))
            .set("size", double(size))
            .set("weight", weight)
            .set("markdown", markdown));
    node.text_color(color);
    return node;
}

Element icon(const char* svg, float size, Color tint) {
    Element node = icon::set(svg).size(size);
    node.icon_tint(tint);
    return node;
}

Color status_color(int status) {
    switch (status) {
    case 0: return dc::kGreen;
    case 1: return dc::kYellow;
    case 2: return dc::kRed;
    default: return dc::kFaint;
    }
}

Element avatar(Ui& ui, std::string_view initials, Color color, float size, Color ring,
               int status) {
    Element node = div()
                       .size(px(size), px(size))
                       .rounded_full()
                       .bg_gradient(color, mix(color, colors::black, 0.30f), 135.0f)
                       .flex()
                       .items_center()
                       .justify_center();
    node.child(label(ui, std::string(initials), size * 0.36f, colors::white, "semibold"));
    if (status >= 0) {
        const float dot = std::max(10.0f, size * 0.32f);
        Element badge = div()
                            .absolute()
                            .right(-1.0f)
                            .bottom(-1.0f)
                            .size(px(dot), px(dot))
                            .rounded_full()
                            .bg(status_color(status))
                            .border(3.0f, ring);
        node.child(badge);
    }
    return node;
}

Element clickable(Element el, Color background, Color /*hover*/, float radius) {
    el.bg(background).rounded(radius);
    return el;
}

Element icon_button(const char* svg, float icon_size, float box, Color tint,
                    Color hover_background, std::function<void()> on_click) {
    Element button = div()
                         .size(px(box), px(box))
                         .rounded(4.0f)
                         .flex()
                         .items_center()
                         .justify_center();
    button.child(icon(svg, icon_size, tint));

    if (on_click) button.on_click(std::move(on_click));
    return button;
}

} // namespace discord_example
