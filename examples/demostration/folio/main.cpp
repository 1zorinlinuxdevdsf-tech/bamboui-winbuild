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

// Folio — invoicing for a small studio.
// Warm stone desk, cotton invoice sheet, ink serif headings, cobalt rules and
// a coral overdue signal. Status navigation, a live invoice sheet, creation
// modal, context menu and a tiny cash chart.

#include "ui_kit.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>
#include <bamboo/components/select/SelectApi.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

const char* kNewOpen = "fl_new_open";
const char* kDeleteOpen = "fl_delete_open";

const Color kDesk = rgb(0xF2EEE6);
const Color kPanel = rgb(0xE8E3D8);
const Color kCotton = rgb(0xFCFAF5);
const Color kSheet = rgb(0xFFFDF8);
const Color kInk = rgb(0x24211C);
const Color kMuted = rgb(0x756E63);
const Color kRule = rgb(0xDBD3C5);
const Color kRule2 = rgb(0xC3B8A6);
const Color kCobalt = rgb(0x2F4B9E);
const Color kCobaltDeep = rgb(0x223876);
const Color kCoral = rgb(0xC05A3C);
const Color kCobaltSoft = rgb(0xE6EAF5);

struct Invoice {
    int id;
    std::string number;
    std::string client;
    std::string project;
    std::string due;
    double amount;
    std::string status; // open, overdue, paid
    std::vector<std::pair<std::string, double>> items;
};

std::vector<Invoice>& invoices() {
    static std::vector<Invoice> list = {
        {1, "2026-018", "Aster Coffee", "Retail identity", "12 Mar", 4800.0, "open",
         {{"Identity system", 3200.0}, {"Packaging artwork", 1600.0}}},
        {2, "2026-017", "Northline Books", "Spring catalogue", "04 Mar", 2650.0, "overdue",
         {{"Catalogue design", 1950.0}, {"Typesetting", 700.0}}},
        {3, "2026-016", "Field Studio", "Wayfinding study", "26 Feb", 4200.0, "paid",
         {{"Site survey", 900.0}, {"Signage drawings", 3300.0}}},
        {4, "2026-015", "Harbour Hotel", "Menu system", "19 Feb", 1850.0, "paid",
         {{"Menu design", 1250.0}, {"Print supervision", 600.0}}},
        {5, "2026-014", "Marrow & Co", "Shopfront lettering", "28 Feb", 3120.0, "overdue",
         {{"Lettering design", 2120.0}, {"Fabrication drawings", 1000.0}}},
        {6, "2026-013", "Kite Records", "Record sleeve series", "10 Feb", 3600.0, "paid",
         {{"Sleeve design", 2600.0}, {"Colour proofs", 1000.0}}},
    };
    return list;
}

int next_invoice_id() {
    static int id = 100;
    return id++;
}

Theme theme() {
    Theme t = Theme::light();
    t.bg = kDesk;
    t.surface = kPanel;
    t.surface_alt = kCotton;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kCobalt;
    t.primary_fg = rgb(0xFFFFFF);
    t.danger = kCoral;
    t.success = kCobalt;
    t.shadow_color = rgba(0x2A2015, 36);
    t.radius_xs = 3.0f;
    t.radius_sm = 5.0f;
    t.radius_md = 8.0f;
    t.radius_lg = 10.0f;
    t.radius_xl = 14.0f;
    t.radius_panel = 8.0f;
    t.radius_input = 6.0f;
    t.font_size = 15.0f;
    return t;
}

Element serif(std::string value, float size, Color color,
              FontWeight weight = FontWeight::Regular, float lh = 1.1f) {
    return ui::label(std::move(value), size, color, weight, lh, "Gelasio");
}

Element mono(std::string value, float size, Color color,
             FontWeight weight = FontWeight::Regular, float lh = 1.35f) {
    return ui::label(std::move(value), size, color, weight, lh, "JetBrains Mono");
}

std::string money(double amount, bool cents = false) {
    char buf[64];
    if (cents) std::snprintf(buf, sizeof(buf), "$%.2f", amount);
    else std::snprintf(buf, sizeof(buf), "$%s", [] (double v) {
        char b[32];
        std::snprintf(b, sizeof(b), "%.0f", v);
        std::string s(b);
        std::string out;
        int count = 0;
        for (auto it = s.rbegin(); it != s.rend(); ++it) {
            if (count > 0 && count % 3 == 0) out.insert(0, ",");
            out.insert(0, 1, *it);
            ++count;
        }
        return out;
    }(amount).c_str());
    return buf;
}

