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

// tempo — a small, quiet music room.
// Lavender paper, one violet pigment, lowercase geometric titles, a live
// waveform and generated record sleeve. Playback is simulated with host timers;
// the queue reorders by drag and drop.

#include "ui_kit.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/dragdrop/DragDropApi.hpp>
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

const Color kPaper = rgb(0xEFEAF8);
const Color kPaper2 = rgb(0xE5DDF4);
const Color kPaper3 = rgb(0xDDD2F1);
const Color kCard = rgb(0xF8F5FE);
const Color kInk = rgb(0x1D1630);
const Color kMuted = rgb(0x6B5E86);
const Color kRule = rgb(0xCFC2E6);
const Color kRule2 = rgb(0xB6A4D9);
const Color kViolet = rgb(0x5B34D8);
const Color kVioletDeep = rgb(0x4724B8);
const Color kVioletSoft = rgb(0xC9B9F0);

struct Track {
    int id;
    const char* title;
    const char* artist;
    const char* album;
    float duration;
};

const Track kTracks[] = {
    {1, "slow light", "mira vale", "soft focus", 214.0f},
    {2, "paper moon", "lumen arc", "soft focus", 188.0f},
    {3, "after rain", "niko satin", "blue room", 242.0f},
    {4, "violet hour", "mira vale", "soft focus", 201.0f},
    {5, "still life", "juno field", "interiors", 176.0f},
    {6, "low tide", "niko satin", "blue room", 226.0f},
};
constexpr int kTrackCount = int(sizeof(kTracks) / sizeof(kTracks[0]));

std::vector<int>& order() {
    static std::vector<int> ids = [] {
        std::vector<int> v;
        for (int i = 0; i < kTrackCount; ++i) v.push_back(kTracks[i].id);
        return v;
    }();
    return ids;
}

const Track& track_by_id(int id) {
    for (const Track& t : kTracks) {
        if (t.id == id) return t;
    }
    return kTracks[0];
}

int next_track_id(int id, int dir) {
    auto& o = order();
    for (int i = 0; i < int(o.size()); ++i) {
        if (o[size_t(i)] == id) {
            const int n = (i + dir + int(o.size())) % int(o.size());
            return o[size_t(n)];
        }
    }
    return id;
}

std::string fmt_time(float seconds) {
    int s = std::max(0, int(seconds));
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d:%02d", s / 60, s % 60);
    return buf;
}

Theme theme() {
    Theme t = Theme::light();
    t.bg = kPaper;
    t.surface = kPaper2;
    t.surface_alt = kCard;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kViolet;
    t.primary_fg = rgb(0xFFFFFF);
    t.danger = rgb(0xC2518B);
    t.success = kViolet;
    t.shadow_color = rgba(0x2B1E58, 36);
    t.radius_xs = 4.0f;
    t.radius_sm = 8.0f;
    t.radius_md = 16.0f;
    t.radius_lg = 20.0f;
    t.radius_xl = 28.0f;
    t.radius_panel = 16.0f;
    t.radius_input = 999.0f;
    t.font_size = 15.0f;
    return t;
}

Element display(std::string value, float size, Color color,
                FontWeight weight = FontWeight::Regular, float lh = 1.05f) {
    return ui::label(std::move(value), size, color, weight, lh, "URW Gothic");
}

Element mono(std::string value, float size, Color color,
             FontWeight weight = FontWeight::Regular, float lh = 1.3f) {
    return ui::label(std::move(value), size, color, weight, lh, "JetBrains Mono");
}

struct PlayerGlobals {
    int track = 1;
    float time = 0.0f;
    bool playing = false;
    float volume = 68.0f;
};

PlayerGlobals& globals() {
    static PlayerGlobals g;
    return g;
}

struct ArtCanvas {
    std::shared_ptr<canvas::Canvas2D> wave;
    std::shared_ptr<canvas::Canvas2D> art;
    int art_track = -1;
};

ArtCanvas& canvases() {
    static ArtCanvas c;
    return c;
}

