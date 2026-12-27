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

// Edition — a small poster studio.
// Butter-cream wall, printed brown-black ink, vermilion accent. A live
// ShaderSurface is framed as a printed poster with editable headline,
// subhead, format, ink colour, preset and motion controls.

#include "ui_kit.hpp"

#include <bamboo/components/shader_surface/ShaderSurfaceApi.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

const Color kWall = rgb(0xF4EDDF);
const Color kPanel = rgb(0xECE3D1);
const Color kCard = rgb(0xFAF5EA);
const Color kInk = rgb(0x221B14);
const Color kMuted = rgb(0x776A5B);
const Color kRule = rgb(0xDCD0BC);
const Color kRule2 = rgb(0xC6B8A1);
const Color kVermilion = rgb(0xD94B2D);
const Color kVermilionDeep = rgb(0xB83C22);

const char* kPresets[] = {"aurora", "plasma", "orb", "galaxy", "ripple_grid"};
const char* kPresetLabels[] = {"Aurora", "Plasma", "Orb", "Galaxy", "Ripple grid"};

struct Ink {
    const char* hex;
    const char* name;
    Color color;
};

const Ink kInks[] = {
    {"#D94B2D", "Vermilion", rgb(0xD94B2D)},
    {"#2E3D9E", "Ultramarine", rgb(0x2E3D9E)},
    {"#B8862B", "Mustard", rgb(0xB8862B)},
    {"#7A3B69", "Plum", rgb(0x7A3B69)},
    {"#221B14", "Ink", rgb(0x221B14)},
};

Theme theme() {
    Theme t = Theme::light();
    t.bg = kWall;
    t.surface = kPanel;
    t.surface_alt = kCard;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kVermilion;
    t.primary_fg = rgb(0xFFF7EF);
    t.danger = rgb(0xB13B24);
    t.success = rgb(0x2E3D9E);
    t.shadow_color = rgba(0x2B2014, 42);
    t.radius_xs = 2.0f;
    t.radius_sm = 4.0f;
    t.radius_md = 8.0f;
    t.radius_lg = 10.0f;
    t.radius_xl = 14.0f;
    t.radius_panel = 8.0f;
    t.radius_input = 6.0f;
    t.font_size = 15.0f;
    return t;
}

Element serif(std::string value, float size, Color color,
              FontWeight weight = FontWeight::Regular, float lh = 1.08f) {
    return ui::label(std::move(value), size, color, weight, lh, "Gelasio");
}

Element mono(std::string value, float size, Color color,
             FontWeight weight = FontWeight::Regular, float lh = 1.3f) {
    return ui::label(std::move(value), size, color, weight, lh, "JetBrains Mono");
}

Element primary_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 38.0).set("padding_x", 18.0).set("radius", 6.0)
        .set("size", 12.5).set("weight", "semibold").set("border", false)
        .set("background", "#D94B2D").set("text_color", "#FFF7EF");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Element outline_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 34.0).set("padding_x", 14.0).set("radius", 6.0)
        .set("size", 12.0).set("weight", "medium").set("border", true)
        .set("border_width", 1.0).set("border_color", "#221B14")
        .set("background", "transparent").set("text_color", "#221B14")
        .set("hover_background", "#221B14").set("hover_text_color", "#F4EDDF");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

