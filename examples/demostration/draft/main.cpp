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

// Draft — a blueprint desk for two 3D scenes.
// Prussian-blue drawing sheet, white line ink, hairline dimensions and one
// vermilion signal. A Canvas2D sheet frames the live Scene3D viewport, with
// grid, dimension strings, title block and editable scene controls.

#include "ui_kit.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/checkbox/CheckboxApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/scene3d/Scene3DApi.hpp>
#include <bamboo/components/select/SelectApi.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

const Color kBlue = rgb(0x0F3049);
const Color kBlue2 = rgb(0x0B273C);
const Color kBlue3 = rgb(0x092033);
const Color kInk = rgb(0xEDF6FC);
const Color kInk2 = rgb(0xC6DDEB);
const Color kMuted = rgb(0x9CBBCE);
const Color kRule = rgb(0x3A6580);
const Color kRule2 = rgb(0x5583A0);
const Color kSignal = rgb(0xFF7A4A);
const Color kSignalDeep = rgb(0x5A2414);

constexpr float kSheetW = 820.0f;
constexpr float kSheetH = 560.0f;
constexpr float kSceneW = 640.0f;
constexpr float kSceneH = 384.0f;
constexpr float kSceneX = (kSheetW - kSceneW) * 0.5f;
constexpr float kSceneY = 78.0f;

struct Sheet {
    const char* preset;
    const char* title;
    const char* number;
    const char* description;
    const char* objects[3];
    int object_count;
};

const Sheet kSheets[] = {
    {"demo_cube", "Courtyard study", "01",
     "A low pavilion mass, one sphere marker and a ground plane lit from the left.",
     {"Ground plane", "Pavilion cube", "Marker sphere"}, 3},
    {"demo_cube", "Evening massing", "02",
     "The same pavilion studied as evening light and time offset across the sheet.",
     {"Ground plane", "Pavilion cube", "Marker sphere"}, 3},
};
// The second scene preset is available from the scene select below.
const char* kPresets[] = {"demo_cube", "demo_custom"};

Theme theme() {
    Theme t = Theme::dark();
    t.bg = kBlue;
    t.surface = kBlue2;
    t.surface_alt = kBlue3;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kSignal;
    t.primary_fg = rgb(0x2A0E05);
    t.danger = rgb(0xFF8A6B);
    t.success = kInk;
    t.shadow_color = rgba(0x03101A, 150);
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

Element display(std::string value, float size, Color color,
                FontWeight weight = FontWeight::SemiBold, float lh = 1.05f) {
    return ui::label(std::move(value), size, color, weight, lh, "URW Gothic");
}

Element mono(std::string value, float size, Color color,
             FontWeight weight = FontWeight::Regular, float lh = 1.35f) {
    return ui::label(std::move(value), size, color, weight, lh, "JetBrains Mono");
}

Element primary_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 34.0).set("padding_x", 14.0).set("radius", 0.0)
        .set("size", 12.0).set("weight", "semibold").set("border", false)
        .set("background", "#FF7A4A").set("text_color", "#2A0E05");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Element outline_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 32.0).set("padding_x", 13.0).set("radius", 0.0)
        .set("size", 11.5).set("weight", "semibold").set("border", true)
        .set("border_width", 1.0).set("border_color", "#EDF6FC")
        .set("background", "transparent").set("text_color", "#EDF6FC")
        .set("hover_background", "#EDF6FC").set("hover_text_color", "#0B273C");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

struct SheetCanvas {
    std::shared_ptr<canvas::Canvas2D> canvas;
    bool grid = false;
    bool dims = false;
    int sheet = -1;
};

SheetCanvas& sheet_canvas() {
    static SheetCanvas s;
    return s;
}