void draw_art(canvas::Canvas2D& g, int track_id) {
    const float S = 336.0f;
    g.clear();
    g.reset_transform();
    g.reset_clip();
    g.set_fill(rgb(0xDCD0F2));
    g.fill_round_rect(0.0f, 0.0f, S, S, 24.0f);
    // Quiet op-art rings, different rhythm per record.
    const int seed = track_id * 7;
    for (int i = 0; i < 9; ++i) {
        const float r = 128.0f - float(i) * 13.0f;
        const bool accent = ((i + seed) % 3) == 0;
        g.set_fill(accent ? kViolet : (i % 2 == 0 ? rgb(0xEDE6F9) : rgb(0xC5B4EC)));
        g.fill_circle(S * 0.5f + std::sin(float(seed)) * 10.0f,
                      S * 0.5f + std::cos(float(seed)) * 8.0f, r);
    }
    // Offset ink block gives each sleeve its own composition.
    if (track_id % 2 == 0) {
        g.set_fill(kInk);
        g.fill_round_rect(30.0f, 30.0f, 92.0f, 92.0f, 18.0f);
        g.set_fill(rgb(0xEDE6F9));
        g.fill_circle(76.0f, 76.0f, 22.0f);
    } else {
        g.set_fill(kViolet);
        g.fill_round_rect(S - 122.0f, S - 122.0f, 92.0f, 92.0f, 22.0f);
        g.set_fill(kInk);
        g.fill_circle(S - 76.0f, S - 76.0f, 18.0f);
    }
    g.set_font_family("URW Gothic");
    g.set_font(24.0f, true);
    g.set_text_align(canvas::CanvasTextAlign::Left);
    g.set_fill(kInk);
    const char* title = track_by_id(track_id).title;
    g.fill_text(title, 26.0f, S - 26.0f);
    g.set_font(10.0f, false);
    g.set_fill(rgb(0x574A73));
    g.fill_text("tempo records", 27.0f, 26.0f);
    g.request_redraw();
}

std::shared_ptr<canvas::Canvas2D> make_wave() {
    auto c = std::make_shared<canvas::Canvas2D>();
    c->set_paint_hz(30.0f);
    c->set_animation_callback([](canvas::Canvas2D& g, double) {
        PlayerGlobals& gl = globals();
        const float W = 520.0f;
        const float H = 108.0f;
        g.clear();
        g.reset_transform();
        g.reset_clip();
        const Track& tr = track_by_id(gl.track);
        const float progress = std::clamp(gl.time / std::max(1.0f, tr.duration), 0.0f, 1.0f);
        const int bars = 76;
        const float step = W / float(bars);
        const float bar_w = step * 0.46f;
        const float mid = H * 0.5f;
        for (int i = 0; i < bars; ++i) {
            const float x = float(i) * step;
            const float phase = float(i) * 0.37f + float(tr.id) * 1.7f;
            float amp = 0.22f + 0.35f * std::sin(phase * 2.1f) * std::sin(phase * 0.7f) +
                        0.24f * std::sin(phase * 3.7f + 1.2f);
            amp = std::clamp(std::fabs(amp), 0.10f, 0.92f);
            if (gl.playing && float(i) / float(bars) < 0.25f) {
                amp *= 0.86f + 0.14f * std::sin(gl.time * 5.0f + float(i));
            }
            const float h = H * 0.44f * amp;
            const bool played = float(i) / float(bars) <= progress;
            g.set_fill(played ? kViolet : kVioletSoft);
            g.fill_round_rect(x, mid - h, bar_w, h * 2.0f, bar_w * 0.5f);
        }
        // Playhead handle.
        const float px = W * progress;
        g.set_fill(kInk);
        g.fill_round_rect(px - 1.5f, 0.0f, 3.0f, H, 1.5f);
        g.set_fill(kInk);
        g.fill_circle(px, mid, 6.0f);
        g.set_fill(rgb(0xF8F5FE));
        g.fill_circle(px, mid, 2.4f);
        g.request_redraw();
    });
    return c;
}