Color status_color(const std::string& s) {
    if (s == "overdue") return kCoral;
    if (s == "paid") return kCobalt;
    return kInk;
}

bool lookup_filter(const std::string& filter, const Invoice& inv) {
    if (filter == "all") return true;
    return inv.status == filter;
}

Element cobalt_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 36.0).set("padding_x", 16.0).set("radius", 6.0)
        .set("size", 12.5).set("weight", "semibold").set("border", false)
        .set("background", "#2F4B9E").set("text_color", "#FFFFFF");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Element outline_btn(Ui& ui, std::string value, std::function<void()> action,
                    float height = 34.0f) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", height).set("padding_x", 14.0).set("radius", 6.0)
        .set("size", 12.0).set("weight", "medium").set("border", true)
        .set("border_width", 1.0).set("border_color", "#C3B8A6")
        .set("background", "#FCFAF5").set("text_color", "#24211C")
        .set("hover_background", "#EFE9DE");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

struct ChartState {
    std::shared_ptr<canvas::Canvas2D> canvas;
    double total = -1.0;
};

ChartState& chart_state() {
    static ChartState s;
    return s;
}

void draw_chart(canvas::Canvas2D& g, double total) {
    const float W = 520.0f;
    const float H = 148.0f;
    g.clear();
    g.reset_transform();
    g.reset_clip();
    g.set_fill(rgb(0xF2EEE6));
    g.fill_round_rect(0.0f, 0.0f, W, H, 8.0f);
    const char* months[] = {"Oct", "Nov", "Dec", "Jan", "Feb", "Mar"};
    const float vals[] = {5.2f, 6.8f, 7.4f, 6.1f, 8.6f, 9.4f};
    const float maxv = 10.0f;
    const float left = 14.0f;
    const float bottom = H - 26.0f;
    const float maxh = H - 52.0f;
    const float col = (W - 28.0f) / 6.0f;
    g.set_stroke(rgba(0x24211C, 28));
    g.set_line_width(1.0f);
    for (int i = 1; i <= 3; ++i) {
        const float y = bottom - maxh * float(i) / 3.0f;
        g.draw_line(left, y, W - 14.0f, y);
    }
    for (int i = 0; i < 6; ++i) {
        const float h = maxh * vals[i] / maxv;
        const float x = left + col * float(i) + col * 0.18f;
        const float bw = col * 0.52f;
        const bool current = i == 5;
        g.set_fill(current ? kCobalt : rgb(0xC7D0E8));
        g.fill_round_rect(x, bottom - h, bw, h, 2.0f);
        g.set_font_family("JetBrains Mono");
        g.set_font(9.0f, false);
        g.set_fill(rgba(0x24211C, 160));
        g.set_text_align(canvas::CanvasTextAlign::Center);
        g.fill_text(months[i], x + bw * 0.5f, H - 9.0f);
    }
    g.set_text_align(canvas::CanvasTextAlign::Left);
    g.set_font_family("Inter");
    g.set_font(10.5f, false);
    g.set_fill(rgba(0x24211C, 170));
    char label[64];
    std::snprintf(label, sizeof(label), "Collected  $%.1fk", total / 1000.0);
    g.fill_text(label, 16.0f, 20.0f);
    g.request_redraw();
}

void ensure_chart(double total) {
    ChartState& cs = chart_state();
    if (!cs.canvas) {
        cs.canvas = std::make_shared<canvas::Canvas2D>();
        cs.canvas->set_paint_hz(0.0f);
    }
    if (cs.total != total) {
        cs.total = total;
        draw_chart(*cs.canvas, total);
    }
}

void mark_paid(Ui& ui, int id, bool paid) {
    for (Invoice& inv : invoices()) {
        if (inv.id == id) inv.status = paid ? "paid" : "open";
    }
    ui.state().set_int("fl_rev", ui.state().get_int("fl_rev", 0) + 1);
    ui.request_repaint();
}

void register_shortcuts(Ui& ui) {
    static bool registered = false;
    if (registered) return;
    registered = true;
    Ui* host = &ui;
    ui.add_global_key_handler([host](const GlobalKeyEvent& e) -> KeyResult {
        if (!e.pressed()) return {};
        if (e.key == GLFW_KEY_ESCAPE) {
            if (host->state().get_bool("fl_ctx_open", false)) {
                host->state().set_bool("fl_ctx_open", false);
                return {true, false};
            }
            if (overlay::open(*host, kNewOpen)) {
                overlay::hide(*host, kNewOpen);
                return {true, false};
            }
            if (overlay::open(*host, kDeleteOpen)) {
                overlay::hide(*host, kDeleteOpen);
                return {true, false};
            }
        }
        if (e.ctrl() && e.key == GLFW_KEY_N) {
            overlay::show(*host, kNewOpen);
            return {true, true};
        }
        return {};
    });
}

