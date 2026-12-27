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

// Safelight — a darkroom contact sheet and grading desk.
// Warm print-black ground, fibre ink, condensed uppercase plate headings, mono
// metadata, and one amber safelight. Real filter chains grade the selected
// negative; a Canvas2D tone curve reflects exposure and contrast.

#include "ui_kit.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/checkbox/CheckboxApi.hpp>
#include <bamboo/components/effects/EffectsApi.hpp>
#include <bamboo/components/imagecontainer/ImageContainerApi.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>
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

const char* kNoteOpen = "sf_note_open";

const Color kGround = rgb(0x14110F);
const Color kWell = rgb(0x1B1715);
const Color kSurface = rgb(0x241E1B);
const Color kInk = rgb(0xEFE6D8);
const Color kInk2 = rgb(0xC9B7A2);
const Color kMuted = rgb(0x988C7F);
const Color kRule = rgb(0x302823);
const Color kRule2 = rgb(0x4A3E36);
const Color kAmber = rgb(0xE0A23C);

struct Plate {
    const char* file;
    const char* title;
    const char* place;
    const char* time;
    const char* lens;
    const char* film;
};

const Plate kPlates[] = {
    {"assets/images/safelight-01.png", "Garden, full frame", "Kyoto, Japan", "07:40", "35 mm", "Ilford HP5"},
    {"assets/images/safelight-02.png", "Grove in morning mist", "Arashiyama", "07:55", "50 mm", "Ilford FP4"},
    {"assets/images/safelight-03.png", "Sun over the ridge", "Takao", "06:20", "85 mm", "Kodak Tri-X"},
    {"assets/images/safelight-04.png", "Water and stone", "Hozugawa", "08:10", "35 mm", "Ilford HP5"},
    {"assets/images/safelight-05.png", "Garden wall", "Sagano", "08:30", "50 mm", "Ilford Delta 100"},
};
constexpr int kPlateCount = int(sizeof(kPlates) / sizeof(kPlates[0]));

const char* kGrades[] = {"Neutral", "Warm", "Selenium"};
const char* kPapers[] = {"Fibre", "Glossy"};

Theme theme() {
    Theme t = Theme::dark();
    t.bg = kGround;
    t.surface = kWell;
    t.surface_alt = kSurface;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kAmber;
    t.primary_fg = rgb(0x1A1207);
    t.danger = rgb(0xD8654A);
    t.success = rgb(0x9EB5D4);
    t.shadow_color = rgba(0x000000, 160);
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
                FontWeight weight = FontWeight::Bold, float lh = 1.0f) {
    return ui::label(std::move(value), size, color, weight, lh, "Nimbus Sans Narrow");
}

Element mono(std::string value, float size, Color color,
             FontWeight weight = FontWeight::Regular, float lh = 1.35f) {
    return ui::label(std::move(value), size, color, weight, lh, "JetBrains Mono");
}

std::string grade_filter(const std::string& grade, float exposure, float contrast) {
    char buf[256];
    const float bright = std::clamp(1.0f + exposure * 0.55f, 0.55f, 1.6f);
    const float con = std::clamp(contrast, 0.6f, 1.7f);
    if (grade == "Warm") {
        std::snprintf(buf, sizeof(buf),
                      "grayscale(1) brightness(%.3f) contrast(%.3f) sepia(0.38)", bright, con);
    } else if (grade == "Selenium") {
        std::snprintf(buf, sizeof(buf),
                      "grayscale(1) brightness(%.3f) contrast(%.3f) sepia(0.24) hue-rotate(178deg) saturate(0.75)",
                      bright, con);
    } else {
        std::snprintf(buf, sizeof(buf),
                      "grayscale(1) brightness(%.3f) contrast(%.3f) sepia(0.14)", bright, con);
    }
    return buf;
}