void arm_tick(Ui& ui);

void select_track(Ui& ui, int id, bool play) {
    ui.state().set_int("tp_track", id);
    ui.state().set_float("tp_time", 0.0f);
    if (play) ui.state().set_bool("tp_playing", true);
    ui.state().set_string("tp_last", "Loaded " + std::string(track_by_id(id).title));
    ui.request_repaint();
}

void register_tick(Ui& ui) {
    static bool armed = false;
    static uint64_t gen = 0;
    if (!ui.state().get_bool("tp_playing", false)) {
        armed = false;
        return;
    }
    if (armed) return;
    armed = true;
    const uint64_t g = ++gen;
    ui.schedule_after(0.25f, [&ui, g]() {
        armed = false;
        if (g != gen) return;
        if (!ui.state().get_bool("tp_playing", false)) return;
        const int id = ui.state().get_int("tp_track", 1);
        const Track& tr = track_by_id(id);
        float t = ui.state().get_float("tp_time", 0.0f) + 0.25f;
        if (t >= tr.duration) {
            if (ui.state().get_bool("tp_autoplay", true)) {
                const int nid = next_track_id(id, 1);
                ui.state().set_int("tp_track", nid);
                t = 0.0f;
                ui.state().set_string("tp_last", "Playing " + std::string(track_by_id(nid).title));
            } else {
                t = tr.duration;
                ui.state().set_bool("tp_playing", false);
            }
        }
        ui.state().set_float("tp_time", t);
        ui.request_repaint();
    });
}

Element pill_button(Ui& ui, const icon::Icon& glyph, const std::string& label_text,
                    std::function<void()> action, bool filled, bool compact = true) {
    Props p;
    p.set("value", label_text).set("compact", compact).set("fit_content", true)
        .set("height", filled ? 44.0 : 36.0).set("padding_x", filled ? 22.0 : 14.0)
        .set("radius", 999.0).set("size", 13.0).set("weight", "medium")
        .set("border", !filled).set("border_width", 1.5)
        .set("border_color", filled ? "#5B34D8" : "#1D1630")
        .set("background", filled ? "#5B34D8" : "transparent")
        .set("text_color", filled ? "#FFFFFF" : "#1D1630")
        .set("hover_background", filled ? "#4724B8" : "#DDD2F1");
    Element b = ui.components().create("button", ui, p);
    (void)glyph;
    if (action) b.on_click(std::move(action));
    return b;
}