Element build_invoice_menu(Ui& ui) {
    const int id = ui.state().get_int("fl_ctx_id", 0);
    menu::ContextMenuProps props;
    props.width = 220.0f;
    props.padding = 5.0f;
    props.gap = 2.0f;
    props.radius = 7.0f;
    props.background = "#FCFAF5";
    props.border_color = "#C3B8A6";
    props.item_height = 31.0f;
    props.item_padding = 10.0f;
    props.item_radius = 5.0f;
    props.item_text_size = 12.5f;
    props.item_text_color = "#24211C";
    props.item_hover_background = "#EDE7DA";
    auto add = [&](const char* text_value, std::function<void()> act) {
        menu::MenuItem it;
        it.label = text_value;
        it.value = text_value;
        it.on_select = [&ui, act = std::move(act)] {
            act();
            ui.state().set_bool("fl_ctx_open", false);
            ui.request_repaint();
        };
        props.items.push_back(std::move(it));
    };
    Invoice* found = nullptr;
    for (Invoice& inv : invoices()) {
        if (inv.id == id) found = &inv;
    }
    add("Mark as paid", [&ui, id] { mark_paid(ui, id, true); });
    add("Mark as open", [&ui, id] { mark_paid(ui, id, false); });
    add("Add a late fee", [&ui, id] {
        for (Invoice& inv : invoices()) {
            if (inv.id == id) inv.amount += 250.0;
        }
        ui.state().set_int("fl_rev", ui.state().get_int("fl_rev", 0) + 1);
    });
    menu::MenuItem sep;
    sep.separator = true;
    props.items.push_back(sep);
    add("Copy invoice number", [&ui, num = found ? found->number : std::string()] {
        ui.set_clipboard_text(num);
    });
    add("Delete invoice…", [&ui, id] {
        ui.state().set_int("fl_delete_id", id);
        overlay::show(ui, kDeleteOpen);
    });
    Element m = menu::build(props);
    m.absolute().left(ui.state().get_float("fl_ctx_x", 400.0f))
        .top(ui.state().get_float("fl_ctx_y", 300.0f)).index(kOverlayIndex);
    m.on_click_outside([&ui] {
        ui.state().set_bool("fl_ctx_open", false);
        ui.request_repaint();
    });
    return m;
}