bool fill_preset_colors(shadersurface::ShaderSurfaceProps& sp, const std::string& preset,
                        const std::string& ink_hex) {
    if (preset == "aurora") {
        sp.colors["color_stop_1"] = ink_hex;
        sp.colors["color_stop_2"] = "#F2D7A6";
        sp.colors["color_stop_3"] = ink_hex;
        sp.numbers["stop_count"] = 3.0;
        sp.numbers["amplitude"] = 1.35;
        sp.numbers["blend"] = 0.55;
        sp.numbers["wave_height"] = 0.58;
        sp.numbers["scale"] = 1.2;
        sp.numbers["glow"] = 0.95;
        sp.numbers["brightness"] = 0.95;
        sp.numbers["layers"] = 2.0;
        sp.numbers["intro"] = 0.0;
        return true;
    }
    if (preset == "plasma") {
        sp.colors["color"] = ink_hex;
        sp.numbers["zoom"] = 1.15;
        sp.numbers["twist"] = 1.6;
        sp.numbers["wave"] = 1.2;
        sp.numbers["brightness"] = 1.25;
        sp.numbers["grain"] = 0.07;
        sp.numbers["softness"] = 0.55;
        sp.numbers["intro"] = 0.0;
    } else if (preset == "orb") {
        sp.colors["color_1"] = ink_hex;
        sp.colors["color_2"] = "#F0D6B0";
        sp.colors["color_3"] = ink_hex;
        sp.colors["background"] = "#17110C";
        sp.numbers["size"] = 1.15;
        sp.numbers["glow"] = 1.35;
        sp.numbers["bleed"] = 1.2;
        sp.numbers["wobble"] = 1.2;
        sp.numbers["intro"] = 0.0;
    } else if (preset == "galaxy") {
        sp.colors["star_color_1"] = "#FFF2D8";
        sp.colors["star_color_2"] = ink_hex;
        sp.colors["star_color_3"] = ink_hex;
        sp.colors["star_color_4"] = "#F0D6B0";
        sp.colors["background"] = "#17110C";
        sp.numbers["star_color_count"] = 3.0;
        sp.numbers["density"] = 1.35;
        sp.numbers["glow_intensity"] = 0.8;
        sp.numbers["flare_intensity"] = 1.5;
        sp.numbers["layers"] = 4.0;
        sp.numbers["intro"] = 0.0;
    } else if (preset == "ripple_grid") {
        sp.colors["color"] = ink_hex;
        sp.numbers["light_mode"] = 1.0;
        sp.numbers["cell_size"] = 40.0;
        sp.numbers["line_width"] = 1.25;
        sp.numbers["glow"] = 0.85;
        sp.numbers["ripple_strength"] = 1.35;
        sp.numbers["ripple_size"] = 1.2;
        sp.numbers["ripple_interval"] = 2.2;
        sp.numbers["tilt"] = 26.0;
        sp.numbers["fade"] = 0.25;
        sp.numbers["intro"] = 0.0;
    }
    return false;
}

void register_shortcuts(Ui& ui) {
    static bool registered = false;
    if (registered) return;
    registered = true;
    Ui* host = &ui;
    ui.add_global_key_handler([host](const GlobalKeyEvent& e) -> KeyResult {
        if (!e.pressed()) return {};
        if (e.key == GLFW_KEY_SPACE && !host->text_input_focused()) {
            host->state().set_bool("ed_playing", !host->state().get_bool("ed_playing", true));
            host->request_repaint();
            return {true, true};
        }
        return {};
    });
}

