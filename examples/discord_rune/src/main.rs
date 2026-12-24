#![forbid(unsafe_code)]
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

mod icons;

use icons::*;
use rune::{AppSpec, Color, Cx, El, ScrollSpec, TextEdit, Tx, col, el, icon, row, text, text_input};
use rune::tok::{self, type_};

fn rgb(hex: &str) -> Color {
    rune::color::hex(hex).unwrap()
}

fn dc_rail() -> Color { rgb("#1E1F22") }
fn dc_panel() -> Color { rgb("#2B2D31") }
fn dc_panel_alt() -> Color { rgb("#232428") }
fn dc_chat() -> Color { rgb("#313338") }
fn dc_input() -> Color { rgb("#383A40") }
fn dc_hover() -> Color { rgb("#35373C") }
fn dc_active() -> Color { rgb("#404249") }
fn dc_border() -> Color { rgb("#3F4147") }
fn dc_text() -> Color { rgb("#F2F3F5") }
fn dc_text_soft() -> Color { rgb("#DBDEE1") }
fn dc_muted() -> Color { rgb("#949BA4") }
fn dc_channel() -> Color { rgb("#B5BAC1") }
fn dc_faint() -> Color { rgb("#80848E") }
fn dc_blurple() -> Color { rgb("#5865F2") }
fn dc_blurple_hover() -> Color { rgb("#4752C4") }
fn dc_green() -> Color { rgb("#23A55A") }
fn dc_yellow() -> Color { rgb("#F0B232") }
fn dc_red() -> Color { rgb("#DA373C") }
fn dc_red_hover() -> Color { rgb("#A1282D") }
fn dc_orange() -> Color { rgb("#F6AD55") }
fn dc_pink() -> Color { rgb("#F687B3") }
fn dc_purple() -> Color { rgb("#B18CFA") }
fn dc_blue() -> Color { rgb("#5AA7F6") }
fn dc_tone() -> Color { rgb("#4E5058") }

#[derive(Clone)]
struct ServerDef {
    name: &'static str,
    initials: &'static str,
    color: Color,
    topic: &'static str,
    channels: Vec<&'static str>,
    voice: Vec<&'static str>,
}

#[derive(Clone)]
struct FriendDef {
    name: &'static str,
    initials: &'static str,
    handle: &'static str,
    activity: &'static str,
    color: Color,
    status: i32,
}

fn servers() -> Vec<ServerDef> {
    vec![
        ServerDef { name: "Bamboo Studio", initials: "BS", color: dc_blurple(), topic: "Diseño y código nativo, sin Rust.", channels: vec!["general","anuncios","diseno","backend","random"], voice: vec!["Sala de voz","Pair programming"] },
        ServerDef { name: "Pixel Forge", initials: "PF", color: dc_orange(), topic: "Sprites, tiles y shaders.", channels: vec!["general","arte","sprites","feedback"], voice: vec!["Estudio"] },
        ServerDef { name: "Café Código", initials: "CC", color: dc_green(), topic: "Café, dudas y memes de compilación.", channels: vec!["general","memes","preguntas","recursos"], voice: vec!["Tertulia"] },
        ServerDef { name: "Game Night", initials: "GN", color: dc_pink(), topic: "Partidas y clips de la semana.", channels: vec!["general","clips","lfg","torneos"], voice: vec!["Party 1","Party 2"] },
    ]
}

fn friends() -> Vec<FriendDef> {
    vec![
        FriendDef { name: "Alex Rivera", initials: "AR", handle: "alex", activity: "Jugando a Hollow Knight", color: dc_blue(), status: 0 },
        FriendDef { name: "Mia Chen", initials: "MC", handle: "mia", activity: "Programando en C++20", color: dc_pink(), status: 0 },
        FriendDef { name: "Theo Grant", initials: "TG", handle: "theo", activity: "Viendo BamboUI · release", color: dc_green(), status: 0 },
        FriendDef { name: "Noah Diaz", initials: "ND", handle: "noah", activity: "En llamada en Sala de voz", color: dc_orange(), status: 0 },
        FriendDef { name: "Ivy Ross", initials: "IR", handle: "ivy", activity: "Estudiando WGSL", color: dc_purple(), status: 0 },
        FriendDef { name: "Luna Park", initials: "LP", handle: "luna", activity: "Escuchando lofi beats", color: dc_yellow(), status: 1 },
        FriendDef { name: "Kai Mori", initials: "KM", handle: "kai", activity: "No molestar", color: dc_red(), status: 2 },
        FriendDef { name: "Sam Lee", initials: "SL", handle: "sam", activity: "Sin conexión", color: dc_faint(), status: 3 },
    ]
}

struct State {
    server: i32,
    channel: String,
    friend_name: String,
    call_open: bool,
    call_place: String,
    muted: bool,
    deafened: bool,
    camera: bool,
    share: bool,
    friends_tab: String,
    sent: String,
    compose: TextEdit,
}