Element build_new_overlay(Ui& ui) {
    overlay::OverlayProps scrim;
    scrim.state_key = kNewOpen;
    scrim.opacity = 0.36f;
    scrim.background = "#2A2116";
    Element modal = overlay::build(scrim);

    Element panel = div().flex_col().gap(12.0f).w(px(440.0f)).p(22.0f)
                        .rounded(10.0f).bg(kSheet).border(1.0f, kRule);
    panel.shadow(36.0f, 16.0f, rgba(0x2A2015, 60));
    panel.child(serif("New invoice", 24.0f, kInk, FontWeight::SemiBold));
    panel.child(ui::label("Create a draft invoice for a client.", 12.0f, kMuted));
    panel.child(ui::label("Client", 11.0f, kMuted, FontWeight::Medium));
    Element client = ui.components().create(
        "input", ui,
        Props{}.set("name", "fl_new_client").set("value", ui.state().get_string("fl_new_client", ""))
            .set("placeholder", "Studio or client name").set("height", 36.0)
            .set("size", 12.5).set("radius", 6.0).set("background", "#FFFDF8")
            .set("border_color", "#C3B8A6"));
    client.on_text_change([&ui](const std::string& v) { ui.state().set_string("fl_new_client", v); });
    panel.child(client);
    panel.child(ui::label("Amount", 11.0f, kMuted, FontWeight::Medium));
    Element amount = ui.components().create(
        "input", ui,
        Props{}.set("name", "fl_new_amount").set("value", ui.state().get_string("fl_new_amount", ""))
            .set("placeholder", "2400").set("height", 36.0).set("size", 12.5)
            .set("radius", 6.0).set("background", "#FFFDF8").set("border_color", "#C3B8A6"));
    amount.on_text_change([&ui](const std::string& v) { ui.state().set_string("fl_new_amount", v); });
    panel.child(amount);
    Element actions = div().flex().items_center().justify_end().gap(8.0f).w(pct(100.0f)).pt(4.0f);
    actions.child(outline_btn(ui, "Cancel", [&ui] { overlay::hide(ui, kNewOpen); }, 36.0f));
    actions.child(cobalt_btn(ui, "Create invoice", [&ui] {
        std::string client_name = ui.state().get_string("fl_new_client", "");
        if (client_name.empty()) client_name = "Untitled client";
        double amt = 0.0;
        try { amt = std::stod(ui.state().get_string("fl_new_amount", "0")); } catch (...) { amt = 0.0; }
        if (amt <= 0.0) amt = 1200.0;
        Invoice inv;
        inv.id = next_invoice_id();
        char num[24];
        const int count = 18 + int(invoices().size());
        std::snprintf(num, sizeof(num), "2026-%03d", count);
        inv.number = num;
        inv.client = client_name;
        inv.project = "New project";
        inv.due = "30 Mar";
        inv.amount = amt;
        inv.status = "open";
        inv.items = {{"Design services", amt}};
        invoices().insert(invoices().begin(), inv);
        ui.state().set_int("fl_selected", inv.id);
        ui.state().set_string("fl_new_client", "");
        ui.state().set_string("fl_new_amount", "");
        ui.state().set_int("fl_new_gen", ui.state().get_int("fl_new_gen", 0) + 1);
        ui.state().set_string("fl_last", "Created invoice " + inv.number);
        overlay::hide(ui, kNewOpen);
        ui.request_repaint();
    }));
    panel.child(actions);
    overlay::dismiss_on_outside(panel, ui, kNewOpen);
    modal.child(panel);
    return modal;
}

Element build_delete_overlay(Ui& ui) {
    overlay::OverlayProps scrim;
    scrim.state_key = kDeleteOpen;
    scrim.opacity = 0.36f;
    scrim.background = "#2A2116";
    Element modal = overlay::build(scrim);
    const int id = ui.state().get_int("fl_delete_id", 0);
    std::string number;
    for (const Invoice& inv : invoices()) {
        if (inv.id == id) number = inv.number;
    }
    Element panel = div().flex_col().gap(12.0f).w(px(400.0f)).p(22.0f)
                        .rounded(10.0f).bg(kSheet).border(1.0f, kRule);
    panel.shadow(36.0f, 16.0f, rgba(0x2A2015, 60));
    panel.child(serif("Delete invoice " + number + "?", 22.0f, kInk, FontWeight::SemiBold));
    panel.child(ui::label("This removes the record from the ledger. It cannot be undone in this demo.",
                          12.0f, kMuted, FontWeight::Regular, 1.45f));
    Element actions = div().flex().items_center().justify_end().gap(8.0f).w(pct(100.0f));
    actions.child(outline_btn(ui, "Cancel", [&ui] { overlay::hide(ui, kDeleteOpen); }, 36.0f));
    Props dp;
    dp.set("value", "Delete").set("compact", true).set("fit_content", true)
        .set("height", 36.0).set("padding_x", 16.0).set("radius", 6.0)
        .set("size", 12.5).set("weight", "semibold").set("border", false)
        .set("background", "#C05A3C").set("text_color", "#FFFFFF");
    Element del = ui.components().create("button", ui, dp);
    del.on_click([&ui, id] {
        auto& list = invoices();
        list.erase(std::remove_if(list.begin(), list.end(),
                                  [id](const Invoice& inv) { return inv.id == id; }),
                   list.end());
        ui.state().set_int("fl_rev", ui.state().get_int("fl_rev", 0) + 1);
        ui.state().set_string("fl_last", "Invoice removed");
        overlay::hide(ui, kDeleteOpen);
        ui.request_repaint();
    });
    actions.child(del);
    panel.child(actions);
    overlay::dismiss_on_outside(panel, ui, kDeleteOpen);
    modal.child(panel);
    return modal;
}

