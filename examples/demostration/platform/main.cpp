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

// Platform — a live departure board and small network map.
// Cool grey paper, blue-black ink, square 2px rules, monospaced signage.
// Cobalt marks what is live, amber carries figures on the ink board.

#include "ui_kit.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/checkbox/CheckboxApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/select/SelectApi.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

const Color kPaper = rgb(0xEEF1F4);
const Color kPaper2 = rgb(0xE1E6EC);
const Color kPaper3 = rgb(0xF9FAFC);
const Color kInk = rgb(0x101926);
const Color kInk2 = rgb(0x2A3747);
const Color kMuted = rgb(0x5C6A79);
const Color kRule = rgb(0xB8C2CE);
const Color kRule2 = rgb(0x2C3A4B);
const Color kCobalt = rgb(0x2249D6);
const Color kAmber = rgb(0xF0B24A);
const Color kCoral = rgb(0xCE5436);

struct Service {
    const char* id;
    const char* line;
    const char* line_name;
    Color color;
    const char* destination;
    const char* via;
    const char* platform;
    int minutes;
    const char* status;
    const char* direction; // city | airport
    bool accessible;
    std::vector<const char*> stops;
};

const std::vector<Service>& services() {
    static const std::vector<Service> list = {
        {"B-12", "blue", "Blue line", kCobalt, "Aeroporto", "via Oriente", "3", 2, "Boarding", "airport", true,
         {"Oriente", "Moscavide", "Encarnacao", "Aeroporto"}},
        {"Y-07", "amber", "Yellow line", kAmber, "Cais do Sodre", "via Baixa", "1", 5, "On time", "city", true,
         {"Oriente", "Roma", "Areeiro", "Baixa", "Cais do Sodre"}},
        {"B-18", "blue", "Blue line", kCobalt, "Setubal", "via Roma", "3", 9, "On time", "city", false,
         {"Oriente", "Roma", "Campolide", "Setubal"}},
        {"R-03", "coral", "Red line", kCoral, "Oriente", "via Alameda", "2", 14, "Delayed 4 min", "city", true,
         {"Sao Sebastiao", "Alameda", "Olaias", "Oriente"}},
        {"Y-11", "amber", "Yellow line", kAmber, "Sintra", "via Cais", "1", 18, "On time", "city", true,
         {"Oriente", "Roma", "Campolide", "Sintra"}},
        {"B-24", "blue", "Blue line", kCobalt, "Aeroporto", "via Oriente", "3", 24, "On time", "airport", true,
         {"Oriente", "Moscavide", "Encarnacao", "Aeroporto"}},
    };
    return list;
}

Theme theme() {
    Theme t = Theme::light();
    t.bg = kPaper;
    t.surface = kPaper2;
    t.surface_alt = kPaper3;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kCobalt;
    t.primary_fg = rgb(0xFFFFFF);
    t.danger = kCoral;
    t.success = kCobalt;
    t.shadow_color = rgba(0x0A1220, 28);
    t.radius_xs = 0.0f;
    t.radius_sm = 0.0f;
    t.radius_md = 0.0f;
    t.radius_lg = 0.0f;
    t.radius_xl = 0.0f;
    t.radius_panel = 0.0f;
    t.radius_input = 0.0f;
    t.font_size = 15.0f;
    return t;
}

Element mono(std::string value, float size, Color color,
             FontWeight weight = FontWeight::Regular, float lh = 1.3f) {
    return ui::label(std::move(value), size, color, weight, lh, "JetBrains Mono");
}

std::string clock_string() {
    const std::time_t now = std::time(nullptr);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", std::localtime(&now));
    return buf;
}

struct MapState {
    std::shared_ptr<canvas::Canvas2D> canvas;
};

MapState& map_state() {
    static MapState s;
    return s;
}