void draw_sheet(canvas::Canvas2D& g, bool grid, bool dims, int sheet) {
    g.clear();
    g.reset_transform();
    g.reset_clip();
    g.set_fill(kBlue);
    g.fill_rect(0.0f, 0.0f, kSheetW, kSheetH);

    if (grid) {
        for (float x = 0.0f; x <= kSheetW; x += 20.0f) {
            const bool major = std::fmod(x, 100.0f) < 0.5f;
            g.set_fill(rgba(0xEDF6FC, major ? 26 : 11));
            g.fill_rect(x, 0.0f, 1.0f, kSheetH);
        }
        for (float y = 0.0f; y <= kSheetH; y += 20.0f) {
            const bool major = std::fmod(y, 100.0f) < 0.5f;
            g.set_fill(rgba(0xEDF6FC, major ? 26 : 11));
            g.fill_rect(0.0f, y, kSheetW, 1.0f);
        }
    }

    // Sheet keylines and corner ticks.
    g.set_stroke(rgba(0xEDF6FC, 170));
    g.set_line_width(1.0f);
    g.begin_path();
    g.rect_path(14.0f, 14.0f, kSheetW - 28.0f, kSheetH - 28.0f);
    g.stroke();
    g.set_stroke(rgba(0xEDF6FC, 70));
    g.begin_path();
    g.rect_path(20.0f, 20.0f, kSheetW - 40.0f, kSheetH - 40.0f);
    g.stroke();
    g.set_stroke(kSignal);
    g.set_line_width(2.0f);
    const float tick = 14.0f;
    const float xs[] = {14.0f, kSheetW - 14.0f};
    const float ys[] = {14.0f, kSheetH - 14.0f};
    for (int i = 0; i < 2; ++i) {
        for (int j = 0; j < 2; ++j) {
            const float dx = i == 0 ? 1.0f : -1.0f;
            const float dy = j == 0 ? 1.0f : -1.0f;
            g.draw_line(xs[i], ys[j], xs[i] + dx * tick, ys[j]);
            g.draw_line(xs[i], ys[j], xs[i], ys[j] + dy * tick);
        }
    }

    // Viewport frame.
    g.set_stroke(kInk);
    g.set_line_width(1.5f);
    g.begin_path();
    g.rect_path(kSceneX, kSceneY, kSceneW, kSceneH);
    g.stroke();
    g.set_stroke(kSignal);
    g.set_line_width(2.0f);
    g.draw_line(kSceneX, kSceneY, kSceneX + 22.0f, kSceneY);
    g.draw_line(kSceneX, kSceneY, kSceneX, kSceneY + 22.0f);

    if (dims) {
        g.set_font_family("JetBrains Mono");
        g.set_font(10.0f, false);
        g.set_fill(rgba(0xEDF6FC, 200));
        g.set_stroke(rgba(0xEDF6FC, 120));
        g.set_line_width(1.0f);
        // Width dimension above the viewport.
        const float dy = kSceneY - 22.0f;
        g.draw_line(kSceneX, dy, kSceneX + kSceneW, dy);
        g.draw_line(kSceneX, dy - 5.0f, kSceneX, dy + 5.0f);
        g.draw_line(kSceneX + kSceneW, dy - 5.0f, kSceneX + kSceneW, dy + 5.0f);
        g.fill_rect(kSceneX + kSceneW * 0.5f - 42.0f, dy - 14.0f, 84.0f, 14.0f);
        g.set_fill(kBlue3);
        g.fill_rect(kSceneX + kSceneW * 0.5f - 42.0f, dy - 14.0f, 84.0f, 14.0f);
        g.set_fill(kInk2);
        g.set_text_align(canvas::CanvasTextAlign::Center);
        g.fill_text("640.00", kSceneX + kSceneW * 0.5f, dy - 3.0f);
        // Height dimension on the left.
        const float dx = kSceneX - 22.0f;
        g.set_stroke(rgba(0xEDF6FC, 120));
        g.draw_line(dx, kSceneY, dx, kSceneY + kSceneH);
        g.draw_line(dx - 5.0f, kSceneY, dx + 5.0f, kSceneY);
        g.draw_line(dx - 5.0f, kSceneY + kSceneH, dx + 5.0f, kSceneY + kSceneH);
        g.set_fill(kBlue3);
        g.fill_rect(dx - 18.0f, kSceneY + kSceneH * 0.5f - 7.0f, 38.0f, 14.0f);
        g.set_fill(kInk2);
        g.fill_text("384.00", dx - 1.0f, kSceneY + kSceneH * 0.5f + 3.0f);
        g.set_text_align(canvas::CanvasTextAlign::Left);
    }

    // Title block bottom right.
    const float tbW = 286.0f;
    const float tbH = 58.0f;
    const float tbX = kSheetW - 34.0f - tbW;
    const float tbY = kSheetH - 34.0f - tbH;
    g.set_fill(kBlue2);
    g.fill_rect(tbX, tbY, tbW, tbH);
    g.set_stroke(kInk);
    g.set_line_width(1.0f);
    g.begin_path();
    g.rect_path(tbX, tbY, tbW, tbH);
    g.stroke();
    g.set_stroke(rgba(0xEDF6FC, 120));
    g.draw_line(tbX, tbY + 26.0f, tbX + tbW, tbY + 26.0f);
    g.draw_line(tbX + 128.0f, tbY, tbX + 128.0f, tbY + tbH);
    g.set_font_family("JetBrains Mono");
    g.set_font(10.0f, true);
    g.set_fill(kInk);
    g.fill_text("DRAFT / STRUCTURE", tbX + 10.0f, tbY + 17.0f);
    g.set_font(9.0f, false);
    g.set_fill(kMuted);
    char sheet_no[16];
    std::snprintf(sheet_no, sizeof(sheet_no), "SHEET %02d", sheet + 1);
    g.fill_text(sheet_no, tbX + 138.0f, tbY + 17.0f);
    g.fill_text(kSheets[sheet].title, tbX + 10.0f, tbY + 42.0f);
    g.set_text_align(canvas::CanvasTextAlign::Right);
    g.fill_text("1 : 50", tbX + tbW - 10.0f, tbY + 42.0f);
    g.set_text_align(canvas::CanvasTextAlign::Left);

    // Sheet index block bottom left.
    g.set_font(9.0f, false);
    g.set_fill(kMuted);
    g.fill_text("DRAWN  AV", 34.0f, kSheetH - 56.0f);
    g.fill_text("CHECKED  --", 34.0f, kSheetH - 42.0f);
    g.fill_text("UNITS  MILLIMETRES", 34.0f, kSheetH - 28.0f);

    // Viewport label.
    g.set_font(10.0f, true);
    g.set_fill(kSignal);
    g.fill_text("LIVE 3D VIEWPORT", kSceneX + 4.0f, kSceneY - 6.0f);
    g.request_redraw();
}