Element view(Ui& ui) {
    register_shortcuts(ui);
    const Theme& t = ui.theme();
    const std::string filter = ui.state().get_string("fl_filter", "all");
    const std::string search = ui.state().get_string("fl_search", "");
    const std::string sort = ui.state().get_string("fl_sort", "Due date");
    const int selected_id = ui.state().get_int("fl_selected", 1);
    const std::string last = ui.state().get_string("fl_last", "Ledger up to date");

    auto& list = invoices();
    double outstanding = 0.0, overdue = 0.0, paid_total = 0.0;
    for (const Invoice& inv : list) {
        if (inv.status == "paid") paid_total += inv.amount;
        else outstanding += inv.amount;
        if (inv.status == "overdue") overdue += inv.amount;
    }
    ensure_chart(paid_total);
    const Invoice* selected = nullptr;
    for (const Invoice& inv : list) {
        if (inv.id == selected_id) selected = &inv;
    }
    if (!selected && !list.empty()) selected = &list.front();
    const int sel_id = selected ? selected->id : -1;

    Element root = div().flex().size_full().bg(kDesk).font_family("Inter");

    // ── Navigation and status filters ───────────────────────────────────────
    Element side = div().flex_col().gap(10.0f).w(px(236.0f)).shrink(0.0f)
                       .h(pct(100.0f)).p(20.0f).bg(kPanel);
    Element brand = div().flex().items_baseline().gap(8.0f).w(pct(100.0f));
    brand.child(serif("Folio", 30.0f, kInk, FontWeight::SemiBold));
    brand.child(mono("studio", 10.5f, kMuted));
    side.child(brand);
    side.child(ui::label("Atelier Noro, independent design studio", 11.5f, kMuted,
                         FontWeight::Regular, 1.4f));
    side.child(div().h(px(8.0f)));
    side.child(ui::rule(kRule2));

    struct FilterDef { const char* id; const char* label; };
    const FilterDef filters[] = {
        {"all", "All invoices"}, {"open", "Open"}, {"overdue", "Overdue"}, {"paid", "Paid"},
    };
    for (const FilterDef& f : filters) {
        int count = 0;
        for (const Invoice& inv : list) {
            if (lookup_filter(f.id, inv)) ++count;
        }
        const bool sel = filter == f.id;
        Element row = div().flex().items_center().gap(8.0f).w(pct(100.0f)).px(9.0f).h(px(34.0f))
                          .rounded(7.0f).bg(sel ? kCotton : colors::transparent)
                          .cursor(Cursor::Hand);
        row.child(ui::label(f.label, 12.5f, sel ? kInk : kMuted,
                            sel ? FontWeight::SemiBold : FontWeight::Regular));
        row.child(spacer());
        row.child(mono(std::to_string(count), 10.5f, sel ? kCobalt : kMuted));
        if (!sel) {
            Style hover = row.style();
            hover.bg = with_alpha(kCotton, 0.55f);
            row.hover_style(hover);
        }
        row.on_click([&ui, id = std::string(f.id)] { ui.state().set_string("fl_filter", id); });
        side.child(row);
    }
    side.child(spacer());
    side.child(ui::rule(kRule2));
    Element profile = div().flex().items_center().gap(10.0f).w(pct(100.0f));
    Element avatar = div().flex().items_center().justify_center().size(px(34.0f), px(34.0f))
                         .rounded_full().bg(kCobalt);
    avatar.child(serif("N", 16.0f, colors::white, FontWeight::SemiBold));
    profile.child(avatar);
    Element pcol = div().flex_col().gap(1.0f);
    pcol.child(ui::label("Nora Vidal", 12.0f, kInk, FontWeight::SemiBold));
    pcol.child(ui::label("Studio owner", 10.5f, kMuted));
    profile.child(pcol);
    side.child(profile);
    side.child(ui::label(last, 10.0f, kMuted));
    root.child(side);

    // ── Main ledger ─────────────────────────────────────────────────────────
    Element main = div().flex_col().gap(16.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                        .h(pct(100.0f)).p(26.0f).scroll_enabled(true).scroll_key("fl_main");

    Element head = div().flex().items_end().gap(14.0f).w(pct(100.0f));
    Element title_col = div().flex_col().gap(4.0f).grow(1.0f).basis(px(0.0f));
    title_col.child(serif("Invoices", 34.0f, kInk, FontWeight::SemiBold));
    title_col.child(ui::label("Six records, kept in one ledger for spring.", 12.0f, kMuted));
    head.child(title_col);
    Element search_el = ui.components().create(
        "input", ui,
        Props{}.set("name", "fl_search").set("value", search)
            .set("placeholder", "Search client or number").set("height", 36.0)
            .set("width", 214.0).set("size", 12.0).set("radius", 6.0)
            .set("background", "#FCFAF5").set("border_color", "#C3B8A6"));
    search_el.on_text_change([&ui](const std::string& v) { ui.state().set_string("fl_search", v); });
    head.child(search_el);
    head.child(cobalt_btn(ui, "New invoice", [&ui] { overlay::show(ui, kNewOpen); }));
    main.child(head);

    // Figures on paper, separated by hairlines rather than equal cards.
    Element figures = div().flex().items_end().gap(0.0f).w(pct(100.0f)).pt(4.0f);
    Element out_col = div().flex_col().gap(2.0f).w(px(260.0f)).shrink(0.0f);
    out_col.child(ui::label("Outstanding", 11.0f, kMuted, FontWeight::Medium));
    out_col.child(serif(money(outstanding), 38.0f, kInk, FontWeight::SemiBold, 1.0f));
    out_col.child(mono(std::to_string(std::count_if(list.begin(), list.end(),
                                                    [](const Invoice& i) { return i.status != "paid"; })) +
                       " open records", 10.5f, kMuted));
    figures.child(out_col);
    Element r1 = div().w(px(1.0f)).h(px(54.0f)).bg(kRule);
    figures.child(r1);
    Element over_col = div().flex_col().gap(2.0f).px(20.0f);
    over_col.child(ui::label("Overdue", 11.0f, kMuted, FontWeight::Medium));
    over_col.child(serif(money(overdue), 24.0f, kCoral, FontWeight::SemiBold, 1.1f));
    figures.child(over_col);
    Element r2 = div().w(px(1.0f)).h(px(54.0f)).bg(kRule);
    figures.child(r2);
    Element paid_col = div().flex_col().gap(2.0f).px(20.0f);
    paid_col.child(ui::label("Paid this season", 11.0f, kMuted, FontWeight::Medium));
    paid_col.child(serif(money(paid_total), 24.0f, kCobalt, FontWeight::SemiBold, 1.1f));
    figures.child(paid_col);
    figures.child(spacer());
    figures.child(ui::label("Six month view", 10.5f, kMuted));
    main.child(figures);
    main.child(ui::rule(kRule2));

    Element content = div().flex().items_start().gap(22.0f).w(pct(100.0f)).grow(1.0f)
                          .basis(px(0.0f)).min_h(px(0.0f));

    // Left: list + chart.
    Element left = div().flex_col().gap(14.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
    Element list_col = div().flex_col().gap(0.0f).w(pct(100.0f));
    std::string q = search;
    std::transform(q.begin(), q.end(), q.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    std::vector<const Invoice*> rows;
    for (const Invoice& inv : list) {
        if (!lookup_filter(filter, inv)) continue;
        std::string hay = inv.client + " " + inv.number + " " + inv.project;
        std::transform(hay.begin(), hay.end(), hay.begin(),
                       [](unsigned char c) { return char(std::tolower(c)); });
        if (!q.empty() && hay.find(q) == std::string::npos) continue;
        rows.push_back(&inv);
    }
    std::sort(rows.begin(), rows.end(), [&](const Invoice* a, const Invoice* b) {
        if (sort == "Amount") return a->amount > b->amount;
        if (sort == "Client") return a->client < b->client;
        return a->number > b->number;
    });
    Element list_head = div().flex().items_center().w(pct(100.0f)).py(8.0f);
    list_head.child(mono("INVOICE", 9.5f, kMuted, FontWeight::Medium));
    list_head.child(spacer());
    list_head.child(ui::label("Sort", 10.0f, kMuted));
    select::SelectProps sort_sel;
    sort_sel.name = "fl_sort_sel";
    sort_sel.value = sort;
    sort_sel.width = 126.0f;
    sort_sel.height = 28.0f;
    sort_sel.text_size = 11.0f;
    sort_sel.radius = 5.0f;
    sort_sel.background = "#FCFAF5";
    sort_sel.border_color = "#C3B8A6";
    sort_sel.chevron_size = 12.0f;
    sort_sel.menu.width = 126.0f;
    sort_sel.menu.radius = 6.0f;
    sort_sel.menu.background = "#FCFAF5";
    sort_sel.menu.border_color = "#C3B8A6";
    sort_sel.menu.item_height = 27.0f;
    sort_sel.menu.item_radius = 4.0f;
    sort_sel.menu.item_text_size = 11.5f;
    sort_sel.menu.item_hover_background = "#EDE7DA";
    sort_sel.on_change = [&ui](std::string v) { ui.state().set_string("fl_sort", v); };
    for (const char* s : {"Due date", "Amount", "Client"}) {
        menu::MenuItem it;
        it.label = s;
        it.value = s;
        sort_sel.menu.items.push_back(it);
    }
    list_head.child(select::build(ui, sort_sel));
    list_col.child(list_head);
    list_col.child(ui::rule(kRule2));
    if (rows.empty()) {
        Element empty = div().flex_col().gap(4.0f).py(28.0f);
        empty.child(serif("No invoices here", 18.0f, kInk, FontWeight::SemiBold));
        empty.child(ui::label("Try another filter or create a new invoice.", 12.0f, kMuted));
        list_col.child(empty);
    }
    for (const Invoice* inv : rows) {
        const bool sel = inv->id == sel_id;
        Element row = div().flex().items_center().gap(12.0f).w(pct(100.0f)).py(11.0f).px(8.0f)
                          .bg(sel ? kPanel : colors::transparent).cursor(Cursor::Hand);
        row.child(mono(inv->number, 11.0f, sel ? kCobalt : kMuted));
        Element col = div().flex_col().gap(2.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
        col.child(ui::label(inv->client, 12.8f, kInk, FontWeight::SemiBold));
        col.child(ui::label(inv->project + ", due " + inv->due, 10.8f, kMuted));
        row.child(col);
        row.child(ui::label(inv->status == "paid" ? "Paid" : inv->status == "overdue" ? "Overdue" : "Open",
                            10.5f, status_color(inv->status), FontWeight::Medium));
        Element amt = mono(money(inv->amount), 12.0f, kInk, FontWeight::Medium);
        amt.w(px(74.0f)).text_align(TextAlign::End);
        row.child(amt);
        if (!sel) {
            Style hover = row.style();
            hover.bg = with_alpha(kPanel, 0.55f);
            row.hover_style(hover);
        }
        const int row_id = inv->id;
        row.on_click([&ui, row_id] { ui.state().set_int("fl_selected", row_id); });
        row.on_right_click([&ui, row_id](float, float) {
            const PointerPosition pos = ui.pointer_position();
            ui.state().set_int("fl_ctx_id", row_id);
            ui.state().set_float("fl_ctx_x", std::clamp(pos.x, 8.0f, std::max(8.0f, ui.width() - 240.0f)));
            ui.state().set_float("fl_ctx_y", std::clamp(pos.y, 8.0f, std::max(8.0f, ui.height() - 190.0f)));
            ui.state().set_bool("fl_ctx_open", true);
        });
        list_col.child(row);
        list_col.child(ui::rule(with_alpha(kRule, 0.8f)));
    }
    left.child(list_col);

    Element chart_host = div().w(pct(100.0f)).h(px(148.0f)).pt(4.0f);
    canvas::CanvasProps cp;
    cp.width = 520.0f;
    cp.height = 148.0f;
    cp.radius = 8.0f;
    cp.canvas = chart_state().canvas;
    Element chart = canvas::build(cp);
    chart.w(pct(100.0f)).h(px(148.0f));
    chart_host.child(chart);
    left.child(chart_host);
    content.child(left);

    // Right: the invoice as a printed sheet.
    Element sheet_host = div().flex_col().gap(12.0f).w(px(468.0f)).shrink(0.0f);
    Element sheet = div().flex_col().gap(0.0f).w(pct(100.0f)).p(26.0f)
                        .bg(kSheet).border(1.0f, rgb(0xE2D9C9));
    sheet.shadow(28.0f, 12.0f, rgba(0x2A2015, 46));
    if (selected) {
        Element sheet_top = div().flex().items_start().gap(12.0f).w(pct(100.0f));
        Element studio = div().flex_col().gap(2.0f).grow(1.0f).basis(px(0.0f));
        studio.child(serif("Atelier Noro", 19.0f, kInk, FontWeight::SemiBold));
        studio.child(ui::label("Design studio, Lisbon", 10.5f, kMuted));
        sheet_top.child(studio);
        Element no_col = div().flex_col().items_end().gap(2.0f);
        no_col.child(serif("Invoice", 14.0f, kInk, FontWeight::Regular));
        no_col.child(mono(selected->number, 10.5f, kMuted));
        sheet_top.child(no_col);
        sheet.child(sheet_top);
        sheet.child(div().h(px(14.0f)));
        sheet.child(ui::rule(kRule2));
        sheet.child(div().h(px(14.0f)));

        Element bill = div().flex().items_start().gap(12.0f).w(pct(100.0f));
        Element bill_to = div().flex_col().gap(2.0f).grow(1.0f).basis(px(0.0f));
        bill_to.child(ui::label("Billed to", 10.0f, kMuted, FontWeight::Medium));
        bill_to.child(serif(selected->client, 17.0f, kInk, FontWeight::Regular));
        bill_to.child(ui::label(selected->project, 11.0f, kMuted));
        bill.child(bill_to);
        Element due_col = div().flex_col().items_end().gap(2.0f);
        due_col.child(ui::label("Due", 10.0f, kMuted, FontWeight::Medium));
        due_col.child(mono(selected->due + ", 2026", 11.0f, kInk));
        bill.child(due_col);
        sheet.child(bill);
        sheet.child(div().h(px(18.0f)));

        Element items_head = div().flex().items_center().w(pct(100.0f)).pb(6.0f);
        items_head.child(ui::label("Description", 10.0f, kMuted, FontWeight::Medium));
        items_head.child(spacer());
        items_head.child(ui::label("Amount", 10.0f, kMuted, FontWeight::Medium));
        sheet.child(items_head);
        sheet.child(ui::rule(kRule2));
        for (const auto& [desc, price] : selected->items) {
            Element row = div().flex().items_center().w(pct(100.0f)).py(8.0f);
            row.child(ui::label(desc, 12.0f, kInk));
            row.child(spacer());
            row.child(mono(money(price), 11.5f, kInk));
            sheet.child(row);
            sheet.child(ui::rule(kRule));
        }
        sheet.child(div().h(px(12.0f)));
        Element total = div().flex().items_center().w(pct(100.0f));
        total.child(serif("Total", 17.0f, kInk, FontWeight::SemiBold));
        total.child(spacer());
        total.child(mono(money(selected->amount), 16.0f, kInk, FontWeight::Medium));
        sheet.child(total);
        sheet.child(div().h(px(14.0f)));
        sheet.child(ui::rule(kRule));
        sheet.child(div().h(px(10.0f)));
        Element foot = div().flex().items_end().w(pct(100.0f));
        Element terms = div().flex_col().gap(3.0f).grow(1.0f).basis(px(0.0f));
        terms.child(ui::label("Payment within 14 days", 10.5f, kMuted));
        terms.child(mono("PT50 0002 0123 1234 5678 9015 4", 9.0f, kMuted));
        foot.child(terms);
        if (selected->status == "paid") {
          Element stamp = div().px(12.0f).py(5.0f).rounded(4.0f).bg(kCobaltSoft)
                              .border(2.0f, kCobalt);
          stamp.child(serif("Paid", 17.0f, kCobalt, FontWeight::SemiBold));
          foot.child(stamp);
        } else if (selected->status == "overdue") {
          Element stamp = div().px(12.0f).py(5.0f).rounded(4.0f).bg(rgb(0xFAE8E1))
                              .border(2.0f, kCoral);
          stamp.child(serif("Overdue", 17.0f, kCoral, FontWeight::SemiBold));
          foot.child(stamp);
        }
        sheet.child(foot);
    }
    sheet_host.child(sheet);
    if (selected) {
        Element sheet_actions = div().flex().items_center().gap(8.0f).w(pct(100.0f));
        if (selected->status != "paid") {
            sheet_actions.child(cobalt_btn(ui, "Mark as paid", [&ui, id = selected->id] {
                mark_paid(ui, id, true);
            }));
        } else {
            sheet_actions.child(outline_btn(ui, "Reopen invoice", [&ui, id = selected->id] {
                mark_paid(ui, id, false);
            }, 36.0f));
        }
        std::string copy_text = selected->number + " / " + selected->client + " / " +
                                money(selected->amount, true) + " / due " + selected->due;
        sheet_actions.child(outline_btn(ui, "Copy summary", [&ui, copy_text] {
            ui.set_clipboard_text(copy_text);
        }, 36.0f));
        sheet_host.child(sheet_actions);
    }
    content.child(sheet_host);
    main.child(content);
    root.child(main);

    if (ui.state().get_bool("fl_ctx_open", false)) root.child(build_invoice_menu(ui));
    if (overlay::open(ui, kNewOpen)) root.child(build_new_overlay(ui));
    if (overlay::open(ui, kDeleteOpen)) root.child(build_delete_overlay(ui));
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Folio";
    options.width = 1360;
    options.height = 860;
    options.size_limits.min_width = 1040;
    options.size_limits.min_height = 640;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Regular.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Medium.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-SemiBold.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Bold.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
    }, "Inter");
    return App::run(bamboo_app_window(), theme(), view);
}