std::shared_ptr<canvas::Canvas2D> make_map() {
    auto c = std::make_shared<canvas::Canvas2D>();
    c->set_paint_hz(20.0f);
    c->set_animation_callback([](canvas::Canvas2D& g, double time) {
        const float W = 716.0f;
        const float H = 244.0f;
        const float tm = float(time);
        g.clear();
        g.reset_transform();
        g.reset_clip();
        g.set_fill(kPaper3);
        g.fill_rect(0.0f, 0.0f, W, H);
        // Faint map grid.
        g.set_stroke(rgba(0x101926, 16));
        g.set_line_width(1.0f);
        for (float x = 0.0f; x <= W; x += 44.0f) g.draw_line(x, 0.0f, x, H);
        for (float y = 0.0f; y <= H; y += 44.0f) g.draw_line(0.0f, y, W, y);

        // Three schematic lines.
        std::vector<canvas::CanvasPoint> blue = {{34, 182}, {152, 182}, {240, 130}, {388, 130},
                                                 {480, 78}, {648, 78}};
        std::vector<canvas::CanvasPoint> amber = {{34, 206}, {220, 206}, {310, 162}, {454, 162},
                                                  {560, 122}, {680, 122}};
        std::vector<canvas::CanvasPoint> coral = {{90, 42}, {210, 70}, {310, 110}, {420, 150},
                                                  {512, 186}, {654, 186}};
        auto stroke_line = [&](const std::vector<canvas::CanvasPoint>& pts, Color col) {
            g.set_stroke(col);
            g.set_line_width(8.0f);
            g.stroke_polygon(pts, false);
            g.set_stroke(rgba(0xFFFFFF, 210));
            g.set_line_width(1.0f);
            g.stroke_polygon(pts, false);
        };
        stroke_line(blue, kCobalt);
        stroke_line(amber, kAmber);
        stroke_line(coral, kCoral);

        // Stations: squares on the lines.
        auto station = [&](float x, float y, bool current) {
            const float s = current ? 14.0f : 10.0f;
            g.set_fill(kPaper3);
            g.fill_round_rect(x - s * 0.5f, y - s * 0.5f, s, s, 0.0f);
            g.set_stroke(kInk);
            g.set_line_width(2.0f);
            g.begin_path();
            g.rect_path(x - s * 0.5f, y - s * 0.5f, s, s);
            g.stroke();
            if (current) {
                g.set_fill(kInk);
                g.fill_round_rect(x - 3.0f, y - 3.0f, 6.0f, 6.0f, 0.0f);
            }
        };
        station(152, 182, false);
        station(240, 130, false);
        station(388, 130, true);
        station(480, 78, false);
        station(648, 78, false);
        station(220, 206, false);
        station(310, 162, false);
        station(454, 162, true);
        station(560, 122, false);
        station(210, 70, false);
        station(310, 110, true);
        station(420, 150, false);
        station(512, 186, false);

        // Moving trains along the lines.
        auto train_at = [&](const std::vector<canvas::CanvasPoint>& pts, float t) {
            const float u = std::fmod(t, 1.0f) * float(pts.size() - 1);
            const int i = std::min(int(u), int(pts.size()) - 2);
            const float f = u - float(i);
            return canvas::CanvasPoint{pts[size_t(i)].x + (pts[size_t(i + 1)].x - pts[size_t(i)].x) * f,
                                       pts[size_t(i)].y + (pts[size_t(i + 1)].y - pts[size_t(i)].y) * f};
        };
        auto draw_train = [&](canvas::CanvasPoint p, Color col) {
            g.set_fill(kInk);
            g.fill_circle(p.x, p.y, 7.0f);
            g.set_fill(col);
            g.fill_circle(p.x, p.y, 4.5f);
        };
        draw_train(train_at(blue, tm * 0.085f), kCobalt);
        draw_train(train_at(amber, 0.37f + tm * 0.06f), kAmber);
        draw_train(train_at(coral, 0.71f + tm * 0.07f), kCoral);

        // Signage labels.
        g.set_font_family("JetBrains Mono");
        g.set_font(10.5f, true);
        g.set_text_align(canvas::CanvasTextAlign::Left);
        g.set_fill(kInk);
        g.fill_text("ORIENTE", 400.0f, 106.0f);
        g.set_fill(kMuted);
        g.set_font(9.0f, false);
        g.fill_text("BLUE LINE", 38.0f, 166.0f);
        g.fill_text("YELLOW LINE", 38.0f, 228.0f);
        g.fill_text("RED LINE", 638.0f, 214.0f);
        g.fill_text("AEROPORTO", 600.0f, 62.0f);
        g.set_text_align(canvas::CanvasTextAlign::Right);
        g.fill_text("CAIS DO SODRE", 706.0f, 116.0f);
        g.fill_text("SAO SEBASTIAO", 150.0f, 34.0f);
        g.set_text_align(canvas::CanvasTextAlign::Left);
        g.set_fill(kCobalt);
        g.set_font(9.5f, true);
        g.fill_text("LIVE", 34.0f, 22.0f);
        g.set_fill(kCobalt);
        g.fill_circle(76.0f, 18.5f, 3.5f);
        g.request_redraw();
    });
    return c;
}