FilterList filter_for(const std::string& grade, float exposure, float contrast) {
    if (auto parsed = parse_filter_list(grade_filter(grade, exposure, contrast))) return *parsed;
    FilterList empty;
    empty.count = 0;
    return empty;
}

Element outline_btn(Ui& ui, std::string value, std::function<void()> action,
                    float height = 36.0f) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", height).set("padding_x", 16.0).set("radius", 0.0)
        .set("size", 13.0).set("weight", "semibold").set("border", true)
        .set("border_width", 1.0).set("border_color", "#EFE6D8")
        .set("background", "transparent").set("text_color", "#EFE6D8")
        .set("hover_background", "#EFE6D8").set("hover_text_color", "#1B1715");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Element amber_btn(Ui& ui, std::string value, std::function<void()> action,
                  float height = 38.0f) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", height).set("padding_x", 18.0).set("radius", 0.0)
        .set("size", 13.5).set("weight", "bold").set("border", false)
        .set("background", "#E0A23C").set("text_color", "#1A1207");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

struct CurveState {
    std::shared_ptr<canvas::Canvas2D> canvas;
    float exposure = 0.0f;
    float contrast = 1.0f;
    int plate = -1;
};

CurveState& curve_state() {
    static CurveState c;
    return c;
}

void draw_curve(canvas::Canvas2D& g, float exposure, float contrast) {
    const float W = 236.0f;
    const float H = 112.0f;
    g.clear();
    g.reset_transform();
    g.reset_clip();
    g.set_fill(rgb(0x100D0B));
    g.fill_rect(0.0f, 0.0f, W, H);
    g.set_stroke(rgba(0xEFE6D8, 18));
    g.set_line_width(1.0f);
    for (int i = 1; i < 4; ++i) {
        g.draw_line(W * float(i) / 4.0f, 0.0f, W * float(i) / 4.0f, H);
        g.draw_line(0.0f, H * float(i) / 4.0f, W, H * float(i) / 4.0f);
    }
    g.set_stroke(rgba(0xEFE6D8, 42));
    g.draw_line(0.0f, H, W, 0.0f);
    std::vector<canvas::CanvasPoint> pts;
    for (int i = 0; i <= 40; ++i) {
        const float x = float(i) / 40.0f;
        const float s = std::clamp((x - 0.5f) * contrast + 0.5f + exposure * 0.35f, 0.0f, 1.0f);
        pts.push_back({x * W, H - s * H});
    }
    g.set_stroke(kAmber);
    g.set_line_width(2.0f);
    g.stroke_polygon(pts, false);
    const canvas::CanvasPoint p1 = pts[size_t(10)];
    const canvas::CanvasPoint p2 = pts[size_t(30)];
    g.set_fill(rgb(0x100D0B));
    g.fill_circle(p1.x, p1.y, 4.5f);
    g.fill_circle(p2.x, p2.y, 4.5f);
    g.set_fill(kAmber);
    g.fill_circle(p1.x, p1.y, 3.0f);
    g.fill_circle(p2.x, p2.y, 3.0f);
    g.request_redraw();
}

void ensure_curve(float exposure, float contrast, int plate) {
    CurveState& cs = curve_state();
    if (!cs.canvas) {
        cs.canvas = std::make_shared<canvas::Canvas2D>();
        cs.canvas->set_paint_hz(0.0f);
    }
    if (cs.exposure != exposure || cs.contrast != contrast || cs.plate != plate) {
        cs.exposure = exposure;
        cs.contrast = contrast;
        cs.plate = plate;
        draw_curve(*cs.canvas, exposure, contrast);
    }
}