Element view(Ui& ui) {
    register_shortcuts(ui);
    const Theme& t = ui.theme();
    const int preset_idx = std::clamp(ui.state().get_int("ed_preset", 0), 0, 4);
    const std::string preset = kPresets[preset_idx];
    const int ink_idx = std::clamp(ui.state().get_int("ed_ink", 0), 0, 4);
    const Ink& ink = kInks[ink_idx];
    const int format = std::clamp(ui.state().get_int("ed_format", 0), 0, 1);
    const bool playing = ui.state().get_bool("ed_playing", true);
    const float tempo = std::clamp(ui.state().get_float("ed_tempo", 1.0f), 0.2f, 2.5f);
    const std::string headline = ui.state().get_string("ed_title", "Slow light");
    const std::string subhead = ui.state().get_string("ed_sub", "An evening in four colours");
    const std::string last = ui.state().get_string("ed_last", "Ready");

    const float avail_h = std::max(360.0f, ui.height() - 64.0f - 48.0f - 44.0f);
    const float poster_h = format == 0 ? std::min(538.0f, avail_h) : std::min(470.0f, avail_h);
    const float poster_w = format == 0 ? poster_h * 0.8f : poster_h;

    Element root = div().flex_col().size_full().bg(kWall).font_family("Inter");

    // ── Masthead ────────────────────────────────────────────────────────────
    Element top = div().flex().items_center().gap(12.0f).h(px(64.0f)).px(26.0f)
                      .w(pct(100.0f)).bg(kWall);
    top.child(serif("Edition", 31.0f, kInk, FontWeight::SemiBold, 1.0f));
    top.child(div().w(px(1.0f)).h(px(22.0f)).bg(kRule2));
    top.child(mono("POSTER STUDIO / 2026", 9.5f, kMuted));
    top.child(spacer());
    top.child(ui::label(last, 11.0f, kMuted));
    top.child(outline_btn(ui, "Copy recipe", [&ui, preset, ink, headline, subhead, tempo, playing] {
        const std::string spec = std::string("Edition poster / preset ") + preset + " / ink " +
                                 ink.hex + " / " + headline + " / " + subhead +
                                 (playing ? " / playing" : " / paused");
        ui.set_clipboard_text(spec);
        ui.state().set_string("ed_last", "Recipe copied");
        (void)tempo;
    }));
    top.child(primary_btn(ui, "Shuffle", [&ui] {
        const int next_preset = (ui.state().get_int("ed_preset", 0) + 1) % 5;
        const int next_ink = (ui.state().get_int("ed_ink", 0) + 1) % 5;
        static const char* titles[] = {"Slow light", "Open form", "Quiet field", "Night bloom", "Soft grid"};
        static const char* subs[] = {"An evening in four colours", "Studies in tone and rhythm",
                                     "A poster in three lines", "Notes from the dark room",
                                     "A small system of marks"};
        const int variant = (next_preset + next_ink) % 5;
        ui.state().set_int("ed_preset", next_preset);
        ui.state().set_int("ed_ink", next_ink);
        ui.state().set_string("ed_title", titles[variant]);
        ui.state().set_string("ed_sub", subs[variant]);
        ui.state().set_int("ed_gen", ui.state().get_int("ed_gen", 0) + 1);
        ui.state().set_string("ed_last", "New composition");
    }));
    root.child(top);
    root.child(ui::rule(kRule2));

    Element body = div().flex().grow(1.0f).basis(px(0.0f)).w(pct(100.0f)).min_h(px(0.0f));

    // ── Controls ────────────────────────────────────────────────────────────
    Element side = div().flex_col().gap(10.0f).w(px(292.0f)).shrink(0.0f).h(pct(100.0f))
                       .p(22.0f).bg(kPanel).scroll_enabled(true).scroll_key("ed_side");
    side.child(serif("Poster copy", 17.0f, kInk, FontWeight::SemiBold));
    side.child(ui::label("Headline", 10.5f, kMuted, FontWeight::Medium));
    const int gen = ui.state().get_int("ed_gen", 0);
    Element title_in = ui.components().create(
        "input", ui,
        Props{}.set("name", "ed_title_" + std::to_string(gen)).set("value", headline)
            .set("placeholder", "Headline").set("height", 36.0).set("size", 12.5)
            .set("radius", 6.0).set("background", "#FAF5EA").set("border_color", "#C6B8A1"));
    title_in.on_text_change([&ui](const std::string& v) { ui.state().set_string("ed_title", v); });
    side.child(title_in);
    side.child(ui::label("Subhead", 10.5f, kMuted, FontWeight::Medium));
    Element sub_in = ui.components().create(
        "input", ui,
        Props{}.set("name", "ed_sub_" + std::to_string(gen)).set("value", subhead)
            .set("placeholder", "Subhead").set("height", 36.0).set("size", 12.5)
            .set("radius", 6.0).set("background", "#FAF5EA").set("border_color", "#C6B8A1"));
    sub_in.on_text_change([&ui](const std::string& v) { ui.state().set_string("ed_sub", v); });
    side.child(sub_in);

    side.child(ui::rule(kRule2));
    side.child(serif("Image", 17.0f, kInk, FontWeight::SemiBold));
    Element preset_list = div().flex_col().gap(1.0f).w(pct(100.0f));
    for (int i = 0; i < 5; ++i) {
        const bool sel = i == preset_idx;
        Element row = div().flex().items_center().gap(10.0f).w(pct(100.0f)).px(9.0f).py(6.0f)
                          .rounded(6.0f).bg(sel ? kCard : colors::transparent).cursor(Cursor::Hand);
        if (sel) row.border(1.0f, kRule2);
        Element dot = div().size(px(7.0f), px(7.0f)).rounded_full()
                          .bg(sel ? kVermilion : with_alpha(kMuted, 0.35f));
        row.child(dot);
        row.child(serif(kPresetLabels[i], 14.0f, sel ? kInk : kMuted,
                        sel ? FontWeight::SemiBold : FontWeight::Regular, 1.1f));
        row.child(spacer());
        row.child(mono(kPresets[i], 9.5f, sel ? kMuted : with_alpha(kMuted, 0.7f)));
        if (!sel) {
            Style hover = row.style();
            hover.bg = with_alpha(kCard, 0.55f);
            row.hover_style(hover);
        }
        row.on_click([&ui, i] {
            ui.state().set_int("ed_preset", i);
            ui.state().set_int("ed_gen", ui.state().get_int("ed_gen", 0) + 1);
            ui.state().set_string("ed_last", std::string("Preset: ") + kPresetLabels[i]);
        });
        preset_list.child(row);
    }
    side.child(preset_list);

    side.child(ui::rule(kRule2));
    side.child(serif("Ink", 17.0f, kInk, FontWeight::SemiBold));
    Element swatches = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    for (int i = 0; i < 5; ++i) {
        const bool sel = i == ink_idx;
        Element sw = div().size(px(30.0f), px(30.0f)).rounded_full().bg(kInks[i].color)
                         .border(sel ? 2.5f : 1.0f, sel ? kInk : with_alpha(kInk, 0.16f))
                         .cursor(Cursor::Hand);
        sw.on_click([&ui, i] {
            ui.state().set_int("ed_ink", i);
            ui.state().set_int("ed_gen", ui.state().get_int("ed_gen", 0) + 1);
            ui.state().set_string("ed_last", std::string("Ink: ") + kInks[i].name);
        });
        swatches.child(sw);
    }
    side.child(swatches);
    side.child(mono(ink.hex, 10.0f, kMuted));

    side.child(ui::rule(kRule2));
    side.child(serif("Format", 17.0f, kInk, FontWeight::SemiBold));
    Element fmt = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    for (int i = 0; i < 2; ++i) {
        const bool sel = i == format;
        Element b = div().px(12.0f).py(6.0f).rounded_full().cursor(Cursor::Hand)
                        .bg(sel ? kInk : colors::transparent)
                        .child(ui::label(i == 0 ? "Portrait 4:5" : "Square 1:1", 11.0f,
                                         sel ? kCard : kMuted, FontWeight::Medium, 1.0f));
        if (!sel) b.border(1.0f, kRule2);
        b.on_click([&ui, i] { ui.state().set_int("ed_format", i); });
        fmt.child(b);
    }
    side.child(fmt);

    side.child(ui::rule(kRule2));
    Element play_row = div().flex().items_center().justify_between().w(pct(100.0f));
    Element play_left = div().flex().items_center().gap(9.0f);
    toggle::SwitchProps ps;
    ps.checked = playing;
    ps.track_color = "#DCD0BC";
    ps.track_on_color = "#D94B2D";
    ps.border_width = 1.0f;
    ps.border_color = "#C6B8A1";
    ps.thumb_color = "#FFFDF8";
    ps.thumb_on_color = "#FFF7EF";
    ps.on_change = [&ui](bool v) { ui.state().set_bool("ed_playing", v); };
    play_left.child(toggle::build(ps, ui));
    play_left.child(ui::label("Play motion", 12.0f, kInk));
    play_row.child(play_left);
    play_row.child(mono(playing ? "live" : "still", 10.0f, playing ? kVermilion : kMuted));
    side.child(play_row);
    Element tempo_head = div().flex().items_center().w(pct(100.0f));
    tempo_head.child(ui::label("Tempo", 11.0f, kMuted));
    tempo_head.child(spacer());
    char sbuf[24];
    std::snprintf(sbuf, sizeof(sbuf), "%.1fx", tempo);
    tempo_head.child(mono(sbuf, 10.0f, kInk));
    side.child(tempo_head);
    slider::SliderProps ts;
    ts.value = tempo;
    ts.min = 0.2f;
    ts.max = 2.5f;
    ts.step = 0.1f;
    ts.width = 240.0f;
    ts.on_change = [&ui](float v) { ui.state().set_float("ed_tempo", v); };
    side.child(slider::build(ts, ui));
    body.child(side);

    // ── Gallery wall ────────────────────────────────────────────────────────
    Element gallery = div().flex_col().items_center().justify_center().gap(14.0f)
                          .grow(1.0f).basis(px(0.0f)).min_w(px(0.0f)).h(pct(100.0f)).p(24.0f);
    Element poster_wrap = div().w(px(poster_w)).h(px(poster_h))
                              .shadow(34.0f, 16.0f, rgba(0x2B2014, 55));
    shadersurface::ShaderSurfaceProps sp;
    sp.preset = preset;
    sp.width = poster_w;
    sp.height = poster_h;
    sp.radius = 0.0f;
    sp.paused = !playing;
    sp.time_speed = tempo;
    const bool dark_poster = fill_preset_colors(sp, preset, ink.hex);
    poster_wrap.bg(dark_poster ? kInk : rgb(0xEFE0C4));
    Element poster = shadersurface::build(sp);
    poster.w(pct(100.0f)).h(pct(100.0f));

    const Color poster_text = dark_poster ? rgb(0xFBF4E6) : kInk;
    Element top_mark = div().absolute().left(22.0f).right(22.0f).top(20.0f)
                           .flex().items_center();
    top_mark.child(serif("Edition", 17.0f, poster_text, FontWeight::SemiBold, 1.0f));
    top_mark.child(spacer());
    top_mark.child(mono("No. 01", 9.5f, poster_text));
    poster.child(top_mark);

    Element bottom_mark = div().absolute().left(22.0f).right(22.0f).bottom(20.0f)
                              .flex_col().gap(8.0f);
    Element rule_line = div().w(pct(100.0f)).h(px(1.0f)).bg(with_alpha(poster_text, 0.55f));
    bottom_mark.child(rule_line);
    Element head_text = serif(headline, format == 0 ? 46.0f : 40.0f, poster_text,
                              FontWeight::SemiBold, 1.02f);
    head_text.max_w(pct(92.0f));
    bottom_mark.child(head_text);
    Element sub_text = serif(subhead, 14.0f, with_alpha(poster_text, 0.85f),
                             FontWeight::Regular, 1.25f);
    bottom_mark.child(sub_text);
    bottom_mark.child(mono(std::string("PRESET ") + preset + " / " + ink.name, 9.0f,
                           with_alpha(poster_text, 0.72f)));
    poster.child(bottom_mark);
    poster_wrap.child(poster);
    gallery.child(poster_wrap);

    Element caption = div().flex().items_center().gap(10.0f);
    caption.child(mono("PLATE 01", 9.5f, kVermilion, FontWeight::Medium));
    caption.child(mono(std::to_string(int(poster_w)) + " x " + std::to_string(int(poster_h)) +
                           " / live render", 9.5f, kMuted));
    caption.child(mono(ink.name, 9.5f, kMuted));
    gallery.child(caption);
    body.child(gallery);
    root.child(body);

    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Edition";
    options.width = 1360;
    options.height = 860;
    options.size_limits.min_width = 1040;
    options.size_limits.min_height = 680;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Regular.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Medium.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-SemiBold.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Bold.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Italic.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
    }, "Inter");
    return App::run(bamboo_app_window(), theme(), view);
}