void arm_clock(Ui& ui) {
    static bool armed = false;
    if (armed) return;
    armed = true;
    ui.schedule_after(1.0f, [&ui]() {
        armed = false;
        ui.state().set_string("pl_clock", clock_string());
        ui.request_repaint();
    });
}

Element outline_btn(Ui& ui, std::string value, std::function<void()> action,
                    Element* out) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 32.0).set("padding_x", 12.0).set("radius", 0.0)
        .set("size", 11.5).set("weight", "bold").set("border", true)
        .set("border_width", 2.0).set("border_color", "#101926")
        .set("background", "transparent").set("text_color", "#101926")
        .set("hover_background", "#101926").set("hover_text_color", "#F9FAFC");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    if (out) *out = b;
    return b;
}

Element build_service_menu(Ui& ui) {
    const int idx = std::clamp(ui.state().get_int("pl_ctx_idx", 0), 0, int(services().size()) - 1);
    const Service& svc = services()[size_t(idx)];
    menu::ContextMenuProps props;
    props.width = 210.0f;
    props.padding = 4.0f;
    props.gap = 2.0f;
    props.radius = 0.0f;
    props.background = "#F9FAFC";
    props.border_color = "#101926";
    props.border_width = 2.0f;
    props.item_height = 31.0f;
    props.item_padding = 10.0f;
    props.item_radius = 0.0f;
    props.item_text_size = 12.0f;
    props.item_text_color = "#101926";
    props.item_hover_background = "#E1E6EC";
    auto add = [&](const char* text_value, std::function<void()> act) {
        menu::MenuItem it;
        it.label = text_value;
        it.value = text_value;
        it.on_select = [&ui, act = std::move(act)] {
            act();
            ui.state().set_bool("pl_ctx_open", false);
            ui.request_repaint();
        };
        props.items.push_back(std::move(it));
    };
    add("Show stops", [&ui, idx] { ui.state().set_int("pl_service", idx); });
    add("Copy service code", [&ui, code = std::string(svc.id)] {
        ui.set_clipboard_text(code);
    });
    add("Copy platform", [&ui, plat = std::string(svc.platform)] {
        ui.set_clipboard_text(plat);
    });
    Element m = menu::build(props);
    m.absolute().left(ui.state().get_float("pl_ctx_x", 420.0f))
        .top(ui.state().get_float("pl_ctx_y", 300.0f)).index(kOverlayIndex);
    m.on_click_outside([&ui] {
        ui.state().set_bool("pl_ctx_open", false);
        ui.request_repaint();
    });
    return m;
}