void register_shortcuts(Ui& ui) {
    static bool registered = false;
    if (registered) return;
    registered = true;
    Ui* host = &ui;
    ui.add_global_key_handler([host](const GlobalKeyEvent& e) -> KeyResult {
        if (!e.pressed()) return {};
        if (e.key == GLFW_KEY_LEFT || e.key == GLFW_KEY_RIGHT) {
            const int step = e.key == GLFW_KEY_RIGHT ? 1 : -1;
            const int cur = host->state().get_int("sf_plate", 0);
            host->state().set_int("sf_plate", (cur + step + kPlateCount) % kPlateCount);
            host->request_repaint();
            return {true, false};
        }
        if (e.key == GLFW_KEY_ESCAPE && overlay::open(*host, kNoteOpen)) {
            overlay::hide(*host, kNoteOpen);
            return {true, false};
        }
        return {};
    });
}

Element build_note_overlay(Ui& ui, int plate_idx, const Plate& p, const std::string& grade,
                           float exposure, float contrast, bool grain, const std::string& paper,
                           int rating) {
    overlay::OverlayProps scrim;
    scrim.state_key = kNoteOpen;
    scrim.opacity = 0.62f;
    scrim.background = "#080706";
    Element modal = overlay::build(scrim);

    Element panel = div().flex_col().gap(12.0f).w(px(470.0f)).p(24.0f)
                        .bg(kWell).border(1.0f, kRule2);
    Element top = div().flex().items_center().w(pct(100.0f));
    top.child(display("PRINT NOTE", 28.0f, kInk));
    top.child(spacer());
    top.child(mono("No. " + std::to_string(plate_idx + 1), 12.0f, kAmber));
    panel.child(top);
    panel.child(ui::rule(kRule2));

    char exp_buf[32];
    std::snprintf(exp_buf, sizeof(exp_buf), "%+.2f", exposure);
    char con_buf[32];
    std::snprintf(con_buf, sizeof(con_buf), "%.2f", contrast);
    const std::string note =
        "## " + std::string(p.title) + "\n\n" +
        "**Plate** " + char('0' + (plate_idx + 1)) + " · **Place** " + p.place + "\n\n" +
        "**Lens** " + p.lens + " · **Film** " + p.film + " · **Time** " + p.time + "\n\n" +
        "**Grade** " + grade + " · **Exposure** " + exp_buf + " · **Contrast** " + con_buf + "\n\n" +
        "**Paper** " + paper + " · **Grain** " + (grain ? "on" : "off") + " · **Rating** " +
        std::to_string(rating) + "/5";
    markdown::ViewProps mp;
    mp.source = note;
    mp.key = "sf_note_md";
    mp.copy_button = false;
    mp.typography.size = 13.0f;
    mp.typography.line_height = 1.55f;
    mp.typography.block_gap = 8.0f;
    mp.typography.text = kInk;
    mp.typography.muted = kMuted;
    mp.typography.link = kAmber;
    mp.typography.border = kRule2;
    Element doc = markdown::view(ui, mp);
    panel.child(doc);

    Element actions = div().flex().items_center().justify_between().w(pct(100.0f));
    std::string plain = std::string(p.title) + " / " + p.place + " / " + p.lens + " / " +
                        p.film + " / " + grade + " / " + paper;
    actions.child(outline_btn(ui, "Copy note", [&ui, plain] { ui.set_clipboard_text(plain); }));
    actions.child(amber_btn(ui, "Close", [&ui] { overlay::hide(ui, kNoteOpen); }));
    panel.child(actions);
    overlay::dismiss_on_outside(panel, ui, kNoteOpen);
    modal.child(panel);
    return modal;
}