void ensure_sheet(bool grid, bool dims, int sheet) {
    SheetCanvas& sc = sheet_canvas();
    if (!sc.canvas) {
        sc.canvas = std::make_shared<canvas::Canvas2D>();
        sc.canvas->set_paint_hz(0.0f);
    }
    if (sc.grid != grid || sc.dims != dims || sc.sheet != sheet) {
        sc.grid = grid;
        sc.dims = dims;
        sc.sheet = sheet;
        draw_sheet(*sc.canvas, grid, dims, sheet);
    }
}

void register_shortcuts(Ui& ui) {
    static bool registered = false;
    if (registered) return;
    registered = true;
    Ui* host = &ui;
    ui.add_global_key_handler([host](const GlobalKeyEvent& e) -> KeyResult {
        if (!e.pressed()) return {};
        if (e.key == GLFW_KEY_SPACE && !host->text_input_focused()) {
            host->state().set_bool("dr_paused", !host->state().get_bool("dr_paused", false));
            host->request_repaint();
            return {true, true};
        }
        if (e.key == GLFW_KEY_ESCAPE && host->state().get_bool("dr_ctx_open", false)) {
            host->state().set_bool("dr_ctx_open", false);
            return {true, false};
        }
        return {};
    });
}

Element build_view_menu(Ui& ui) {
    menu::ContextMenuProps props;
    props.width = 204.0f;
    props.padding = 4.0f;
    props.gap = 2.0f;
    props.radius = 0.0f;
    props.background = "#0B273C";
    props.border_color = "#5583A0";
    props.item_height = 30.0f;
    props.item_padding = 9.0f;
    props.item_radius = 0.0f;
    props.item_text_size = 12.0f;
    props.item_text_color = "#EDF6FC";
    props.item_hover_background = "#123B56";
    auto add = [&](const char* text_value, std::function<void()> act) {
        menu::MenuItem it;
        it.label = text_value;
        it.value = text_value;
        it.on_select = [&ui, act = std::move(act)] {
            act();
            ui.state().set_bool("dr_ctx_open", false);
            ui.request_repaint();
        };
        props.items.push_back(std::move(it));
    };
    add("Reset time to zero", [&ui] { ui.state().set_float("dr_time", 0.0f); });
    add("Toggle pause", [&ui] {
        ui.state().set_bool("dr_paused", !ui.state().get_bool("dr_paused", false));
    });
    add("Copy sheet specification", [&ui] {
        const std::string preset = ui.state().get_string("dr_scene", "demo_cube");
        ui.set_clipboard_text("Draft sheet 01 / preset " + preset + " / 640 x 384 / scale 1:50");
        ui.state().set_string("dr_last", "Copied sheet specification");
    });
    Element m = menu::build(props);
    m.absolute().left(ui.state().get_float("dr_ctx_x", 300.0f))
        .top(ui.state().get_float("dr_ctx_y", 260.0f)).index(kOverlayIndex);
    m.on_click_outside([&ui] {
        ui.state().set_bool("dr_ctx_open", false);
        ui.request_repaint();
    });
    return m;
}