Element view(Ui& ui) {
    const Theme& t = ui.theme();
    if (ui.state().get_string("pl_clock", "").empty()) {
        ui.state().set_string("pl_clock", clock_string());
    }
    arm_clock(ui);
    if (!map_state().canvas) map_state().canvas = make_map();
    const std::string clk = ui.state().get_string("pl_clock", clock_string());
    const std::string line_filter = ui.state().get_string("pl_line", "all");
    const std::string direction = ui.state().get_string("pl_dir", "All directions");
    const bool step_free = ui.state().get_bool("pl_step", false);
    const int sel_idx = std::clamp(ui.state().get_int("pl_service", 0), 0, int(services().size()) - 1);
    const std::string last = ui.state().get_string("pl_last", "Live board");

    Element root = div().flex_col().size_full().bg(kPaper).font_family("JetBrains Mono");

    // ── Signage header ──────────────────────────────────────────────────────
    Element top = div().flex().items_center().gap(14.0f).h(px(58.0f)).px(18.0f)
                      .w(pct(100.0f)).bg(kPaper);
    top.child(mono("Platform", 22.0f, kInk, FontWeight::Bold));
    top.child(div().w(px(2.0f)).h(px(24.0f)).bg(kInk));
    top.child(mono("ORIENTE", 11.0f, kMuted, FontWeight::Medium));
    top.child(spacer());
    top.child(mono(clk, 22.0f, kInk, FontWeight::Bold));
    root.child(top);
    root.child(ui::rule(kInk, 2.0f));

    Element body = div().flex().grow(1.0f).basis(px(0.0f)).w(pct(100.0f)).min_h(px(0.0f));

    // ── Lines and filters rail ──────────────────────────────────────────────
    Element rail = div().flex_col().gap(12.0f).w(px(238.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(16.0f).bg(kPaper2);
    rail.child(mono("LINES", 10.0f, kMuted, FontWeight::Medium));
    struct LineDef { const char* id; const char* name; Color color; };
    const LineDef lines[] = {{"all", "All lines", kInk}, {"blue", "Blue line", kCobalt},
                             {"amber", "Yellow line", kAmber}, {"coral", "Red line", kCoral}};
    for (const LineDef& ld : lines) {
        const bool sel = line_filter == ld.id;
        Element row = div().flex().items_center().gap(9.0f).w(pct(100.0f)).h(px(36.0f)).px(9.0f)
                          .bg(sel ? kInk : colors::transparent).cursor(Cursor::Hand);
        Element sq = div().size(px(12.0f), px(12.0f))
                         .bg(ld.id == "all" ? kInk : ld.color)
                         .border(1.0f, sel ? kPaper3 : kInk);
        row.child(sq);
        row.child(mono(ld.name, 12.0f, sel ? kPaper3 : kInk, sel ? FontWeight::Bold : FontWeight::Medium));
        if (!sel) {
            Style hover = row.style();
            hover.bg = with_alpha(kPaper3, 0.8f);
            row.hover_style(hover);
        }
        row.on_click([&ui, id = std::string(ld.id)] {
            ui.state().set_string("pl_line", id);
            ui.state().set_string("pl_last", "Filtered board");
        });
        rail.child(row);
    }
    rail.child(ui::rule(kRule, 1.0f));
    rail.child(mono("FILTERS", 10.0f, kMuted, FontWeight::Medium));
    Element step_row = div().flex().items_center().gap(9.0f).w(pct(100.0f));
    checkbox::CheckboxProps sc;
    sc.checked = step_free;
    sc.size = 16.0f;
    sc.radius = 0.0f;
    sc.background = step_free ? "#2249D6" : "#F9FAFC";
    sc.border_color = "#101926";
    sc.check_color = "#FFFFFF";
    sc.on_change = [&ui](bool v) {
        ui.state().set_bool("pl_step", v);
        ui.state().set_string("pl_last", v ? "Step-free services only" : "All services");
    };
    step_row.child(checkbox::build(sc, ui));
    step_row.child(mono("Step-free only", 11.0f, kInk));
    rail.child(step_row);

    Element dir_label = div().flex().items_center().w(pct(100.0f));
    dir_label.child(mono("DIRECTION", 10.0f, kMuted, FontWeight::Medium));
    rail.child(dir_label);
    select::SelectProps dir_sel;
    dir_sel.name = "pl_dir_sel";
    dir_sel.value = direction;
    dir_sel.width = 204.0f;
    dir_sel.height = 34.0f;
    dir_sel.text_size = 11.5f;
    dir_sel.radius = 0.0f;
    dir_sel.background = "#F9FAFC";
    dir_sel.border_width = 2.0f;
    dir_sel.border_color = "#101926";
    dir_sel.menu.width = 204.0f;
    dir_sel.menu.radius = 0.0f;
    dir_sel.menu.background = "#F9FAFC";
    dir_sel.menu.border_color = "#101926";
    dir_sel.menu.border_width = 2.0f;
    dir_sel.menu.item_height = 29.0f;
    dir_sel.menu.item_radius = 0.0f;
    dir_sel.menu.item_text_size = 11.5f;
    dir_sel.menu.item_hover_background = "#E1E6EC";
    dir_sel.on_change = [&ui](std::string v) { ui.state().set_string("pl_dir", v); };
    for (const char* d : {"All directions", "City", "Airport"}) {
        menu::MenuItem it;
        it.label = d;
        it.value = d;
        dir_sel.menu.items.push_back(it);
    }
    rail.child(select::build(ui, dir_sel));
    rail.child(spacer());
    rail.child(ui::rule(kRule, 1.0f));
    rail.child(mono("NETWORK", 10.0f, kMuted, FontWeight::Medium));
    Element stats = div().flex_col().gap(5.0f).w(pct(100.0f));
    auto stat = [&](const char* k, const char* v) {
        Element r = div().flex().items_center().w(pct(100.0f));
        r.child(mono(k, 10.5f, kMuted));
        r.child(spacer());
        r.child(mono(v, 10.5f, kInk, FontWeight::Medium));
        return r;
    };
    stats.child(stat("lines", "3"));
    stats.child(stat("stations", "22"));
    stats.child(stat("live trains", "3"));
    rail.child(stats);
    body.child(rail);

    // ── Board and map ───────────────────────────────────────────────────────
    Element main = div().flex_col().gap(12.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                        .h(pct(100.0f)).p(18.0f).bg(kPaper);
    Element head = div().flex().items_center().gap(10.0f).w(pct(100.0f));
    head.child(mono("Departures", 24.0f, kInk, FontWeight::Bold));
    head.child(mono("Oriente, platforms 1 to 3", 10.5f, kMuted));
    head.child(spacer());
    head.child(mono(last, 10.0f, kMuted));
    main.child(head);

    std::vector<const Service*> rows;
    for (const Service& s : services()) {
        if (line_filter != "all" && line_filter != s.line) continue;
        if (direction == "City" && std::string(s.direction) != "city") continue;
        if (direction == "Airport" && std::string(s.direction) != "airport") continue;
        if (step_free && !s.accessible) continue;
        rows.push_back(&s);
    }

    // Ink departure board.
    Element board = div().flex_col().gap(0.0f).w(pct(100.0f)).bg(kInk);
    Element bhead = div().flex().items_center().gap(12.0f).h(px(30.0f)).px(14.0f)
                        .w(pct(100.0f)).bg(kInk);
    Element h1 = mono("LINE", 9.5f, rgb(0x9AA8B8), FontWeight::Medium);
    h1.w(px(118.0f));
    bhead.child(h1);
    bhead.child(mono("DESTINATION", 9.5f, rgb(0x9AA8B8), FontWeight::Medium).grow(1.0f).basis(px(0.0f)));
    Element h3 = mono("PLATFORM", 9.5f, rgb(0x9AA8B8), FontWeight::Medium);
    h3.w(px(82.0f)).text_align(TextAlign::Center);
    bhead.child(h3);
    Element h4 = mono("MIN", 9.5f, rgb(0x9AA8B8), FontWeight::Medium);
    h4.w(px(64.0f)).text_align(TextAlign::End);
    bhead.child(h4);
    Element h5 = mono("STATUS", 9.5f, rgb(0x9AA8B8), FontWeight::Medium);
    h5.w(px(132.0f));
    bhead.child(h5);
    board.child(bhead);

    if (rows.empty()) {
        Element empty = div().flex().items_center().gap(8.0f).h(px(150.0f)).px(14.0f);
        empty.child(mono("No services match these filters.", 12.0f, rgb(0x9AA8B8)));
        board.child(empty);
    }
    for (const Service* sp : rows) {
        const Service& s = *sp;
        const int idx = int(sp - services().data());
        const bool sel = idx == sel_idx;
        const bool delayed = std::string(s.status).find("Delayed") != std::string::npos;
        const Color row_bg = delayed ? kAmber : (sel ? rgb(0x1B293B) : kInk);
        const Color row_fg = delayed ? kInk : rgb(0xF4F7FB);
        const Color row_muted = delayed ? rgb(0x4A3A1A) : rgb(0x9AA8B8);
        Element row = div().flex().items_center().gap(12.0f).h(px(48.0f)).px(14.0f)
                          .w(pct(100.0f)).bg(row_bg).cursor(Cursor::Hand);
        Element line_col = div().flex().items_center().gap(8.0f).w(px(118.0f)).shrink(0.0f);
        line_col.child(div().size(px(14.0f), px(14.0f)).bg(s.color)
                           .border(1.0f, delayed ? kInk : kPaper3));
        Element lc = div().flex_col().gap(0.0f);
        lc.child(mono(s.line_name, 10.5f, row_fg, FontWeight::Medium));
        lc.child(mono(s.id, 9.5f, row_muted));
        line_col.child(lc);
        row.child(line_col);
        Element dest_col = div().flex_col().gap(0.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
        dest_col.child(mono(s.destination, 15.0f, row_fg, FontWeight::Bold));
        dest_col.child(mono(s.via, 9.5f, row_muted));
        row.child(dest_col);
        Element plat = mono(std::string("P") + s.platform, 13.0f, row_fg, FontWeight::Bold);
        plat.w(px(82.0f)).text_align(TextAlign::Center);
        row.child(plat);
        Element mins = mono(std::to_string(s.minutes), 22.0f, delayed ? kInk : kAmber, FontWeight::Bold);
        mins.w(px(64.0f)).text_align(TextAlign::End);
        row.child(mins);
        Element st = mono(s.status, 10.5f, delayed ? kInk : (std::string(s.status) == "Boarding" ? rgb(0x8EB6FF) : row_fg), FontWeight::Medium);
        st.w(px(132.0f));
        row.child(st);
        if (!sel && !delayed) {
            Style hover = row.style();
            hover.bg = rgb(0x172437);
            row.hover_style(hover);
        }
        row.on_click([&ui, idx] { ui.state().set_int("pl_service", idx); });
        row.on_right_click([&ui, idx](float, float) {
            const PointerPosition pos = ui.pointer_position();
            ui.state().set_int("pl_ctx_idx", idx);
            ui.state().set_float("pl_ctx_x", std::clamp(pos.x, 8.0f, std::max(8.0f, ui.width() - 230.0f)));
            ui.state().set_float("pl_ctx_y", std::clamp(pos.y, 8.0f, std::max(8.0f, ui.height() - 160.0f)));
            ui.state().set_bool("pl_ctx_open", true);
        });
        board.child(row);
        board.child(div().h(px(1.0f)).w(pct(100.0f)).bg(rgb(0x263446)));
    }
    main.child(board);

    // Lower row: network map + selected service details.
    Element lower = div().flex().gap(12.0f).w(pct(100.0f)).grow(1.0f).basis(px(0.0f))
                        .min_h(px(0.0f));
    Element map_col = div().flex_col().gap(8.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
    Element map_frame = div().w(pct(100.0f)).h(px(244.0f)).border(2.0f, kInk).bg(kPaper3).clip();
    canvas::CanvasProps cp;
    cp.width = 716.0f;
    cp.height = 244.0f;
    cp.radius = 0.0f;
    cp.canvas = map_state().canvas;
    Element map_el = canvas::build(cp);
    map_el.w(pct(100.0f)).h(px(244.0f));
    map_frame.child(map_el);
    map_col.child(map_frame);
    Element map_note = div().flex().items_center().gap(10.0f).w(pct(100.0f));
    map_note.child(mono("Network map", 10.0f, kMuted));
    map_note.child(spacer());
    map_note.child(mono("Trains move at live positions", 9.5f, kMuted));
    map_col.child(map_note);

    Element legend = div().flex().items_center().gap(18.0f).w(pct(100.0f)).px(12.0f).py(10.0f)
                         .bg(kPaper3).border(2.0f, kInk);
    auto leg = [&](Color color, const char* name, const char* route) {
        Element item = div().flex().items_center().gap(8.0f);
        item.child(div().size(px(11.0f), px(11.0f)).bg(color).border(1.0f, kInk));
        Element col = div().flex_col().gap(0.0f);
        col.child(mono(name, 10.5f, kInk, FontWeight::Bold));
        col.child(mono(route, 9.0f, kMuted));
        item.child(col);
        return item;
    };
    legend.child(leg(kCobalt, "BLUE LINE", "Oriente / Aeroporto"));
    legend.child(leg(kAmber, "YELLOW LINE", "Oriente / Cais do Sodre"));
    legend.child(leg(kCoral, "RED LINE", "Oriente / Sao Sebastiao"));
    legend.child(spacer());
    Element key = div().flex().items_center().gap(7.0f);
    key.child(div().size(px(9.0f), px(9.0f)).bg(kPaper3).border(2.0f, kInk));
    key.child(mono("Station", 9.5f, kMuted));
    legend.child(key);
    map_col.child(legend);
    lower.child(map_col);

    const Service& sel = services()[size_t(sel_idx)];
    Element detail = div().flex_col().gap(10.0f).w(px(282.0f)).shrink(0.0f)
                         .p(14.0f).bg(kPaper3).border(2.0f, kInk);
    Element det_head = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    det_head.child(mono("SERVICE", 9.5f, kMuted, FontWeight::Medium));
    det_head.child(spacer());
    det_head.child(mono(sel.id, 10.5f, kInk, FontWeight::Medium));
    detail.child(det_head);
    Element det_title = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    det_title.child(div().size(px(14.0f), px(14.0f)).bg(sel.color).border(1.0f, kInk));
    det_title.child(mono(sel.destination, 18.0f, kInk, FontWeight::Bold));
    detail.child(det_title);
    detail.child(mono(std::string(sel.via) + " / " + sel.line_name, 10.5f, kMuted));

    Element plate_row = div().flex().items_center().gap(10.0f).w(pct(100.0f)).pt(2.0f);
    Element plate = div().flex_col().items_center().justify_center().w(px(96.0f)).h(px(82.0f))
                        .bg(kInk).border(2.0f, kInk);
    plate.child(mono("PLATFORM", 8.5f, rgb(0x9AA8B8), FontWeight::Medium));
    plate.child(mono(sel.platform, 38.0f, kAmber, FontWeight::Bold, 1.0f));
    plate_row.child(plate);
    Element plate_info = div().flex_col().gap(4.0f).grow(1.0f).basis(px(0.0f));
    plate_info.child(mono(sel.status, 12.0f, std::string(sel.status) == "Delayed 4 min" ? kCoral : kInk,
                          FontWeight::Medium));
    plate_info.child(mono(std::to_string(sel.minutes) + " min", 22.0f, kInk, FontWeight::Bold, 1.0f));
    plate_info.child(mono(sel.accessible ? "Step-free route" : "Stairs only", 10.0f, kMuted));
    plate_row.child(plate_info);
    detail.child(plate_row);

    detail.child(ui::rule(kInk, 2.0f));
    detail.child(mono("STOPS", 9.5f, kMuted, FontWeight::Medium));
    Element stops = div().flex_col().gap(4.0f).w(pct(100.0f));
    for (int i = 0; i < int(sel.stops.size()); ++i) {
        Element row = div().flex().items_center().gap(8.0f).w(pct(100.0f)).py(3.0f);
        Element dot = div().size(px(8.0f), px(8.0f)).shrink(0.0f)
                          .bg(kInk).border(1.0f, kInk);
        if (i <= 1) dot.bg(sel.color);
        row.child(dot);
        row.child(mono(sel.stops[size_t(i)], 11.0f, i <= 1 ? kInk : kMuted,
                       i <= 1 ? FontWeight::Medium : FontWeight::Regular));
        if (i == 1) {
            row.child(spacer());
            row.child(mono("train", 9.0f, kCobalt));
        }
        stops.child(row);
    }
    detail.child(stops);
    detail.child(spacer());
    Element det_actions = div().flex().items_center().gap(7.0f).w(pct(100.0f));
    Element copy_btn;
    outline_btn(ui, "Copy service", [&ui, code = std::string(sel.id), plat = std::string(sel.platform)] {
        ui.set_clipboard_text(code + " / platform " + plat);
        ui.state().set_string("pl_last", "Copied " + code);
    }, &copy_btn);
    det_actions.child(copy_btn);
    detail.child(det_actions);
    lower.child(detail);
    main.child(lower);
    body.child(main);
    root.child(body);

    if (ui.state().get_bool("pl_ctx_open", false)) root.child(build_service_menu(ui));
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Platform";
    options.width = 1360;
    options.height = 860;
    options.size_limits.min_width = 1040;
    options.size_limits.min_height = 660;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Bold.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-ExtraBold.ttf",
    }, "JetBrains Mono");
    return App::run(bamboo_app_window(), theme(), view);
}