Element view(Ui& ui) {
    const Theme& t = ui.theme();
    register_tick(ui);

    const int track_id = ui.state().get_int("tp_track", 1);
    const Track& tr = track_by_id(track_id);
    const float time = ui.state().get_float("tp_time", 0.0f);
    const bool playing = ui.state().get_bool("tp_playing", false);
    const bool autoplay = ui.state().get_bool("tp_autoplay", true);
    const bool shuffle = ui.state().get_bool("tp_shuffle", false);
    const bool repeat = ui.state().get_bool("tp_repeat", false);
    const float volume = ui.state().get_float("tp_volume", 68.0f);
    const bool liked = ui.state().get_bool("tp_like_" + std::to_string(track_id), false);
    const std::string search = ui.state().get_string("tp_search", "");
    const std::string filter = ui.state().get_string("tp_filter", "all");

    PlayerGlobals& gl = globals();
    gl.track = track_id;
    gl.time = time;
    gl.playing = playing;
    gl.volume = volume;

    ArtCanvas& cv = canvases();
    if (!cv.wave) cv.wave = make_wave();
    if (!cv.art) {
        cv.art = std::make_shared<canvas::Canvas2D>();
        cv.art->set_paint_hz(0.0f);
    }
    if (cv.art_track != track_id) {
        cv.art_track = track_id;
        draw_art(*cv.art, track_id);
    }

    Element root = div().flex().size_full().bg(kPaper);

    // ── Library sidebar ─────────────────────────────────────────────────────
    Element side = div().flex_col().gap(14.0f).w(px(286.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(20.0f).bg(kPaper2);
    Element brand = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    brand.child(display("tempo", 34.0f, kInk, FontWeight::SemiBold));
    brand.child(div().size(px(8.0f), px(8.0f)).rounded_full().bg(kViolet));
    side.child(brand);
    side.child(ui::label("a quiet room for records", 11.5f, kMuted, FontWeight::Regular, 1.35f));

    Element search_el = ui.components().create(
        "input", ui,
        Props{}.set("name", "tp_search").set("value", search)
            .set("placeholder", "search").set("height", 34.0).set("size", 12.5)
            .set("padding_x", 12.0).set("radius", 999.0).set("background", "#F8F5FE")
            .set("border_color", "#B6A4D9"));
    search_el.on_text_change([&ui](const std::string& v) { ui.state().set_string("tp_search", v); });
    side.child(search_el);

    Element filters = div().flex().items_center().gap(6.0f);
    for (const char* f : {"all", "liked"}) {
        const bool selected = filter == f;
        Element el = div().px(11.0f).py(5.0f).rounded_full().cursor(Cursor::Hand)
                          .bg(selected ? kInk : colors::transparent)
                          .child(ui::label(f, 11.0f, selected ? kCard : kMuted,
                                           FontWeight::Medium, 1.0f, "URW Gothic"));
        if (!selected) {
            Style hover = el.style();
            hover.bg = kPaper3;
            el.hover_style(hover);
        }
        el.on_click([&ui, name = std::string(f)] { ui.state().set_string("tp_filter", name); });
        filters.child(el);
    }
    side.child(filters);

    Element list_head = div().flex().items_center().w(pct(100.0f));
    list_head.child(ui::label("tracks", 11.0f, kMuted, FontWeight::Medium));
    list_head.child(spacer());
    list_head.child(mono("06", 10.0f, kMuted));
    side.child(list_head);

    std::string q = search;
    std::transform(q.begin(), q.end(), q.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    Element list = div().flex_col().gap(4.0f).grow(1.0f).basis(px(0.0f))
                       .min_h(px(0.0f)).scroll_enabled(true).scroll_key("tp_list");
    for (int id : order()) {
        const Track& item = track_by_id(id);
        if (filter == "liked" && !ui.state().get_bool("tp_like_" + std::to_string(id), false)) continue;
        std::string hay = std::string(item.title) + " " + item.artist + " " + item.album;
        std::transform(hay.begin(), hay.end(), hay.begin(),
                       [](unsigned char c) { return char(std::tolower(c)); });
        if (!q.empty() && hay.find(q) == std::string::npos) continue;
        const bool selected = id == track_id;
        Element row = div().flex().items_center().gap(10.0f).w(pct(100.0f)).px(10.0f).py(9.0f)
                          .rounded(14.0f).bg(selected ? kCard : colors::transparent)
                          .cursor(Cursor::Hand);
        Element art = div().flex().items_center().justify_center().size(px(32.0f), px(32.0f))
                         .rounded(10.0f).shrink(0.0f)
                         .bg(selected ? kViolet : kPaper3);
        art.child(selected && playing ? ui::icon_el(pi::volume, 14.0f, "#FFFFFF")
                                      : mono(std::to_string(id), 10.0f,
                                             selected ? kCard : kMuted));
        row.child(art);
        Element col = div().flex_col().gap(1.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
        col.child(display(item.title, 14.0f, selected ? kViolet : kInk, FontWeight::SemiBold, 1.15f));
        col.child(ui::label(item.artist, 10.8f, kMuted));
        row.child(col);
        if (ui.state().get_bool("tp_like_" + std::to_string(id), false)) {
            row.child(ui::icon_el(pi::heart, 11.0f, "primary"));
        }
        if (!selected) {
            Style hover = row.style();
            hover.bg = with_alpha(kCard, 0.6f);
            row.hover_style(hover);
        }
        row.on_click([&ui, id] { select_track(ui, id, true); });
        list.child(row);
    }
    side.child(list);

    Element side_foot = div().flex().items_center().gap(8.0f).w(pct(100.0f)).pt(4.0f);
    toggle::SwitchProps auto_sw;
    auto_sw.checked = autoplay;
    auto_sw.track_color = "#DDD2F1";
    auto_sw.track_on_color = "#5B34D8";
    auto_sw.border_width = 1.0f;
    auto_sw.border_color = "#B6A4D9";
    auto_sw.thumb_color = "#FFFFFF";
    auto_sw.thumb_on_color = "#FFFFFF";
    auto_sw.on_change = [&ui](bool v) { ui.state().set_bool("tp_autoplay", v); };
    side_foot.child(toggle::build(auto_sw, ui));
    side_foot.child(ui::label("play next automatically", 10.5f, kMuted));
    side.child(side_foot);
    root.child(side);

    // ── Now playing ─────────────────────────────────────────────────────────
    Element main = div().flex_col().gap(16.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                        .h(pct(100.0f)).p(28.0f);

    Element head = div().flex().items_end().gap(14.0f).w(pct(100.0f));
    Element head_col = div().flex_col().gap(4.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
    head_col.child(display(tr.title, 42.0f, kInk, FontWeight::SemiBold, 0.98f));
    Element head_meta = div().flex().items_center().gap(8.0f);
    head_meta.child(ui::label(tr.artist, 13.0f, kMuted, FontWeight::Regular, 1.2f, "URW Gothic"));
    head_meta.child(div().size(px(3.0f), px(3.0f)).rounded_full().bg(kRule2));
    head_meta.child(ui::label(tr.album, 13.0f, kMuted, FontWeight::Regular, 1.2f, "URW Gothic"));
    head_col.child(head_meta);
    head.child(head_col);
    head.child(ui::icon_btn(ui, liked ? pi::heart : pi::heart_stylistic,
                            liked ? "Remove from liked" : "Add to liked",
                            [&ui, track_id, liked] {
                                ui.state().set_bool("tp_like_" + std::to_string(track_id), !liked);
                            },
                            liked ? kViolet : kMuted, kPaper3, 38.0f, 999.0f, 17.0f, liked,
                            with_alpha(kViolet, 0.14f)));
    main.child(head);

    Element stage = div().flex().items_center().gap(30.0f).w(pct(100.0f)).grow(1.0f)
                        .basis(px(0.0f)).min_h(px(0.0f));

    Element art_host = div().w(px(336.0f)).h(px(336.0f)).rounded(24.0f).clip().shrink(0.0f);
    canvas::CanvasProps ap;
    ap.width = 336.0f;
    ap.height = 336.0f;
    ap.radius = 24.0f;
    ap.canvas = cv.art;
    art_host.child(canvas::build(ap));
    stage.child(art_host);

    Element panel = div().flex_col().gap(16.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
    panel.child(ui::label("now playing", 11.0f, kMuted, FontWeight::Medium));

    Element wave_wrap = div().flex_col().gap(8.0f).w(pct(100.0f)).cursor(Cursor::Hand);
    Element wave_host = div().w(pct(100.0f)).h(px(108.0f));
    canvas::CanvasProps wp;
    wp.width = 520.0f;
    wp.height = 108.0f;
    wp.radius = 0.0f;
    wp.canvas = cv.wave;
    Element wave_el = canvas::build(wp);
    wave_el.w(pct(100.0f)).h(px(108.0f));
    wave_host.child(wave_el);
    wave_wrap.child(wave_host);
    Element times = div().flex().items_center().w(pct(100.0f));
    times.child(mono(fmt_time(time), 10.5f, kMuted));
    times.child(spacer());
    times.child(mono(fmt_time(tr.duration), 10.5f, kMuted));
    wave_wrap.child(times);
    wave_wrap.on_drag_xy([&ui, duration = tr.duration](float nx, float) {
        ui.state().set_float("tp_time", std::clamp(nx, 0.0f, 0.995f) * duration);
        ui.request_repaint();
    });
    panel.child(wave_wrap);

    // Transport.
    Element controls = div().flex().items_center().gap(12.0f).w(pct(100.0f));
    Element play_btn = div().flex().items_center().justify_center().size(px(58.0f), px(58.0f))
                           .rounded_full().bg(kViolet).cursor(Cursor::Hand);
    Style play_hover = play_btn.style();
    play_hover.bg = kVioletDeep;
    play_btn.hover_style(play_hover);
    play_btn.child(ui::icon_el(playing ? pi::pause : pi::play, 24.0f, "#FFFFFF"));
    play_btn.on_click([&ui, playing] {
        ui.state().set_bool("tp_playing", !playing);
        ui.request_repaint();
    });
    ui::tip(ui, play_btn, playing ? "Pause  (Space)" : "Play  (Space)");

    Element prev_btn = ui::icon_btn(ui, pi::chevron_left, "Previous track",
                                    [&ui, track_id] {
                                        select_track(ui, next_track_id(track_id, -1),
                                                     ui.state().get_bool("tp_playing", false));
                                    },
                                    kInk, kPaper3, 40.0f, 999.0f, 19.0f);
    prev_btn.border(1.5f, kRule2);
    Element next_btn = ui::icon_btn(ui, pi::chevron_right, "Next track",
                                    [&ui, track_id] {
                                        select_track(ui, next_track_id(track_id, 1),
                                                     ui.state().get_bool("tp_playing", false));
                                    },
                                    kInk, kPaper3, 40.0f, 999.0f, 19.0f);
    next_btn.border(1.5f, kRule2);
    controls.child(prev_btn);
    controls.child(play_btn);
    controls.child(next_btn);

    const auto toggle_pill = [&](const char* icon_name, bool on, const char* tip_text,
                                 std::function<void()> act) {
        (void)icon_name;
        Element el = div().flex().items_center().gap(5.0f).px(11.0f).py(6.0f).rounded_full()
                          .bg(on ? kVioletSoft : colors::transparent).cursor(Cursor::Hand);
        if (!on) el.border(1.5f, kRule2);
        el.child(ui::icon_el(pi::sparkle, 12.0f, on ? kViolet : kMuted));
        if (tip_text && *tip_text) el.child(ui::label(tip_text, 10.5f, on ? kViolet : kMuted,
                                                      FontWeight::Medium, 1.0f, "URW Gothic"));
        el.on_click(std::move(act));
        return el;
    };
    (void)toggle_pill;
    Element shuffle_chip = div().flex().items_center().gap(5.0f).px(11.0f).py(6.0f).rounded_full()
                               .bg(shuffle ? kVioletSoft : colors::transparent).cursor(Cursor::Hand);
    if (!shuffle) shuffle_chip.border(1.5f, kRule2);
    shuffle_chip.child(ui::icon_el(pi::arrow_swap, 12.0f, shuffle ? kViolet : kMuted));
    shuffle_chip.child(ui::label("shuffle", 10.5f, shuffle ? kViolet : kMuted, FontWeight::Medium,
                                 1.0f, "URW Gothic"));
    shuffle_chip.on_click([&ui, shuffle] { ui.state().set_bool("tp_shuffle", !shuffle); });
    controls.child(shuffle_chip);

    Element repeat_chip = div().flex().items_center().gap(5.0f).px(11.0f).py(6.0f).rounded_full()
                              .bg(repeat ? kVioletSoft : colors::transparent).cursor(Cursor::Hand);
    if (!repeat) repeat_chip.border(1.5f, kRule2);
    repeat_chip.child(ui::icon_el(pi::arrow_sync, 12.0f, repeat ? kViolet : kMuted));
    repeat_chip.child(ui::label("repeat", 10.5f, repeat ? kViolet : kMuted, FontWeight::Medium,
                                1.0f, "URW Gothic"));
    repeat_chip.on_click([&ui, repeat] { ui.state().set_bool("tp_repeat", !repeat); });
    controls.child(repeat_chip);
    controls.child(spacer());
    Element vol = div().flex().items_center().gap(7.0f);
    vol.child(ui::icon_el(pi::volume, 14.0f, "fg_muted"));
    slider::SliderProps vs;
    vs.value = volume;
    vs.min = 0.0f;
    vs.max = 100.0f;
    vs.step = 1.0f;
    vs.width = 112.0f;
    vs.on_change = [&ui](float v) { ui.state().set_float("tp_volume", v); };
    vol.child(slider::build(vs, ui));
    controls.child(vol);
    panel.child(controls);

    // Queue.
    Element queue_head = div().flex().items_center().w(pct(100.0f)).pt(4.0f);
    queue_head.child(ui::label("up next", 11.0f, kMuted, FontWeight::Medium));
    queue_head.child(spacer());
    queue_head.child(ui::label("drag to reorder", 10.0f, kMuted));
    panel.child(queue_head);
    Element queue = div().flex_col().gap(4.0f).w(pct(100.0f)).grow(1.0f).basis(px(0.0f))
                       .min_h(px(0.0f)).scroll_enabled(true).scroll_key("tp_queue");
    const auto& ord = order();
    int current_pos = 0;
    for (int i = 0; i < int(ord.size()); ++i) {
        if (ord[size_t(i)] == track_id) current_pos = i;
    }
    for (int k = 1; k < int(ord.size()); ++k) {
        const int id = ord[size_t((current_pos + k) % int(ord.size()))];
        const Track& qt = track_by_id(id);
        Element row = div().flex().items_center().gap(10.0f).w(pct(100.0f)).px(10.0f).py(8.0f)
                          .rounded(12.0f).bg(colors::transparent).cursor(Cursor::Hand);
        row.child(mono("0" + std::to_string(k), 10.0f, kMuted));
        row.child(display(qt.title, 13.5f, kInk, FontWeight::SemiBold, 1.15f));
        row.child(ui::label(qt.artist, 11.0f, kMuted));
        row.child(spacer());
        row.child(mono(fmt_time(qt.duration), 10.5f, kMuted));
        Style hover = row.style();
        hover.bg = with_alpha(kCard, 0.65f);
        row.hover_style(hover);
        row.on_click([&ui, id] { select_track(ui, id, true); });
        // Reorder queue through drag and drop.
        row.drag_item("tp_t_" + std::to_string(id), "tracks");
        const int target_id = id;
        row.drop_target("tracks", [&ui, target_id](const DropEvent& e) {
            if (e.item.rfind("tp_t_", 0) != 0 || e.item == "tp_t_" + std::to_string(target_id)) return;
            const int moved = std::atoi(e.item.c_str() + 5);
            auto& o = order();
            auto it = std::find(o.begin(), o.end(), moved);
            if (it == o.end()) return;
            o.erase(it);
            auto dst = std::find(o.begin(), o.end(), target_id);
            if (dst == o.end()) dst = o.end();
            if (e.side == DropSide::After) ++dst;
            o.insert(dst, moved);
            ui.state().set_string("tp_last", "Queue reordered");
            ui.request_repaint();
        });
        queue.child(row);
    }
    panel.child(queue);
    stage.child(panel);
    main.child(stage);
    root.child(main);

    // Space toggles playback unless a field is focused.
    static bool key_registered = false;
    if (!key_registered) {
        key_registered = true;
        Ui* host = &ui;
        ui.add_global_key_handler([host](const GlobalKeyEvent& e) -> KeyResult {
            if (!e.pressed()) return {};
            if (e.key == GLFW_KEY_SPACE && !host->text_input_focused()) {
                host->state().set_bool("tp_playing", !host->state().get_bool("tp_playing", false));
                host->request_repaint();
                return {true, true};
            }
            return {};
        });
    }
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "tempo";
    options.width = 1360;
    options.height = 860;
    options.size_limits.min_width = 1020;
    options.size_limits.min_height = 660;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/opentype/urw-base35/URWGothic-Book.otf",
        "/usr/share/fonts/opentype/urw-base35/URWGothic-Demi.otf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
    }, "Inter");
    return App::run(bamboo_app_window(), theme(), view);
}