Element view(Ui& ui) {
    register_shortcuts(ui);
    const Theme& t = ui.theme();
    const int sheet_idx = std::clamp(ui.state().get_int("dr_sheet", 0), 0, 1);
    const std::string scene = ui.state().get_string("dr_scene", "demo_cube");
    const float time_offset = std::clamp(ui.state().get_float("dr_time", 0.0f), 0.0f, 30.0f);
    const bool paused = ui.state().get_bool("dr_paused", false);
    const bool show_grid = ui.state().get_bool("dr_grid", true);
    const bool show_dims = ui.state().get_bool("dr_dims", true);
    const float res = std::clamp(ui.state().get_float("dr_res", 1.0f), 0.5f, 1.5f);
    const std::string last = ui.state().get_string("dr_last", "Sheet ready");
    ensure_sheet(show_grid, show_dims, sheet_idx);

    Element root = div().flex_col().size_full().bg(kBlue).font_family("Inter");

    // ── Masthead ────────────────────────────────────────────────────────────
    Element top = div().flex().items_center().gap(12.0f).h(px(54.0f)).px(18.0f)
                      .w(pct(100.0f)).bg(kBlue2);
    top.child(ui::icon_el(pi::layers, 16.0f, "primary"));
    top.child(display("DRAFT", 22.0f, kInk, FontWeight::SemiBold));
    top.child(div().w(px(1.0f)).h(px(16.0f)).bg(kRule));
    char head_sheet[32];
    std::snprintf(head_sheet, sizeof(head_sheet), "SHEET %02d / STRUCTURE STUDY", sheet_idx + 1);
    top.child(mono(head_sheet, 9.5f, kMuted));
    top.child(spacer());
    top.child(mono(last, 10.0f, kMuted));
    top.child(outline_btn(ui, "Copy spec", [&ui, scene] {
        ui.set_clipboard_text("Draft sheet / " + ui.state().get_string("dr_scene", "demo_cube") +
                              " / 640 x 384 / 1:50");
        ui.state().set_string("dr_last", "Copied sheet specification");
        (void)scene;
    }));
    root.child(top);
    root.child(ui::rule(kRule));

    Element body = div().flex().grow(1.0f).basis(px(0.0f)).w(pct(100.0f)).min_h(px(0.0f));

    // ── Sheet index ─────────────────────────────────────────────────────────
    Element side = div().flex_col().gap(10.0f).w(px(244.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(16.0f).bg(kBlue2).border(0.0f, kRule);
    side.child(mono("SHEETS", 9.5f, kMuted, FontWeight::Medium));
    for (int i = 0; i < 2; ++i) {
        const bool sel = sheet_idx == i;
        Element row = div().flex_col().gap(3.0f).w(pct(100.0f)).p(10.0f).cursor(Cursor::Hand)
                          .bg(sel ? kBlue3 : colors::transparent)
                          .border(1.0f, sel ? kRule2 : colors::transparent);
        Element line = div().flex().items_center().gap(7.0f);
        line.child(mono(kSheets[i].number, 10.0f, sel ? kSignal : kMuted, FontWeight::Medium));
        line.child(display(kSheets[i].title, 13.5f, sel ? kInk : kInk2,
                           sel ? FontWeight::SemiBold : FontWeight::Regular, 1.15f));
        row.child(line);
        row.child(ui::label(kSheets[i].description, 10.5f, kMuted, FontWeight::Regular, 1.4f));
        if (!sel) {
            Style hover = row.style();
            hover.bg = with_alpha(kBlue3, 0.6f);
            row.hover_style(hover);
        }
        row.on_click([&ui, i] {
            ui.state().set_int("dr_sheet", i);
            ui.state().set_string("dr_last", std::string("Opened sheet ") + kSheets[i].number);
        });
        side.child(row);
    }
    side.child(ui::rule(kRule));
    side.child(mono("DRAWING INFORMATION", 9.5f, kMuted, FontWeight::Medium));
    auto info_row = [&](const char* k, const char* v) {
        Element r = div().flex().items_center().w(pct(100.0f)).py(4.0f);
        r.child(ui::label(k, 10.5f, kMuted));
        r.child(spacer());
        r.child(mono(v, 10.0f, kInk2));
        return r;
    };
    side.child(info_row("Projection", "perspective"));
    side.child(info_row("Viewport", "640 x 384"));
    side.child(info_row("Scale", "1 : 50"));
    side.child(info_row("Units", "millimetres"));
    side.child(ui::rule(kRule));

    Element cgrid = div().flex().items_center().gap(9.0f).w(pct(100.0f));
    checkbox::CheckboxProps gc;
    gc.checked = show_grid;
    gc.size = 15.0f;
    gc.radius = 0.0f;
    gc.background = show_grid ? "#FF7A4A" : "#0B273C";
    gc.border_color = "#9CBBCE";
    gc.check_color = "#26120A";
    gc.on_change = [&ui](bool v) { ui.state().set_bool("dr_grid", v); };
    cgrid.child(checkbox::build(gc, ui));
    cgrid.child(ui::label("Drawing grid", 11.5f, kInk2));
    side.child(cgrid);

    Element cdims = div().flex().items_center().gap(9.0f).w(pct(100.0f));
    checkbox::CheckboxProps dc;
    dc.checked = show_dims;
    dc.size = 15.0f;
    dc.radius = 0.0f;
    dc.background = show_dims ? "#FF7A4A" : "#0B273C";
    dc.border_color = "#9CBBCE";
    dc.check_color = "#26120A";
    dc.on_change = [&ui](bool v) { ui.state().set_bool("dr_dims", v); };
    cdims.child(checkbox::build(dc, ui));
    cdims.child(ui::label("Dimension strings", 11.5f, kInk2));
    side.child(cdims);

    side.child(spacer());
    side.child(ui::rule(kRule));
    side.child(ui::label("Space pauses the scene. Right-click the sheet for actions.", 10.0f, kMuted,
                         FontWeight::Regular, 1.45f));
    body.child(side);

    // ── Drawing sheet with live viewport ────────────────────────────────────
    Element center = div().flex_col().items_center().justify_center().gap(10.0f)
                         .grow(1.0f).basis(px(0.0f)).min_w(px(0.0f)).h(pct(100.0f)).p(16.0f);
    Element sheet_host = div().w(px(kSheetW)).h(px(kSheetH)).shrink(0.0f);
    Element sheet_bg = div().w(px(kSheetW)).h(px(kSheetH)).absolute().left(0.0f).top(0.0f)
                           .clip();
    canvas::CanvasProps cp;
    cp.width = kSheetW;
    cp.height = kSheetH;
    cp.radius = 0.0f;
    cp.canvas = sheet_canvas().canvas;
    sheet_bg.child(canvas::build(cp));
    sheet_host.child(sheet_bg);

    Element scene_wrap = div().w(px(kSceneW)).h(px(kSceneH)).absolute()
                             .left(kSceneX).top(kSceneY).clip()
                             .cursor(Cursor::Crosshair);
    scene3d::Scene3DProps sp;
    sp.preset = scene;
    sp.width = kSceneW;
    sp.height = kSceneH;
    sp.radius = 0.0f;
    sp.paused = paused;
    sp.time_offset = time_offset;
    sp.resolution_scale = res;
    scene_wrap.child(scene3d::build(sp));
    scene_wrap.on_right_click([&ui](float, float) {
        const PointerPosition pos = ui.pointer_position();
        ui.state().set_float("dr_ctx_x", std::clamp(pos.x, 8.0f, std::max(8.0f, ui.width() - 220.0f)));
        ui.state().set_float("dr_ctx_y", std::clamp(pos.y, 8.0f, std::max(8.0f, ui.height() - 160.0f)));
        ui.state().set_bool("dr_ctx_open", true);
    });
    sheet_host.child(scene_wrap);
    center.child(sheet_host);
    body.child(center);

    // ── Inspector ───────────────────────────────────────────────────────────
    Element insp = div().flex_col().gap(12.0f).w(px(304.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(16.0f).bg(kBlue2).border(0.0f, kRule)
                       .scroll_enabled(true).scroll_key("dr_inspector");
    Element ih = div().flex().items_center().w(pct(100.0f));
    ih.child(display("Properties", 18.0f, kInk, FontWeight::SemiBold));
    ih.child(spacer());
    ih.child(mono(paused ? "PAUSED" : "RUNNING", 9.5f, paused ? kSignal : kMuted, FontWeight::Medium));
    insp.child(ih);
    insp.child(ui::rule(kRule));

    insp.child(mono("SCENE PRESET", 9.5f, kMuted, FontWeight::Medium));
    select::SelectProps scene_sel;
    scene_sel.name = "dr_scene_sel";
    scene_sel.value = scene;
    scene_sel.width = 272.0f;
    scene_sel.height = 34.0f;
    scene_sel.text_size = 12.0f;
    scene_sel.radius = 0.0f;
    scene_sel.background = "#092033";
    scene_sel.border_color = "#5583A0";
    scene_sel.text_color = "#EDF6FC";
    scene_sel.chevron_color = "fg_muted";
    scene_sel.menu.width = 272.0f;
    scene_sel.menu.radius = 0.0f;
    scene_sel.menu.background = "#0B273C";
    scene_sel.menu.border_color = "#5583A0";
    scene_sel.menu.item_height = 29.0f;
    scene_sel.menu.item_radius = 0.0f;
    scene_sel.menu.item_text_size = 12.0f;
    scene_sel.menu.item_hover_background = "#123B56";
    scene_sel.on_change = [&ui](std::string v) {
        ui.state().set_string("dr_scene", v);
        ui.state().set_string("dr_last", "Preset " + v);
    };
    for (const char* p : kPresets) {
        menu::MenuItem it;
        it.label = p;
        it.value = p;
        scene_sel.menu.items.push_back(it);
    }
    insp.child(select::build(ui, scene_sel));

    Element th = div().flex().items_center().w(pct(100.0f));
    th.child(mono("TIME OFFSET", 9.5f, kMuted, FontWeight::Medium));
    th.child(spacer());
    char tbuf[24];
    std::snprintf(tbuf, sizeof(tbuf), "%05.2f s", time_offset);
    th.child(mono(tbuf, 10.0f, kInk));
    insp.child(th);
    slider::SliderProps ts;
    ts.value = time_offset;
    ts.min = 0.0f;
    ts.max = 30.0f;
    ts.step = 0.25f;
    ts.width = 272.0f;
    ts.on_change = [&ui](float v) { ui.state().set_float("dr_time", v); };
    insp.child(slider::build(ts, ui));

    Element rh = div().flex().items_center().w(pct(100.0f));
    rh.child(mono("RESOLUTION SCALE", 9.5f, kMuted, FontWeight::Medium));
    rh.child(spacer());
    char rbuf[16];
    std::snprintf(rbuf, sizeof(rbuf), "%.2fx", res);
    rh.child(mono(rbuf, 10.0f, kInk));
    insp.child(rh);
    slider::SliderProps rs;
    rs.value = res;
    rs.min = 0.5f;
    rs.max = 1.5f;
    rs.step = 0.05f;
    rs.width = 272.0f;
    rs.on_change = [&ui](float v) { ui.state().set_float("dr_res", v); };
    insp.child(slider::build(rs, ui));

    Element pause_row = div().flex().items_center().justify_between().w(pct(100.0f));
    Element pause_left = div().flex().items_center().gap(9.0f);
    toggle::SwitchProps ps;
    ps.checked = paused;
    ps.track_color = "#092033";
    ps.track_on_color = "#FF7A4A";
    ps.border_width = 1.0f;
    ps.border_color = "#5583A0";
    ps.thumb_color = "#EDF6FC";
    ps.thumb_on_color = "#2A0E05";
    ps.on_change = [&ui](bool v) {
        ui.state().set_bool("dr_paused", v);
        ui.state().set_string("dr_last", v ? "Simulation paused" : "Simulation running");
    };
    pause_left.child(toggle::build(ps, ui));
    pause_left.child(ui::label("Pause simulation", 11.5f, kInk2));
    pause_row.child(pause_left);
    insp.child(pause_row);

    Element reset_row = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    reset_row.child(outline_btn(ui, "Reset time", [&ui] {
        ui.state().set_float("dr_time", 0.0f);
        ui.state().set_string("dr_last", "Time reset");
    }));
    reset_row.child(outline_btn(ui, "Copy spec", [&ui, scene] {
        ui.set_clipboard_text("Draft / " + scene + " / 640 x 384 / 1:50");
        ui.state().set_string("dr_last", "Copied sheet specification");
    }));
    insp.child(reset_row);
    insp.child(ui::rule(kRule));

    insp.child(mono("OBJECTS ON SHEET", 9.5f, kMuted, FontWeight::Medium));
    const bool cube_scene = scene == "demo_cube";
    const char* cube_objects[3] = {"Ground plane", "Pavilion cube", "Marker sphere"};
    const char* custom_objects[2] = {"Ground plane", "Fragment sphere"};
    const int object_total = cube_scene ? 3 : 2;
    for (int i = 0; i < object_total; ++i) {
        Element row = div().flex().items_center().gap(10.0f).w(pct(100.0f)).py(4.0f);
        row.child(mono("0" + std::to_string(i + 1), 9.5f, kSignal, FontWeight::Medium));
        row.child(ui::label(cube_scene ? cube_objects[i] : custom_objects[i], 11.5f, kInk2));
        insp.child(row);
    }
    insp.child(ui::rule(kRule));
    insp.child(ui::label(cube_scene
                             ? "Scene 0.1: perspective camera, two lights, analytic shadows off."
                             : "Scene 0.2: custom fragment material on sphere and plane.",
                         10.0f, kMuted, FontWeight::Regular, 1.45f));
    body.child(insp);
    root.child(body);

    root.child(ui::rule(kRule));
    Element status = div().flex().items_center().gap(10.0f).h(px(26.0f)).px(16.0f)
                         .w(pct(100.0f)).bg(kBlue2);
    char foot_sheet[16];
    std::snprintf(foot_sheet, sizeof(foot_sheet), "SHEET %02d", sheet_idx + 1);
    status.child(mono(foot_sheet, 9.5f, kSignal, FontWeight::Medium));
    status.child(mono("640 x 384", 9.5f, kMuted));
    status.child(spacer());
    status.child(mono(scene, 9.5f, kMuted));
    status.child(mono("t + " + std::string(tbuf), 9.5f, kMuted));
    root.child(status);

    if (ui.state().get_bool("dr_ctx_open", false)) root.child(build_view_menu(ui));
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Draft";
    options.width = 1400;
    options.height = 880;
    options.size_limits.min_width = 1140;
    options.size_limits.min_height = 700;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/opentype/urw-base35/URWGothic-Book.otf",
        "/usr/share/fonts/opentype/urw-base35/URWGothic-Demi.otf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Bold.ttf",
    }, "Inter");
    return App::run(bamboo_app_window(), theme(), view);
}