Element build_plate_menu(Ui& ui) {
    const int idx = std::clamp(ui.state().get_int("sf_ctx_plate", 0), 0, kPlateCount - 1);
    menu::ContextMenuProps props;
    props.width = 210.0f;
    props.padding = 4.0f;
    props.gap = 2.0f;
    props.radius = 0.0f;
    props.background = "#1B1715";
    props.border_color = "#4A3E36";
    props.item_height = 31.0f;
    props.item_padding = 9.0f;
    props.item_radius = 0.0f;
    props.item_text_size = 12.5f;
    props.item_hover_background = "#2A2320";

    auto add = [&](const char* text_value, std::function<void()> act) {
        menu::MenuItem it;
        it.label = text_value;
        it.value = text_value;
        it.on_select = [&ui, act = std::move(act)] {
            act();
            ui.state().set_bool("sf_ctx_open", false);
            ui.request_repaint();
        };
        props.items.push_back(std::move(it));
    };
    add("Open plate", [&ui, idx] { ui.state().set_int("sf_plate", idx); });
    add("Copy plate number", [&ui, idx] {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%02d", idx + 1);
        ui.set_clipboard_text(buf);
    });
    add("Fund print", [&ui, idx] {
        ui.state().set_bool("sf_fav_" + std::to_string(idx), true);
    });
    Element m = menu::build(props);
    m.absolute().left(ui.state().get_float("sf_ctx_x", 240.0f))
        .top(ui.state().get_float("sf_ctx_y", 200.0f)).index(kOverlayIndex);
    m.on_click_outside([&ui] {
        ui.state().set_bool("sf_ctx_open", false);
        ui.request_repaint();
    });
    return m;
}

