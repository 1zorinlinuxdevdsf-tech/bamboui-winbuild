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

// Discord example · chat area
//
// Header, scrolling message history and composer. A direct message reuses the
// same column: the friend in host state only changes the header and the intro,
// not the message renderer.

#include "ui.hpp"

#include <bamboo/components/overlay/OverlayApi.hpp>

#include <string>
#include <vector>

using namespace bamboo;

namespace discord_example {

namespace {

struct MessageDef {
    const char* author;
    const char* initials;
    Color color;
    const char* time;
    std::string text;
    bool continuation;
    bool bot;
    const char* reply_author;
    const char* reply_text;
    const char* embed_title;
    const char* embed_text;
    bool image;
    bool markdown;
};

const std::vector<MessageDef>& channel_messages() {
    static const std::vector<MessageDef> value = {
        {"Alex Rivera", "AR", dc::kBlue, "12:04",
         "Buenos días. ¿Alguien ya probó el nuevo build de BamboUI?", false, false,
         "", "", "", "", false, true},
        {"Alex Rivera", "AR", dc::kBlue, "12:04",
         "Compila en caliente y el estado sobrevive al reload.", true, false, "", "",
         "", "", false, false},
        {"Mia Chen", "MC", dc::kPink, "12:07",
         "Sí, acabo de mover el chat a otra columna y no perdió el foco.", false,
         false, "", "", "", "", false, true},
        {"Mia Chen", "MC", dc::kPink, "12:07", "El hot reload es una locura.",
         false, false, "Alex Rivera", "¿Alguien ya probó el nuevo build?", "", "",
         false, false},
        {"Luna Park", "LP", dc::kYellow, "12:09",
         "Yo sigo con el tema oscuro, pero le cambié el degradado al avatar.", false,
         false, "", "", "", "", false, true},
        {"Bamboo", "BB", dc::kBlurple, "12:10",
         "Nuevo release disponible: `v0.1.0` · Windows, macOS y Linux.", false, true,
         "", "", "BamboUI v0.1.0",
         "Renderer WebGPU, layout flexbox y componentes como carpetas. Sin Rust.",
         false, true},
        {"Noah Diaz", "ND", dc::kOrange, "12:14",
         "Les dejo la captura del jardín de bambú para probar imágenes.", false,
         false, "", "", "", "", true, false},
        {"Ivy Ross", "IR", dc::kPurple, "12:16",
         "El nuevo `text` ya soporta **negrita**, *cursiva* y "
         "[enlaces](https://bamboo.dev).",
         false, false, "", "", "", "", false, true},
    };
    return value;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    std::string line;
    for (const char c : text) {
        if (c == '\n') {
            if (!line.empty()) lines.push_back(line);
            line.clear();
        } else {
            line.push_back(c);
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

Element date_divider(Ui& ui) {
    Element row = div().flex().items_center().gap(8.0f).px(16.0f).py(14.0f);
    row.child(div().grow(1.0f).h(px(1.0f)).bg(dc::kBorder));
    row.child(label(ui, "3 de diciembre de 2026", 11.0f, dc::kMuted, "semibold"));
    row.child(div().grow(1.0f).h(px(1.0f)).bg(dc::kBorder));
    return row;
}

Element reply_block(Ui& ui, const MessageDef& message) {
    Element reply = div().flex().items_center().gap(6.0f).pb(2.0f);
    reply.child(div().size(px(2.0f), px(14.0f)).rounded(1.0f).bg(dc::kMuted));
    reply.child(label(ui, message.reply_author, 12.0f, dc::kChannel, "medium"));
    Element quote = label(ui, message.reply_text, 12.0f, dc::kMuted);
    quote.line_clamp(1);
    reply.child(quote);
    return reply;
}

Element embed_block(Ui& ui, const MessageDef& message) {
    Element embed = div().flex().items_stretch().my(4.0f).w(px(500.0f)).rounded(4.0f);
    embed.child(div()
                    .w(px(4.0f))
                    .bg(dc::kBlurple)
                    .rounded_tl(4.0f)
                    .rounded_bl(4.0f));

    Element body = div()
                       .flex_col()
                       .gap(4.0f)
                       .p(12.0f)
                       .grow(1.0f)
                       .bg(dc::kPanel);
    body.child(label(ui, message.embed_title, 14.0f, dc::kBlue, "semibold"));
    body.child(label(ui, message.embed_text, 13.0f, dc::kTextSoft));
    embed.child(body);
    return embed;
}

Element message_row(Ui& ui, const MessageDef& message) {
    Element row = div().flex().gap(12.0f).px(16.0f).py(6.0f).full_width();
    if (message.continuation) row.pl(68.0f);

    if (!message.continuation) {
        Element av = avatar(ui, message.initials, message.color, 40.0f, dc::kChat);
        av.on_click([]() {});
        row.child(av);
    }

    Element body = div().flex_col().gap(1.0f).grow(1.0f).basis(px(0.0f));
    if (message.reply_author[0] != '\0') body.child(reply_block(ui, message));

    if (!message.continuation) {
        Element head = div().flex().items_center().gap(6.0f);
        Element name = label(ui, message.author, 15.5f, message.color, "semibold");
        name.on_click([]() {});
        head.child(name);
        if (message.bot) {
            head.child(div()
                           .px(4.0f)
                           .py(1.0f)
                           .rounded(3.0f)
                           .bg(dc::kBlurple)
                           .child(label(ui, "BOT", 10.0f, colors::white, "semibold")));
        }
        head.child(label(ui, message.time, 11.0f, dc::kMuted));
        body.child(head);
    }

    Element body_text = label(ui, message.text, 15.0f, dc::kTextSoft, "regular",
                              message.markdown);
    body_text.leading(1.4f);
    body.child(body_text);

    if (message.embed_title[0] != '\0') body.child(embed_block(ui, message));
    if (message.image) {
        Element image = ui.components().create(
            "imagecontainer", ui,
            Props{}
                .set("src", "assets/images/bamboo-garden.png")
                .set("width", 320.0)
                .set("height", 170.0)
                .set("fit", "cover")
                .set("radius", 8.0)
                .set("background", "#1E1F22"));
        image.my(3.0f);
        body.child(image);
    }

        row.child(body);

    Style hover_style = row.style();
    hover_style.bg = rgb(0x2E3035);
    row.hover_style(hover_style);
    return row;
}

Element system_message(Ui& ui, const std::string& text) {
    Element row = div().flex().items_center().gap(8.0f).px(16.0f).py(8.0f);
    row.child(icon(ic::kPlus, 16.0f, dc::kMuted));
    row.child(label(ui, text, 14.0f, dc::kMuted));
    return row;
}

Element intro(Ui& ui, const FriendDef* friend_def, const std::string& channel) {
    Element block = div().flex_col().gap(8.0f).px(16.0f).pt(20.0f);

    if (friend_def) {
        block.child(avatar(ui, friend_def->initials, friend_def->color, 80.0f,
                            dc::kChat, friend_def->status));
    } else {
        block.child(div()
                        .size(px(68.0f), px(68.0f))
                        .rounded_full()
                        .bg(rgb(0x41434A))
                        .flex()
                        .items_center()
                        .justify_center()
                        .child(label(ui, "#", 34.0f, dc::kTextSoft)));
    }

    const std::string heading = friend_def
                                    ? std::string(friend_def->name)
                                    : "Bienvenido a #" + channel;
    Element heading_node = label(ui, heading, 30.0f, dc::kText, "bold");
    heading_node.pt(8.0f);
    block.child(heading_node);

    const std::string sub =
        friend_def ? "Este es el comienzo de tu historial de mensajes directos con @" +
                         std::string(friend_def->handle) + "."
                   : "Este es el comienzo del canal #" + channel + ".";
    block.child(label(ui, sub, 15.0f, dc::kMuted));
    return block;
}

Element header(Ui& ui, const FriendDef* friend_def, const std::string& channel,
               const ServerDef& server) {
    Element header_row = div()
                             .flex()
                             .items_center()
                             .gap(8.0f)
                             .h(px(48.0f))
                             .px(16.0f)
                             .full_width();

    if (friend_def) {
        header_row.child(avatar(ui, friend_def->initials, friend_def->color, 24.0f,
                                dc::kChat, friend_def->status));
        header_row.child(label(ui, friend_def->name, 15.0f, dc::kText, "semibold"));
        header_row.child(label(ui, friend_def->activity, 12.0f, dc::kMuted));
    } else {
        header_row.child(label(ui, "#", 24.0f, dc::kFaint));
        header_row.child(label(ui, channel, 15.0f, dc::kText, "semibold"));
        header_row.child(div().size(px(1.0f), px(20.0f)).bg(dc::kBorder));
        Element topic = label(ui, server.topic, 13.0f, dc::kMuted);
        topic.line_clamp(1);
        header_row.child(topic);
    }

    header_row.child(div().grow(1.0f));

    if (friend_def) {
        header_row.child(icon_button(
            ic::kPhone, 20.0f, 32.0f, dc::kChannel, dc::kHover,
            [&ui] {
                ui.state().set_string(kCallPlace, "Mensaje directo");
                ui.state().set_bool(kMuted, false);
                ui.state().set_bool(kDeafened, false);
                ui.state().set_bool(kCamera, false);
                ui.state().set_bool(kShare, false);
                overlay::show(ui, kCall);
            }));
        header_row.child(icon_button(
            ic::kVideo, 20.0f, 32.0f, dc::kChannel, dc::kHover,
            [&ui] {
                ui.state().set_string(kCallPlace, "Videollamada");
                ui.state().set_bool(kCamera, true);
                ui.state().set_bool(kMuted, false);
                ui.state().set_bool(kDeafened, false);
                ui.state().set_bool(kShare, false);
                overlay::show(ui, kCall);
            }));
    } else {
        header_row.child(icon_button(ic::kBell, 20.0f, 32.0f, dc::kChannel, dc::kHover));
        header_row.child(icon_button(ic::kPin, 20.0f, 32.0f, dc::kChannel, dc::kHover));
        header_row.child(icon_button(ic::kUsers, 20.0f, 32.0f, dc::kChannel, dc::kHover));
        header_row.child(div().size(px(1.0f), px(20.0f)).bg(dc::kBorder));
        header_row.child(icon_button(ic::kSearch, 20.0f, 32.0f, dc::kChannel, dc::kHover));
        header_row.child(icon_button(ic::kInbox, 20.0f, 32.0f, dc::kChannel, dc::kHover));
        header_row.child(icon_button(ic::kHelp, 20.0f, 32.0f, dc::kChannel, dc::kHover));
    }

    Element wrapper = div().flex_col().full_width();
    wrapper.child(header_row);
    wrapper.child(div().h(px(1.0f)).full_width().bg(dc::kBorder));
    return wrapper;
}

} // namespace

Element chat_area(Ui& ui) {
    const FriendDef* friend_def = selected_friend(ui);
    const ServerDef& server = current_server(ui);
    const std::string channel = selected_channel(ui);

    Element area = div().flex_col().grow(1.0f).basis(px(0.0f)).bg(dc::kChat);
    area.child(header(ui, friend_def, channel, server));

    ScrollOptions scroll;
    scroll.enabled = true;
    scroll.mode = ScrollbarMode::Auto;
    scroll.width = 4.0f;
    scroll.hover_width = 8.0f;
    scroll.inset = 2.0f;
    scroll.reserve_space = false;
    // No auto_bottom: the engine re-pins to the bottom on every layout pass,
    // which makes the wheel snap back instead of scrolling the history.
    scroll.thumb_color = dc::kTone;

    Element history = div().flex_col().grow(1.0f).basis(px(0.0f));
    history.scroll_options(scroll);
    history.child(intro(ui, friend_def, channel));

    if (friend_def) {
        history.child(date_divider(ui));
        history.child(message_row(
            ui, MessageDef{friend_def->name, friend_def->initials, friend_def->color,
                           "12:20",
                           "¿Tienes un minuto para revisar el PR de los servidores?",
                           false, false, "", "", "", "", false, true}));
        history.child(message_row(
            ui, MessageDef{"julian", "JU", dc::kBlurple, "12:21",
                           "Claro, lo miro después de la llamada.", false, false,
                           "", "", "", "", false, false}));
        history.child(message_row(
            ui, MessageDef{friend_def->name, friend_def->initials, friend_def->color,
                           "12:21", "Perfecto. Te dejo el enlace del build.", false,
                           false, "", "", "", "", false, false}));
    } else {
        history.child(date_divider(ui));
        for (const MessageDef& message : channel_messages()) {
            history.child(message_row(ui, message));
        }
        history.child(system_message(ui, "Theo Grant se unió al servidor."));
    }

    // Messages typed in this window appear under the demo history. The input
    // round is part of the field key, so sending starts a clean field.
    const std::string sent = ui.state().get_string(kSent, "");
    for (const std::string& line : lines_of(sent)) {
        history.child(message_row(
            ui, MessageDef{"julian", "JU", dc::kBlurple, "ahora", line, false,
                           false, "", "", "", "", false, false}));
    }

    area.child(history);

    const int round = ui.state().get_int(kComposeRound, 0);
    const std::string field_name = "discord_compose_" + std::to_string(round);
    const std::string buffer = ui.state().get_string(field_name, "");
    const std::string placeholder =
        friend_def ? "Enviar mensaje a @" + std::string(friend_def->handle)
                   : "Enviar mensaje a #" + channel;

    const auto send = [&ui, field_name, round] {
        const std::string text = ui.state().get_string(field_name, "");
        if (text.empty()) return;
        std::string all = ui.state().get_string(kSent, "");
        if (!all.empty()) all.push_back('\n');
        all += text;
        ui.state().set_string(kSent, all);
        ui.state().set_int(kComposeRound, round + 1);
    };

    Element composer_wrap = div().flex_col().gap(4.0f).px(16.0f).pt(8.0f).pb(16.0f);
    Element composer = div()
                           .flex()
                           .items_center()
                           .gap(8.0f)
                           .p(8.0f)
                           .full_width()
                           .rounded(8.0f)
                           .bg(dc::kInput);

    // The plus opens the attachment surface in Discord; here it keeps the
    // familiar entry point at the left of the field.
    composer.child(div()
                        .size(px(24.0f), px(24.0f))
                        .rounded_full()
                        .bg(dc::kChannel)
                        .flex()
                        .items_center()
                        .justify_center()
                        .child(icon(ic::kPlus, 15.0f, dc::kInput)));

    Element input = ui.components().create(
        "input", ui,
        Props{}
            .set("name", field_name)
            .set("placeholder", placeholder)
            .set("size", 15.0)
            .set("height", 32.0)
            .set("padding_x", 4.0)
            .set("border", 0.0)
            .set("background", "transparent")
            .set("text_color", "#DBDEE1")
            .set("placeholder_color", "#6D6F78"));
    input.grow(1.0f);
    input.on_enter(send);
    composer.child(input);

    composer.child(icon(ic::kGift, 20.0f, dc::kChannel));
    composer.child(div()
                        .size(px(24.0f), px(18.0f))
                        .rounded(4.0f)
                        .border(1.0f, dc::kMuted)
                        .flex()
                        .items_center()
                        .justify_center()
                        .child(label(ui, "GIF", 10.0f, dc::kMuted, "semibold")));
    composer.child(icon(ic::kSmile, 20.0f, dc::kChannel));

    Element send_button = div()
                               .size(px(32.0f), px(32.0f))
                               .rounded(8.0f)
                               .bg(buffer.empty() ? dc::kHover : dc::kBlurple)
                               .flex()
                               .items_center()
                               .justify_center()
                               .child(icon(ic::kArrowUp, 18.0f, colors::white));
    Style send_hover = send_button.style();
    send_hover.bg = buffer.empty() ? dc::kTone : dc::kBlurpleHover;
    send_button.hover_style(send_hover);
    send_button.on_click(send);
    composer.child(send_button);

    composer_wrap.child(composer);
    Element hint = div().flex().justify_end().full_width().pt(4.0f);
    hint.child(label(ui, "Enter para enviar", 11.0f, dc::kMuted));
    composer_wrap.child(hint);
    area.child(composer_wrap);
    return area;
}

} // namespace discord_example