impl Default for State {
    fn default() -> Self {
        Self {
            server: 0,
            channel: String::new(),
            friend_name: String::new(),
            call_open: false,
            call_place: String::new(),
            muted: false,
            deafened: false,
            camera: false,
            share: false,
            friends_tab: "En línea".to_string(),
            sent: String::new(),
            compose: TextEdit::new(""),
        }
    }
}

fn selected_server(s: &State) -> usize {
    let count = servers().len();
    let idx = s.server as usize;
    if idx >= count { 0 } else { idx }
}

fn current_server(s: &State) -> ServerDef {
    servers()[selected_server(s)].clone()
}

fn selected_channel(s: &State) -> String {
    let server = current_server(s);
    if !s.channel.is_empty() && server.channels.contains(&s.channel.as_str()) {
        s.channel.clone()
    } else {
        server.channels[0].to_string()
    }
}

fn find_friend(name: &str) -> Option<FriendDef> {
    if name.is_empty() { return None; }
    friends().into_iter().find(|f| f.name == name)
}

fn selected_friend(s: &State) -> Option<FriendDef> {
    find_friend(&s.friend_name)
}

fn status_color(status: i32) -> Color {
    match status {
        0 => dc_green(),
        1 => dc_yellow(),
        2 => dc_red(),
        _ => dc_faint(),
    }
}

fn avatar(_ui: &State, initials: &str, color: Color, size: f32, _ring: Color, status: i32) -> El {
    let mut node = el().size(size, size).radius(999.0)
        .fill(color)
        .items_center().justify_center();
    node = node.child(text(initials.to_string()).font(rune::tok::TextStyle::new(size * 0.36, 600.0)).color(Color::WHITE));
    if status >= 0 {
        let dot = (size * 0.32).max(10.0);
        let badge = el().absolute(size - dot, size - dot)
            .size(dot, dot).radius(999.0).fill(status_color(status));
        node = node.child(badge);
    }
    node
}

fn label(ui: &State, value: String, size: f32, color: Color, _weight: &str) -> El {
    text(value).font(rune::tok::TextStyle::new(size, 400.0)).color(color)
}

fn icon_el(svg: &'static rune::Icon, size: f32, tint: Color) -> El {
    icon(svg, size).color(tint)
}