Element view(Ui& ui) {
    register_shortcuts(ui);
    const Theme& t = ui.theme();
    const int plate_idx = std::clamp(ui.state().get_int("sf_plate", 0), 0, kPlateCount - 1);
    const Plate& plate = kPlates[plate_idx];
    const std::string grade = ui.state().get_string("sf_grade", "Neutral");
    const float exposure = ui.state().get_float("sf_exposure", 0.0f);
    const float contrast = ui.state().get_float("sf_contrast", 1.05f);
    const bool grain_on = ui.state().get_bool("sf_grain", true);
    const bool frame_numbers = ui.state().get_bool("sf_numbers", true);
    const std::string paper = ui.state().get_string("sf_paper", "Fibre");
    const int rating = std::clamp(ui.state().get_int("sf_rating_" + std::to_string(plate_idx), 0), 0, 5);
    ensure_curve(exposure, contrast, plate_idx);

    Element root = div().flex_col().size_full().bg(kGround).font_family("Nimbus Sans");

    // ── Masthead ────────────────────────────────────────────────────────────
    Element top = div().flex().items_center().gap(14.0f).h(px(56.0f)).px(20.0f)
                      .w(pct(100.0f)).bg(kGround);
    top.child(display("SAFELIGHT", 24.0f, kInk, FontWeight::Bold));
    top.child(div().w(px(1.0f)).h(px(18.0f)).bg(kRule2));
    top.child(mono("Roll 04 / 2026", 10.5f, kMuted));
    top.child(spacer());
    top.child(mono(paper + " paper", 10.5f, kMuted));
    top.child(outline_btn(ui, "Print note", [&ui] { overlay::show(ui, kNoteOpen); }));
    root.child(top);
    root.child(ui::rule(kRule2));

    Element body = div().flex().grow(1.0f).basis(px(0.0f)).w(pct(100.0f)).min_h(px(0.0f));

    // ── Contact sheet ───────────────────────────────────────────────────────
    Element strip = div().flex_col().gap(0.0f).w(px(216.0f)).shrink(0.0f).h(pct(100.0f))
                        .p(16.0f).bg(kWell).border(0.0f, kRule);
    strip.child(display("CONTACT SHEET", 17.0f, kInk, FontWeight::Bold));
    Element sheet_meta = div().flex().items_center().w(pct(100.0f));
    sheet_meta.child(mono("5 plates", 10.0f, kMuted));
    sheet_meta.child(spacer());
    sheet_meta.child(mono("35 mm", 10.0f, kMuted));
    strip.child(sheet_meta);
    strip.child(div().h(px(10.0f)));
    strip.child(ui::rule(kRule));
    Element plates_col = div().flex_col().gap(0.0f).grow(1.0f).basis(px(0.0f))
                             .min_h(px(0.0f)).scroll_enabled(true).scroll_key("sf_plates");
    for (int i = 0; i < kPlateCount; ++i) {
        const Plate& p = kPlates[i];
        const bool selected = i == plate_idx;
        Element row = div().flex_col().gap(6.0f).w(pct(100.0f)).p(10.0f)
                          .bg(selected ? kSurface : colors::transparent).cursor(Cursor::Hand);
        Element img = ui.components().create(
            "imagecontainer", ui,
            Props{}.set("src", p.file).set("width", 176.0).set("height", 112.0)
                .set("fit", "cover").set("radius", 0.0).set("background", "#0D0B0A"));
        const std::string thumb_filter = grade == "Warm" ? "grayscale(1) contrast(1.08) sepia(0.3)"
                                         : grade == "Selenium" ? "grayscale(1) contrast(1.08) sepia(0.2) hue-rotate(178deg) saturate(0.75)"
                                                               : "grayscale(1) contrast(1.08)";
        if (auto fl = parse_filter_list(thumb_filter)) img.style().filter = *fl;
        img.opacity(selected ? 1.0f : 0.74f);
        row.child(img);
        Element meta = div().flex().items_center().gap(8.0f).w(pct(100.0f));
        meta.child(mono(std::string("0") + char('1' + i), 10.5f, selected ? kAmber : kMuted,
                        FontWeight::Medium));
        meta.child(ui::label(p.title, 11.5f, selected ? kInk : kMuted, FontWeight::Regular, 1.3f));
        meta.child(spacer());
        if (ui.state().get_bool("sf_fav_" + std::to_string(i), false)) {
            meta.child(ui::icon_el(pi::star, 11.0f, "primary"));
        }
        row.child(meta);
        if (!selected) {
            Style hover = row.style();
            hover.bg = with_alpha(kSurface, 0.55f);
            row.hover_style(hover);
        }
        row.on_click([&ui, i] { ui.state().set_int("sf_plate", i); });
        row.on_right_click([&ui, i](float, float) {
            const PointerPosition pos = ui.pointer_position();
            ui.state().set_int("sf_ctx_plate", i);
            ui.state().set_float("sf_ctx_x", std::clamp(pos.x, 8.0f, std::max(8.0f, ui.width() - 230.0f)));
            ui.state().set_float("sf_ctx_y", std::clamp(pos.y, 8.0f, std::max(8.0f, ui.height() - 170.0f)));
            ui.state().set_bool("sf_ctx_open", true);
        });
        plates_col.child(row);
    }
    strip.child(plates_col);
    body.child(strip);

    // ── Viewer ──────────────────────────────────────────────────────────────
    Element stage = div().flex_col().gap(12.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                        .h(pct(100.0f)).p(22.0f).bg(kGround);
    Element viewer_wrap = div().grow(1.0f).basis(px(0.0f)).min_h(px(0.0f)).w(pct(100.0f))
                              .flex().items_center().justify_center();
    const float view_w = std::min(760.0f, std::max(420.0f, ui.width() - 216.0f - 292.0f - 56.0f));
    const float view_h = std::min(486.0f, std::max(300.0f, ui.height() - 56.0f - 150.0f));
    Element photo = ui.components().create(
        "imagecontainer", ui,
        Props{}.set("src", plate.file).set("width", double(view_w)).set("height", double(view_h))
            .set("fit", "cover").set("radius", 0.0).set("background", "#0C0A09"));
    photo.style().filter = filter_for(grade, exposure, contrast);
    if (grain_on) {
        Grain g;
        g.intensity = paper == "Glossy" ? 0.035f : 0.085f;
        g.scale = paper == "Glossy" ? 1.0f : 1.35f;
        g.dither = 0.0f;
        effects::grain(photo, g);
    }
    photo.border(1.0f, kRule);
    Element photo_holder = div().flex().items_center().justify_center().w(px(view_w)).h(px(view_h));
    photo_holder.child(photo);
    if (frame_numbers) {
      Element frame_tag = div().absolute().left(12.0f).top(10.0f).px(7.0f).py(3.0f)
                              .bg(rgba(0x0B0908, 160));
      frame_tag.child(mono("FRAME " + std::string(plate_idx < 9 ? "0" : "") +
                               std::to_string(plate_idx + 1),
                           10.0f, kAmber, FontWeight::Medium));
      photo_holder.child(frame_tag);
    }
    viewer_wrap.child(photo_holder);
    stage.child(viewer_wrap);

    Element caption = div().flex().items_center().gap(10.0f).w(pct(100.0f));
    caption.child(mono("Plate " + std::string(plate_idx < 9 ? "0" : "") + std::to_string(plate_idx + 1),
                       11.0f, kAmber, FontWeight::Medium));
    caption.child(ui::label(plate.title, 13.0f, kInk, FontWeight::Medium));
    caption.child(ui::label(plate.place, 12.0f, kMuted));
    caption.child(spacer());
    caption.child(mono(std::string(plate.time) + " / " + plate.lens + " / " + plate.film, 10.0f, kMuted));
    stage.child(caption);

    Element transport = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    Element prev = ui::icon_btn(ui, pi::arrow_left, "Previous plate  (Left arrow)",
                                [&ui, plate_idx] {
                                    ui.state().set_int("sf_plate", (plate_idx + kPlateCount - 1) % kPlateCount);
                                },
                                kInk, kSurface, 34.0f, 0.0f, 15.0f);
    Element next = ui::icon_btn(ui, pi::arrow_right, "Next plate  (Right arrow)",
                                [&ui, plate_idx] {
                                    ui.state().set_int("sf_plate", (plate_idx + 1) % kPlateCount);
                                },
                                kInk, kSurface, 34.0f, 0.0f, 15.0f);
    prev.border(1.0f, kRule2);
    next.border(1.0f, kRule2);
    transport.child(prev);
    transport.child(next);
    transport.child(div().w(px(8.0f)));
    const bool fav = ui.state().get_bool("sf_fav_" + std::to_string(plate_idx), false);
    transport.child(outline_btn(ui, fav ? "Funded print" : "Fund print", [&ui, plate_idx, fav] {
        ui.state().set_bool("sf_fav_" + std::to_string(plate_idx), !fav);
    }));
    transport.child(spacer());
    Element stars = div().flex().items_center().gap(2.0f);
    for (int s = 1; s <= 5; ++s) {
        Element star = ui::icon_btn(ui, pi::star, "Rate " + std::to_string(s) + " of 5",
                                    [&ui, plate_idx, s] {
                                        const int cur = ui.state().get_int("sf_rating_" + std::to_string(plate_idx), 0);
                                        ui.state().set_int("sf_rating_" + std::to_string(plate_idx), cur == s ? 0 : s);
                                    },
                                    s <= rating ? kAmber : kMuted, kSurface, 26.0f, 0.0f, 14.0f);
        stars.child(star);
    }
    transport.child(stars);
    stage.child(transport);
    body.child(stage);

    // ── Inspector ───────────────────────────────────────────────────────────
    Element side = div().flex_col().gap(12.0f).w(px(292.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(18.0f).bg(kWell).border(0.0f, kRule);
    Element side_top = div().flex().items_center().w(pct(100.0f));
    side_top.child(display("PLATE " + std::string(plate_idx < 9 ? "0" : "") + std::to_string(plate_idx + 1),
                           22.0f, kInk, FontWeight::Bold));
    side_top.child(spacer());
    side_top.child(mono(paper, 10.0f, kMuted));
    side.child(side_top);
    side.child(ui::rule(kRule));

    // Grade select.
    side.child(mono("GRADE", 10.0f, kMuted, FontWeight::Medium));
    select::SelectProps grade_sel;
    grade_sel.name = "sf_grade_sel";
    grade_sel.value = grade;
    grade_sel.width = 256.0f;
    grade_sel.height = 34.0f;
    grade_sel.text_size = 12.0f;
    grade_sel.radius = 0.0f;
    grade_sel.background = "#241E1B";
    grade_sel.border_color = "#4A3E36";
    grade_sel.chevron_color = "fg_muted";
    grade_sel.menu.width = 256.0f;
    grade_sel.menu.radius = 0.0f;
    grade_sel.menu.background = "#1B1715";
    grade_sel.menu.border_color = "#4A3E36";
    grade_sel.menu.item_height = 29.0f;
    grade_sel.menu.item_radius = 0.0f;
    grade_sel.menu.item_text_size = 12.0f;
    grade_sel.menu.item_hover_background = "#2A2320";
    grade_sel.on_change = [&ui](std::string v) { ui.state().set_string("sf_grade", v); };
    for (const char* g : kGrades) {
        menu::MenuItem it;
        it.label = g;
        it.value = g;
        grade_sel.menu.items.push_back(it);
    }
    side.child(select::build(ui, grade_sel));

    // Exposure slider.
    Element exp_head = div().flex().items_center().w(pct(100.0f));
    exp_head.child(mono("EXPOSURE", 10.0f, kMuted, FontWeight::Medium));
    exp_head.child(spacer());
    char ebuf[16];
    std::snprintf(ebuf, sizeof(ebuf), "%+.2f", exposure);
    exp_head.child(mono(ebuf, 10.5f, kInk));
    side.child(exp_head);
    slider::SliderProps exp_s;
    exp_s.value = exposure;
    exp_s.min = -0.5f;
    exp_s.max = 0.5f;
    exp_s.step = 0.05f;
    exp_s.width = 256.0f;
    exp_s.on_change = [&ui](float v) { ui.state().set_float("sf_exposure", v); };
    side.child(slider::build(exp_s, ui));

    // Contrast slider.
    Element con_head = div().flex().items_center().w(pct(100.0f));
    con_head.child(mono("CONTRAST", 10.0f, kMuted, FontWeight::Medium));
    con_head.child(spacer());
    char cbuf[16];
    std::snprintf(cbuf, sizeof(cbuf), "%.2f", contrast);
    con_head.child(mono(cbuf, 10.5f, kInk));
    side.child(con_head);
    slider::SliderProps con_s;
    con_s.value = contrast;
    con_s.min = 0.70f;
    con_s.max = 1.50f;
    con_s.step = 0.01f;
    con_s.width = 256.0f;
    con_s.on_change = [&ui](float v) { ui.state().set_float("sf_contrast", v); };
    side.child(slider::build(con_s, ui));

    // Tone curve.
    Element curve_head = div().flex().items_center().w(pct(100.0f));
    curve_head.child(mono("TONE CURVE", 10.0f, kMuted, FontWeight::Medium));
    curve_head.child(spacer());
    curve_head.child(mono("luma", 10.0f, kMuted));
    side.child(curve_head);
    Element curve_host = div().w(px(256.0f)).h(px(118.0f)).border(1.0f, kRule).clip();
    canvas::CanvasProps cp;
    cp.width = 254.0f;
    cp.height = 116.0f;
    cp.radius = 0.0f;
    cp.canvas = curve_state().canvas;
    Element curve_el = canvas::build(cp);
    curve_host.child(curve_el);
    side.child(curve_host);

    side.child(ui::rule(kRule));

    // Paper select.
    Element paper_head = div().flex().items_center().w(pct(100.0f));
    paper_head.child(mono("PAPER", 10.0f, kMuted, FontWeight::Medium));
    side.child(paper_head);
    select::SelectProps paper_sel;
    paper_sel.name = "sf_paper_sel";
    paper_sel.value = paper;
    paper_sel.width = 256.0f;
    paper_sel.height = 34.0f;
    paper_sel.text_size = 12.0f;
    paper_sel.radius = 0.0f;
    paper_sel.background = "#241E1B";
    paper_sel.border_color = "#4A3E36";
    paper_sel.chevron_color = "fg_muted";
    paper_sel.menu.width = 256.0f;
    paper_sel.menu.radius = 0.0f;
    paper_sel.menu.background = "#1B1715";
    paper_sel.menu.border_color = "#4A3E36";
    paper_sel.menu.item_height = 29.0f;
    paper_sel.menu.item_radius = 0.0f;
    paper_sel.menu.item_text_size = 12.0f;
    paper_sel.menu.item_hover_background = "#2A2320";
    paper_sel.on_change = [&ui](std::string v) { ui.state().set_string("sf_paper", v); };
    for (const char* p : kPapers) {
        menu::MenuItem it;
        it.label = p;
        it.value = p;
        paper_sel.menu.items.push_back(it);
    }
    side.child(select::build(ui, paper_sel));

    // Grain switch.
    Element grain_row = div().flex().items_center().w(pct(100.0f)).pt(2.0f);
    Element grain_left = div().flex().items_center().gap(10.0f);
    toggle::SwitchProps gs;
    gs.checked = grain_on;
    gs.on_change = [&ui](bool v) { ui.state().set_bool("sf_grain", v); };
    grain_left.child(toggle::build(gs, ui));
    grain_left.child(ui::label("Film grain", 12.0f, kInk));
    grain_row.child(grain_left);
    grain_row.child(spacer());
    grain_row.child(mono(paper == "Glossy" ? "fine" : "fibre", 10.0f, kMuted));
    side.child(grain_row);

    // Frame numbers checkbox.
    Element num_row = div().flex().items_center().gap(10.0f).w(pct(100.0f));
    checkbox::CheckboxProps nc;
    nc.checked = frame_numbers;
    nc.size = 16.0f;
    nc.radius = 0.0f;
    nc.background = frame_numbers ? "#E0A23C" : "#241E1B";
    nc.border_color = "#4A3E36";
    nc.check_color = "#1A1207";
    nc.on_change = [&ui](bool v) { ui.state().set_bool("sf_numbers", v); };
    num_row.child(checkbox::build(nc, ui));
    num_row.child(ui::label("Frame numbers on sheet", 12.0f, kMuted));
    side.child(num_row);

    side.child(spacer());
    side.child(ui::rule(kRule));
    Element foot = div().flex().items_center().w(pct(100.0f));
    foot.child(mono("Scan 2400 ppi", 10.0f, kMuted));
    foot.child(spacer());
    foot.child(amber_btn(ui, "Print note", [&ui] { overlay::show(ui, kNoteOpen); }, 34.0f));
    side.child(foot);
    body.child(side);
    root.child(body);

    if (ui.state().get_bool("sf_ctx_open", false)) root.child(build_plate_menu(ui));
    if (overlay::open(ui, kNoteOpen)) {
        root.child(build_note_overlay(ui, plate_idx, plate, grade, exposure, contrast,
                                      grain_on, paper, rating));
    }
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Safelight";
    options.width = 1360;
    options.height = 860;
    options.size_limits.min_width = 1040;
    options.size_limits.min_height = 640;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/opentype/urw-base35/NimbusSansNarrow-Regular.otf",
        "/usr/share/fonts/opentype/urw-base35/NimbusSansNarrow-Bold.otf",
        "/usr/share/fonts/opentype/urw-base35/NimbusSansNarrow-Oblique.otf",
        "/usr/share/fonts/opentype/urw-base35/NimbusSans-Regular.otf",
        "/usr/share/fonts/opentype/urw-base35/NimbusSans-Bold.otf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Bold.ttf",
    }, "Nimbus Sans");
    return App::run(bamboo_app_window(), theme(), view);
}