fn server_rail(s: &State) -> El {
    let active = selected_server(s);
    let mut rail = col().w(72.0).fill(dc_rail()).items_center().py(12.0).gap(8.0);
    // home
    let mut home = el().size(48.0,48.0).radius(999.0).fill(dc_panel()).items_center().justify_center();
    home = home.child(icon(&kHome, 24.0).color(dc_text_soft()));
    home = home.on_press(|st: &mut State| {
        st.server = 0;
        let srv = servers()[0].clone();
        st.channel = srv.channels[0].to_string();
        st.friend_name.clear();
    });
    rail = rail.child(home);
    rail = rail.child(el().size(32.0,2.0).radius(1.0).fill(dc_panel()));
    for (index, server) in servers().iter().enumerate() {
        let selected = index == active;
        let mut button = el().size(48.0,48.0)
            .radius(if selected { 16.0 } else { 24.0 })
            .fill(server.color)
            .items_center().justify_center();
        button = button.child(text(server.initials.to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(Color::WHITE));
        if selected {
            let pill = el().absolute(-12.0, 8.0).size(4.0,32.0).radius(999.0).fill(dc_text());
            button = button.child(pill);
        }
        let idx = index as i32;
        button = button.on_press(move |st: &mut State| {
            st.server = idx;
            let srv = servers()[idx as usize].clone();
            st.channel = srv.channels[0].to_string();
            st.friend_name.clear();
        });
        rail = rail.child(button);
    }
    // add
    let mut add = el().size(48.0,48.0).radius(999.0).fill(dc_panel()).items_center().justify_center();
    add = add.child(icon(&kPlus, 22.0).color(dc_green()));
    rail = rail.child(add);
    // spacer
    rail = rail.child(el().grow(1.0));
    // bottom actions
    let mut compass = el().size(48.0,48.0).radius(999.0).fill(dc_panel()).items_center().justify_center();
    compass = compass.child(icon(&kCompass, 22.0).color(dc_green()));
    rail = rail.child(compass);
    let mut download = el().size(48.0,48.0).radius(999.0).fill(dc_panel()).items_center().justify_center();
    download = download.child(icon(&kDownload, 22.0).color(dc_muted()));
    rail = rail.child(download);
    rail
}

fn channel_sidebar(s: &State) -> El {
    let server = current_server(s);
    let active_channel = selected_channel(s);
    let dm_open = selected_friend(s).is_some();
    let mut sidebar = col().w(240.0).fill(dc_panel());
    // header
    let mut header = row().h(48.0).px(16.0).items_center().gap(6.0).w_full();
    header = header.child(text(server.name.to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_text()));
    header = header.child(icon(&kChevronDown, 16.0).color(dc_muted()));
    header = header.child(el().grow(1.0));
    sidebar = sidebar.child(header);
    // search
    let mut search = row().h(30.0).mx(8.0).px(8.0).radius(4.0).fill(dc_rail()).items_center().gap(4.0);
    search = search.child(icon(&kSearch, 14.0).color(dc_muted()));
    search = search.child(text("Buscar".to_string()).font(rune::tok::TextStyle::new(13.0, 400.0)).color(dc_muted()));
    sidebar = sidebar.child(search);
    // list
    let mut list = col().grow(1.0).shrink().gap(2.0).px(8.0).scroll(ScrollSpec::default());
    // categories
    let mut cat = row().items_center().justify_between().px(8.0).pt(14.0).pb(4.0).w_full();
    cat = cat.child(text("CANALES DE TEXTO".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
    cat = cat.child(icon(&kPlus, 14.0).color(dc_muted()));
    list = list.child(cat);
    for ch in &server.channels {
        let selected = !dm_open && active_channel == *ch;
        let mut rowel = row().h(32.0).px(8.0).w_full().radius(4.0).items_center().gap(6.0)
            .fill(if selected { dc_active() } else { Color::TRANSPARENT });
        rowel = rowel.child(text("#".to_string()).font(rune::tok::TextStyle::new(18.0, 400.0)).color(if selected { dc_text() } else { dc_faint() }));
        let mut title = text(ch.to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(if selected { dc_text() } else { dc_muted() });
        title = title.grow(1.0);
        rowel = rowel.child(title);
        let chname = ch.to_string();
        rowel = rowel.on_press(move |st: &mut State| {
            st.channel = chname.clone();
            st.friend_name.clear();
        });
        list = list.child(rowel);
    }
    let mut cat2 = row().items_center().justify_between().px(8.0).pt(14.0).pb(4.0).w_full();
    cat2 = cat2.child(text("CANALES DE VOZ".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
    cat2 = cat2.child(icon(&kPlus, 14.0).color(dc_muted()));
    list = list.child(cat2);
    for v in &server.voice {
        let mut rowel = row().h(32.0).px(8.0).w_full().radius(4.0).items_center().gap(6.0);
        rowel = rowel.child(icon(&kVolume, 18.0).color(dc_faint()));
        let mut title = text(v.to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_muted());
        title = title.grow(1.0);
        rowel = rowel.child(title);
        let vname = v.to_string();
        rowel = rowel.on_press(move |st: &mut State| {
            st.call_place = vname.clone();
            st.call_open = true;
            st.muted = false;
            st.deafened = false;
            st.camera = false;
            st.share = false;
        });
        list = list.child(rowel);
    }
    // hint for first server
    if selected_server(s) == 0 {
        let mut inside = row().items_center().gap(4.0).pl(28.0).pt(2.0).pb(6.0);
        // avatars placeholders
        inside = inside.child(el().size(20.0,20.0).radius(999.0).fill(friends()[0].color));
        inside = inside.child(el().size(20.0,20.0).radius(999.0).fill(friends()[1].color));
        inside = inside.child(text("3 en llamada".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
        list = list.child(inside);
    }
    sidebar = sidebar.child(list);
    // account panel
    let muted = s.muted;
    let deafened = s.deafened;
    let mut panel = row().h(52.0).px(8.0).w_full().fill(dc_panel_alt()).items_center().gap(8.0);
    panel = panel.child(el().size(32.0,32.0).radius(999.0).fill(dc_blurple()).items_center().justify_center()
        .child(text("JU".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(Color::WHITE)));
    let mut identity = col().grow(1.0).gap(0.0);
    identity = identity.child(text("julian".to_string()).font(rune::tok::TextStyle::new(14.0, 400.0)).color(dc_text()));
    identity = identity.child(text("#0001".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
    panel = panel.child(identity);
    // mic
    let mut mic = el().size(28.0,28.0).radius(4.0).items_center().justify_center();
    mic = mic.child(icon(&kMic, 17.0).color(if muted { dc_red() } else { dc_channel() }));
    let m = muted;
    mic = mic.on_press(move |st: &mut State| { st.muted = !m; });
    panel = panel.child(mic);
    let mut hp = el().size(28.0,28.0).radius(4.0).items_center().justify_center();
    hp = hp.child(icon(&kHeadphones, 17.0).color(if deafened { dc_red() } else { dc_channel() }));
    let d = deafened;
    hp = hp.on_press(move |st: &mut State| { st.deafened = !d; });
    panel = panel.child(hp);
    let mut set = el().size(28.0,28.0).radius(4.0).items_center().justify_center();
    set = set.child(icon(&kSettings, 17.0).color(dc_channel()));
    panel = panel.child(set);
    sidebar = sidebar.child(panel);
    sidebar
}

fn chat_area(s: &State) -> El {
    let friend_def = selected_friend(s);
    let server = current_server(s);
    let channel = selected_channel(s);
    let mut area = col().grow(1.0).shrink().fill(dc_chat());
    // header
    let mut header_row = row().h(48.0).px(16.0).w_full().items_center().gap(8.0);
    if let Some(fd) = &friend_def {
        header_row = header_row.child(el().size(24.0,24.0).radius(999.0).fill(fd.color).items_center().justify_center()
            .child(text(fd.initials.to_string()).font(rune::tok::TextStyle::new(9.0, 400.0)).color(Color::WHITE)));
        header_row = header_row.child(text(fd.name.to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_text()));
        header_row = header_row.child(text(fd.activity.to_string()).font(rune::tok::TextStyle::new(12.0, 400.0)).color(dc_muted()));
    } else {
        header_row = header_row.child(text("#".to_string()).font(rune::tok::TextStyle::new(24.0, 400.0)).color(dc_faint()));
        header_row = header_row.child(text(channel.clone()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_text()));
        header_row = header_row.child(el().size(1.0,20.0).fill(dc_border()));
        header_row = header_row.child(text(server.topic.to_string()).font(rune::tok::TextStyle::new(13.0, 400.0)).color(dc_muted()));
    }
    header_row = header_row.child(el().grow(1.0));
    if friend_def.is_some() {
        // phone
        let mut ph = el().size(32.0,32.0).radius(4.0).items_center().justify_center();
        ph = ph.child(icon(&kPhone, 20.0).color(dc_channel()));
        ph = ph.on_press(|st: &mut State| {
            st.call_place = "Mensaje directo".to_string();
            st.muted = false; st.deafened = false; st.camera = false; st.share = false;
            st.call_open = true;
        });
        header_row = header_row.child(ph);
        let mut vi = el().size(32.0,32.0).radius(4.0).items_center().justify_center();
        vi = vi.child(icon(&kVideo, 20.0).color(dc_channel()));
        vi = vi.on_press(|st: &mut State| {
            st.call_place = "Videollamada".to_string();
            st.camera = true; st.muted = false; st.deafened = false; st.share = false;
            st.call_open = true;
        });
        header_row = header_row.child(vi);
    } else {
        for ico in [&kBell,&kPin,&kUsers] {
            let mut b = el().size(32.0,32.0).radius(4.0).items_center().justify_center();
            b = b.child(icon(ico, 20.0).color(dc_channel()));
            header_row = header_row.child(b);
        }
        header_row = header_row.child(el().size(1.0,20.0).fill(dc_border()));
        for ico in [&kSearch,&kInbox,&kHelp] {
            let mut b = el().size(32.0,32.0).radius(4.0).items_center().justify_center();
            b = b.child(icon(ico, 20.0).color(dc_channel()));
            header_row = header_row.child(b);
        }
    }
    let mut header_wrap = col().w_full();
    header_wrap = header_wrap.child(header_row);
    header_wrap = header_wrap.child(el().h(1.0).w_full().fill(dc_border()));
    area = area.child(header_wrap);

    // history scroll
    let mut history = col().grow(1.0).shrink().scroll(ScrollSpec::default());
    // intro
    if let Some(fd) = &friend_def {
        let mut block = col().gap(8.0).px(16.0).pt(20.0);
        block = block.child(el().size(80.0,80.0).radius(999.0).fill(fd.color).items_center().justify_center()
            .child(text(fd.initials.to_string()).font(rune::tok::TextStyle::new(28.0, 400.0)).color(Color::WHITE)));
        block = block.child(text(fd.name.to_string()).font(rune::tok::TextStyle::new(30.0, 400.0)).color(dc_text()));
        block = block.child(text(format!("Este es el comienzo de tu historial de mensajes directos con @{}.", fd.handle)).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_muted()));
        history = history.child(block);
    } else {
        let mut block = col().gap(8.0).px(16.0).pt(20.0);
        block = block.child(el().size(68.0,68.0).radius(999.0).fill(rgb("#41434A")).items_center().justify_center()
            .child(text("#".to_string()).font(rune::tok::TextStyle::new(34.0, 400.0)).color(dc_text_soft())));
        block = block.child(text(format!("Bienvenido a #{}", channel)).font(rune::tok::TextStyle::new(30.0, 400.0)).color(dc_text()));
        block = block.child(text(format!("Este es el comienzo del canal #{}.", channel)).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_muted()));
        history = history.child(block);
    }
    // date divider
    let mut divider = row().items_center().gap(8.0).px(16.0).py(14.0).w_full();
    divider = divider.child(el().grow(1.0).h(1.0).fill(dc_border()));
    divider = divider.child(text("3 de diciembre de 2026".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
    divider = divider.child(el().grow(1.0).h(1.0).fill(dc_border()));
    history = history.child(divider);

    if friend_def.is_some() {
        let fd = friend_def.as_ref().unwrap();
        // messages
        let mut m1 = row().gap(12.0).px(16.0).py(6.0).w_full();
        m1 = m1.child(el().size(40.0,40.0).radius(999.0).fill(fd.color).items_center().justify_center()
            .child(text(fd.initials.to_string()).font(rune::tok::TextStyle::new(14.0, 400.0)).color(Color::WHITE)));
        let mut body = col().gap(1.0).grow(1.0).shrink();
        let mut head = row().items_center().gap(6.0);
        head = head.child(text(fd.name.to_string()).font(rune::tok::TextStyle::new(15.5, 400.0)).color(fd.color));
        head = head.child(text("12:20".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
        body = body.child(head);
        body = body.child(text("¿Tienes un minuto para revisar el PR de los servidores?".to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_text_soft()));
        m1 = m1.child(body);
        history = history.child(m1);

        let mut m2 = row().gap(12.0).px(16.0).py(6.0).w_full();
        m2 = m2.child(el().size(40.0,40.0).radius(999.0).fill(dc_blurple()).items_center().justify_center()
            .child(text("JU".to_string()).font(rune::tok::TextStyle::new(14.0, 400.0)).color(Color::WHITE)));
        let mut body2 = col().gap(1.0).grow(1.0).shrink();
        let mut head2 = row().items_center().gap(6.0);
        head2 = head2.child(text("julian".to_string()).font(rune::tok::TextStyle::new(15.5, 400.0)).color(dc_blurple()));
        head2 = head2.child(text("12:21".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
        body2 = body2.child(head2);
        body2 = body2.child(text("Claro, lo miro después de la llamada.".to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_text_soft()));
        m2 = m2.child(body2);
        history = history.child(m2);

        let mut m3 = row().gap(12.0).px(16.0).py(6.0).w_full();
        m3 = m3.child(el().size(40.0,40.0).radius(999.0).fill(fd.color).items_center().justify_center()
            .child(text(fd.initials.to_string()).font(rune::tok::TextStyle::new(14.0, 400.0)).color(Color::WHITE)));
        let mut body3 = col().gap(1.0).grow(1.0).shrink();
        let mut head3 = row().items_center().gap(6.0);
        head3 = head3.child(text(fd.name.to_string()).font(rune::tok::TextStyle::new(15.5, 400.0)).color(fd.color));
        head3 = head3.child(text("12:21".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
        body3 = body3.child(head3);
        body3 = body3.child(text("Perfecto. Te dejo el enlace del build.".to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_text_soft()));
        m3 = m3.child(body3);
        history = history.child(m3);
    } else {
        // channel messages demo
        let msgs = vec![
            ("Alex Rivera","AR",dc_blue(),"12:04","Buenos días. ¿Alguien ya probó el nuevo build de BamboUI?",false),
            ("Alex Rivera","AR",dc_blue(),"12:04","Compila en caliente y el estado sobrevive al reload.",true),
            ("Mia Chen","MC",dc_pink(),"12:07","Sí, acabo de mover el chat a otra columna y no perdió el foco.",false),
        ];
        for (author,initials,color,time,textmsg,cont) in msgs {
            let mut rowel = row().gap(12.0).px(16.0).py(6.0).w_full();
            if !cont {
                rowel = rowel.child(el().size(40.0,40.0).radius(999.0).fill(color).items_center().justify_center()
                    .child(text(initials.to_string()).font(rune::tok::TextStyle::new(14.0, 400.0)).color(Color::WHITE)));
            } else {
                rowel = rowel.pl(68.0);
            }
            let mut body = col().gap(1.0).grow(1.0).shrink();
            if !cont {
                let mut head = row().items_center().gap(6.0);
                head = head.child(text(author.to_string()).font(rune::tok::TextStyle::new(15.5, 400.0)).color(color));
                head = head.child(text(time.to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
                body = body.child(head);
            }
            body = body.child(text(textmsg.to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_text_soft()));
            rowel = rowel.child(body);
            history = history.child(rowel);
        }
        // system message
        let mut sys = row().items_center().gap(8.0).px(16.0).py(8.0);
        sys = sys.child(icon(&kPlus,16.0).color(dc_muted()));
        sys = sys.child(text("Theo Grant se unió al servidor.".to_string()).font(rune::tok::TextStyle::new(14.0, 400.0)).color(dc_muted()));
        history = history.child(sys);
    }

    // sent messages
    for line in s.sent.split('\n') {
        if line.is_empty() { continue; }
        let mut rowel = row().gap(12.0).px(16.0).py(6.0).w_full();
        rowel = rowel.child(el().size(40.0,40.0).radius(999.0).fill(dc_blurple()).items_center().justify_center()
            .child(text("JU".to_string()).font(rune::tok::TextStyle::new(14.0, 400.0)).color(Color::WHITE)));
        let mut body = col().gap(1.0).grow(1.0).shrink();
        let mut head = row().items_center().gap(6.0);
        head = head.child(text("julian".to_string()).font(rune::tok::TextStyle::new(15.5, 400.0)).color(dc_blurple()));
        head = head.child(text("ahora".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
        body = body.child(head);
        body = body.child(text(line.to_string()).font(rune::tok::TextStyle::new(15.0, 400.0)).color(dc_text_soft()));
        rowel = rowel.child(body);
        history = history.child(rowel);
    }

    area = area.child(history);

    // composer
    let placeholder = if friend_def.is_some() {
        format!("Enviar mensaje a @{}", friend_def.as_ref().unwrap().handle)
    } else {
        format!("Enviar mensaje a #{}", channel)
    };
    let mut composer_wrap = col().gap(4.0).px(16.0).pt(8.0).pb(16.0);
    let mut composer = row().items_center().gap(8.0).padding(8.0).w_full().radius(8.0).fill(dc_input());
    // plus
    composer = composer.child(el().size(24.0,24.0).radius(999.0).fill(dc_channel()).items_center().justify_center()
        .child(icon(&kPlus,15.0).color(dc_input())));
    // input
    let mut input = text_input(&s.compose, type_::BODY).key("composer").placeholder(&placeholder, dc_muted())
        .color(dc_text_soft()).grow(1.0).h(32.0).padding(4.0).radius(0.0).fill(Color::TRANSPARENT)
        .on_edit(|st: &mut State| &mut st.compose);
    input = input.on_submit(|st: &mut State, tx: &mut Tx| {
        let textv = st.compose.text.clone();
        if textv.trim().is_empty() { return; }
        if !st.sent.is_empty() { st.sent.push('\n'); }
        st.sent.push_str(&textv);
        st.compose.clear();
        tx.scroll_to_bottom("history");
    });
    composer = composer.child(input);
    composer = composer.child(icon(&kGift,20.0).color(dc_channel()));
    // gif box
    let mut gif = el().size(24.0,18.0).radius(4.0).border(1.0, dc_muted()).items_center().justify_center();
    gif = gif.child(text("GIF".to_string()).font(rune::tok::TextStyle::new(10.0, 400.0)).color(dc_muted()));
    composer = composer.child(gif);
    composer = composer.child(icon(&kSmile,20.0).color(dc_channel()));
    // send button
    let empty = s.compose.text.trim().is_empty();
    let mut send_button = el().size(32.0,32.0).radius(8.0).fill(if empty { dc_hover() } else { dc_blurple() })
        .items_center().justify_center()
        .child(icon(&kArrowUp,18.0).color(Color::WHITE));
    send_button = send_button.on_press(|st: &mut State| {
        let textv = st.compose.text.clone();
        if textv.trim().is_empty() { return; }
        if !st.sent.is_empty() { st.sent.push('\n'); }
        st.sent.push_str(&textv);
        st.compose.clear();
    });
    composer = composer.child(send_button);
    composer_wrap = composer_wrap.child(composer);
    let mut hint = row().justify_end().w_full().pt(4.0);
    hint = hint.child(text("Enter para enviar".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
    composer_wrap = composer_wrap.child(hint);
    area = area.child(composer_wrap);
    area
}

fn friends_panel(s: &State) -> El {
    let tab = if s.friends_tab.is_empty() { "En línea".to_string() } else { s.friends_tab.clone() };
    let open_dm = selected_friend(s);
    let mut online_count = 0;
    for f in friends() { if f.status != 3 { online_count += 1; } }
    let mut panel = col().w(300.0).fill(dc_panel());
    // header
    let mut header = row().px(16.0).pt(16.0).pb(4.0).w_full().items_center().gap(8.0);
    header = header.child(text("Amigos".to_string()).font(rune::tok::TextStyle::new(16.0, 400.0)).color(dc_text()));
    header = header.child(el().grow(1.0));
    header = header.child(text(format!("{} en línea", online_count)).font(rune::tok::TextStyle::new(12.0, 400.0)).color(dc_muted()));
    panel = panel.child(header);
    // tabs
    let tabs = ["En línea","Todos","Pendientes","Bloqueados"];
    let mut tabs_row = row().px(12.0).pb(8.0).w_full().items_center().gap(2.0);
    for cand in tabs {
        let selected = tab == cand;
        let mut item = el().px(6.0).py(4.0).radius(4.0).fill(if selected { dc_active() } else { Color::TRANSPARENT })
            .child(text(cand.to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(if selected { dc_text() } else { dc_muted() }));
        let c = cand.to_string();
        item = item.on_press(move |st: &mut State| { st.friends_tab = c.clone(); });
        tabs_row = tabs_row.child(item);
    }
    panel = panel.child(tabs_row);
    // list
    let mut list = col().grow(1.0).shrink().gap(2.0).px(8.0).scroll(ScrollSpec::default());
    let mut shown = 0;
    for f in friends() {
        let visible = if tab == "Todos" { true } else if tab == "Pendientes" || tab == "Bloqueados" { false } else { f.status != 3 };
        if visible { shown += 1; }
    }
    let heading = if tab == "En línea" { format!("EN LÍNEA — {}", shown) } else { format!("{} — {}", tab, shown) };
    let mut group = row().items_center().w_full().px(8.0).pt(8.0).pb(2.0);
    group = group.child(text(heading).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
    list = list.child(group);
    for f in friends() {
        let visible = if tab == "Todos" { true } else if tab == "Pendientes" || tab == "Bloqueados" { false } else { f.status != 3 };
        if !visible { continue; }
        let selected = open_dm.as_ref().map(|o| o.name == f.name).unwrap_or(false);
        let mut rowel = row().items_center().gap(10.0).padding(8.0).w_full().radius(6.0)
            .fill(if selected { dc_active() } else { Color::TRANSPARENT });
        rowel = rowel.child(el().size(32.0,32.0).radius(999.0).fill(f.color).items_center().justify_center()
            .child(text(f.initials.to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(Color::WHITE)));
        let mut body = col().gap(1.0).grow(1.0).shrink();
        body = body.child(text(f.name.to_string()).font(rune::tok::TextStyle::new(14.5, 400.0)).color(dc_text()));
        body = body.child(text(f.activity.to_string()).font(rune::tok::TextStyle::new(12.0, 400.0)).color(dc_muted()));
        rowel = rowel.child(body);
        rowel = rowel.child(icon(&kMessage,16.0).color(dc_muted()));
        let name = f.name.to_string();
        rowel = rowel.on_press(move |st: &mut State| {
            st.friend_name = name.clone();
        });
        list = list.child(rowel);
    }
    if shown == 0 {
        let mut empty = col().items_center().gap(6.0).padding(24.0).w_full();
        empty = empty.child(icon(&kUsers,28.0).color(dc_faint()));
        let msg = if tab == "Pendientes" { "No hay solicitudes pendientes." } else { "Nadie en esta lista." };
        empty = empty.child(text(msg.to_string()).font(rune::tok::TextStyle::new(13.0, 400.0)).color(dc_muted()));
        list = list.child(empty);
    }
    panel = panel.child(list);
    panel
}

fn call_overlay(s: &State) -> El {
    let friend_def = selected_friend(s);
    let server = current_server(s);
    let muted = s.muted;
    let deafened = s.deafened;
    let camera = s.camera;
    let sharing = s.share;
    // scrim
    let mut root = el().absolute(0.0,0.0).size(1280.0,800.0).fill(Color { r:0.0,g:0.0,b:0.0,a:0.66 });
    // We'll just make panel; dismiss by button
    let mut panel = col().items_center().gap(12.0).w(440.0).padding(24.0).radius(16.0).fill(dc_chat())
        .child(text("Llamada de voz".to_string()).font(rune::tok::TextStyle::new(12.0, 400.0)).color(dc_muted()));
    let title = if let Some(fd) = &friend_def { fd.name.to_string() } else { server.name.to_string() };
    panel = panel.child(text(title).font(rune::tok::TextStyle::new(22.0, 400.0)).color(dc_text()));
    let place = if s.call_place.is_empty() {
        if friend_def.is_some() { "Mensaje directo".to_string() } else { "Sala de voz".to_string() }
    } else { s.call_place.clone() };
    if !place.is_empty() { panel = panel.child(text(place).font(rune::tok::TextStyle::new(13.0, 400.0)).color(dc_muted())); }
    let mut status = row().items_center().gap(6.0);
    status = status.child(el().size(8.0,8.0).radius(999.0).fill(dc_green()));
    status = status.child(text("Conectado · 00:42".to_string()).font(rune::tok::TextStyle::new(13.0, 400.0)).color(dc_channel()));
    panel = panel.child(status);
    // participants
    let mut parts = row().items_center().gap(6.0);
    if friend_def.is_some() {
        parts = parts.child(el().size(24.0,24.0).radius(999.0).fill(dc_blurple()));
        parts = parts.child(el().size(24.0,24.0).radius(999.0).fill(friend_def.as_ref().unwrap().color));
        parts = parts.child(text("2 participantes".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
    } else {
        parts = parts.child(el().size(24.0,24.0).radius(999.0).fill(friends()[0].color));
        parts = parts.child(el().size(24.0,24.0).radius(999.0).fill(friends()[1].color));
        parts = parts.child(el().size(24.0,24.0).radius(999.0).fill(friends()[3].color));
        parts = parts.child(text("4 participantes".to_string()).font(rune::tok::TextStyle::new(11.0, 400.0)).color(dc_muted()));
    }
    panel = panel.child(parts);
    panel = panel.child(el().h(1.0).w_full().fill(dc_border())); // divider approx
    // controls
    let mut controls = row().items_start().justify_center().gap(10.0);
    // mic
    let mut c1 = col().items_center().gap(6.0);
    let mut circle1 = el().size(52.0,52.0).radius(999.0).fill(if muted { dc_red() } else { dc_tone() }).items_center().justify_center()
        .child(icon(&kMic,22.0).color(Color::WHITE));
    let m = muted;
    circle1 = circle1.on_press(move |st: &mut State| { st.muted = !m; });
    c1 = c1.child(circle1);
    c1 = c1.child(text(if muted { "Silenciado" } else { "Silenciar" }.to_string()).font(rune::tok::TextStyle::new(10.5, 400.0)).color(if muted { dc_text() } else { dc_muted() }));
    controls = controls.child(c1);
    // headphones
    let mut c2 = col().items_center().gap(6.0);
    let mut circle2 = el().size(52.0,52.0).radius(999.0).fill(if deafened { dc_red() } else { dc_tone() }).items_center().justify_center()
        .child(icon(&kHeadphones,22.0).color(Color::WHITE));
    let d = deafened;
    circle2 = circle2.on_press(move |st: &mut State| { st.deafened = !d; });
    c2 = c2.child(circle2);
    c2 = c2.child(text(if deafened { "Sordo" } else { "Ensordecer" }.to_string()).font(rune::tok::TextStyle::new(10.5, 400.0)).color(if deafened { dc_text() } else { dc_muted() }));
    controls = controls.child(c2);
    // video
    let mut c3 = col().items_center().gap(6.0);
    let mut circle3 = el().size(52.0,52.0).radius(999.0).fill(if camera { dc_green() } else { dc_tone() }).items_center().justify_center()
        .child(icon(&kVideo,22.0).color(Color::WHITE));
    let c = camera;
    circle3 = circle3.on_press(move |st: &mut State| { st.camera = !c; });
    c3 = c3.child(circle3);
    c3 = c3.child(text(if camera { "Cámara on" } else { "Cámara" }.to_string()).font(rune::tok::TextStyle::new(10.5, 400.0)).color(if camera { dc_text() } else { dc_muted() }));
    controls = controls.child(c3);
    // share
    let mut c4 = col().items_center().gap(6.0);
    let mut circle4 = el().size(52.0,52.0).radius(999.0).fill(if sharing { dc_green() } else { dc_tone() }).items_center().justify_center()
        .child(icon(&kMonitor,22.0).color(Color::WHITE));
    let sh = sharing;
    circle4 = circle4.on_press(move |st: &mut State| { st.share = !sh; });
    c4 = c4.child(circle4);
    c4 = c4.child(text(if sharing { "Compartiendo" } else { "Pantalla" }.to_string()).font(rune::tok::TextStyle::new(10.5, 400.0)).color(if sharing { dc_text() } else { dc_muted() }));
    controls = controls.child(c4);
    // hangup
    let mut c5 = col().items_center().gap(6.0);
    let mut circle5 = el().size(52.0,52.0).radius(999.0).fill(dc_red()).items_center().justify_center()
        .child(icon(&kClose,22.0).color(Color::WHITE));
    circle5 = circle5.on_press(|st: &mut State| { st.call_open = false; });
    c5 = c5.child(circle5);
    c5 = c5.child(text("Colgar".to_string()).font(rune::tok::TextStyle::new(10.5, 400.0)).color(dc_text()));
    controls = controls.child(c5);
    panel = panel.child(controls);
    // center panel in scrim? Rune absolute children; we'll just child panel
    root = root.child(panel);
    root
}

fn build_discord(s: &State) -> El {
    let mut root = el().w_full().h_full().fill(dc_chat());
    // rail | rest
    let mut rest = row().grow(1.0).shrink();
    let mut conversation = row().grow(1.0).shrink();
    conversation = conversation.child(chat_area(s));
    // divider chat/friends
    conversation = conversation.child(el().w(6.0).fill(Color::TRANSPARENT));
    conversation = conversation.child(friends_panel(s));
    rest = rest.child(channel_sidebar(s));
    rest = rest.child(el().w(6.0).fill(Color::TRANSPARENT));
    rest = rest.child(conversation);
    root = root.child(server_rail(s));
    root = root.child(el().w(6.0).fill(Color::TRANSPARENT));
    root = root.child(rest);
    if s.call_open {
        root = root.child(call_overlay(s));
    }
    root
}

fn view(s: &State, _cx: &mut Cx<State>) -> El {
    build_discord(s)
}

fn main() {
    let spec = AppSpec::new("Discord · Rune", (1280.0, 800.0), State::default, view);
    rune::run(spec);
}
