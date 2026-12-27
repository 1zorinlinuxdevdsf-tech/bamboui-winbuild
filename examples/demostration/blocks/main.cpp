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

// Blocks — a small sliding puzzle in a printed-workshop style.
// Warm putty paper, near-black 2px and 3px rules, flat ultramarine, vermilion
// and yellow. Slide tiles with the arrow keys or WASD and reach 2048.

#include "ui_kit.hpp"

#include <bamboo/components/checkbox/CheckboxApi.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace bamboo;

namespace {

const char* kOverOpen = "blk_over_open";
const char* kWinOpen = "blk_win_open";

const Color kPaper = rgb(0xE5DDCC);
const Color kPaper2 = rgb(0xDCD1BE);
const Color kPaper3 = rgb(0xF3EDE0);
const Color kInk = rgb(0x1B1814);
const Color kMuted = rgb(0x5F574B);
const Color kRule = rgb(0x9F9380);
const Color kBlue = rgb(0x2E4CD8);
const Color kBlueDeep = rgb(0x2239A8);
const Color kRed = rgb(0xDE4B31);
const Color kYellow = rgb(0xF1B62F);

struct Tile {
    int id = 0;
    int value = 2;
    int r = 0;
    int c = 0;
    bool merged = false;
    bool alive = true;
};

struct Game {
    std::vector<Tile> tiles;
    int next_id = 1;
    int score = 0;
    int best = 0;
    int moves = 0;
    bool over = false;
    bool won_shown = false;
    bool started = false;
    uint32_t rng = 0xA341316Cu;
    uint32_t round = 1;
};

Game& game() {
    static Game g;
    return g;
}

uint32_t next_rand(Game& g) {
    g.rng ^= g.rng << 13;
    g.rng ^= g.rng >> 17;
    g.rng ^= g.rng << 5;
    return g.rng;
}

bool occupied(const Game& g, int r, int c) {
    for (const Tile& t : g.tiles) {
        if (t.alive && t.r == r && t.c == c) return true;
    }
    return false;
}

void spawn_tile(Game& g, float chance4) {
    struct Spot { int r, c; };
    std::vector<Spot> free;
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            if (!occupied(g, r, c)) free.push_back({r, c});
    if (free.empty()) return;
    const auto spot = free[next_rand(g) % uint32_t(free.size())];
    Tile t;
    t.id = g.next_id++;
    t.value = (next_rand(g) % 100u) < uint32_t(std::clamp(chance4, 0.0f, 100.0f)) ? 4 : 2;
    t.r = spot.r;
    t.c = spot.c;
    g.tiles.push_back(t);
}

bool can_move(const Game& g) {
    if (g.tiles.size() < 16) return true;
    int grid[4][4] = {};
    for (const Tile& t : g.tiles) grid[t.r][t.c] = t.value;
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            if (r + 1 < 4 && grid[r][c] == grid[r + 1][c]) return true;
            if (c + 1 < 4 && grid[r][c] == grid[r][c + 1]) return true;
        }
    }
    return false;
}

bool slide(Game& g, int dr, int dc) {
    bool moved = false;
    for (int line = 0; line < 4; ++line) {
        auto coords = [&](int step) -> std::pair<int, int> {
            if (dr != 0) return {dr < 0 ? step : 3 - step, line};
            return {line, dc < 0 ? step : 3 - step};
        };
        std::vector<int> order;
        for (int step = 0; step < 4; ++step) {
            const auto [r, c] = coords(step);
            for (int i = 0; i < int(g.tiles.size()); ++i) {
                const Tile& t = g.tiles[size_t(i)];
                if (t.alive && t.r == r && t.c == c) { order.push_back(i); break; }
            }
        }
        std::vector<int> result;
        for (int idx : order) {
            if (!result.empty()) {
                Tile& back = g.tiles[size_t(result.back())];
                Tile& cur = g.tiles[size_t(idx)];
                if (back.value == cur.value && !back.merged) {
                    back.value *= 2;
                    back.merged = true;
                    cur.alive = false;
                    g.score += back.value;
                    g.best = std::max(g.best, g.score);
                    moved = true;
                    continue;
                }
            }
            g.tiles[size_t(idx)].merged = false;
            result.push_back(idx);
        }
        for (int i = 0; i < int(result.size()); ++i) {
            const auto [r, c] = coords(i);
            Tile& t = g.tiles[size_t(result[size_t(i)])];
            if (t.r != r || t.c != c) moved = true;
            t.r = r;
            t.c = c;
        }
    }
    for (Tile& t : g.tiles) t.merged = false;
    g.tiles.erase(std::remove_if(g.tiles.begin(), g.tiles.end(),
                                 [](const Tile& t) { return !t.alive; }),
                  g.tiles.end());
    return moved;
}

void reset_game(Ui& ui) {
    Game& g = game();
    g.tiles.clear();
    g.score = 0;
    g.moves = 0;
    g.over = false;
    g.won_shown = false;
    g.started = true;
    g.rng = 0x9E3779B9u + g.round * 2654435761u;
    if (g.rng == 0) g.rng = 0xA341316Cu;
    ++g.round;
    const float chance = ui.state().get_float("blk_chance4", 10.0f);
    spawn_tile(g, chance);
    spawn_tile(g, chance);
    overlay::hide(ui, kOverOpen);
    overlay::hide(ui, kWinOpen);
    ui.request_repaint();
}

void do_move(Ui& ui, int dr, int dc) {
    Game& g = game();
    if (!g.started) reset_game(ui);
    if (g.over) return;
    if (overlay::open(ui, kOverOpen) || overlay::open(ui, kWinOpen)) return;
    if (!slide(g, dr, dc)) return;
    ++g.moves;
    spawn_tile(g, ui.state().get_float("blk_chance4", 10.0f));
    bool has_2048 = false;
    for (const Tile& t : g.tiles) if (t.value >= 2048) has_2048 = true;
    if (has_2048 && !g.won_shown) {
        g.won_shown = true;
        overlay::show(ui, kWinOpen);
    }
    if (!can_move(g)) {
        g.over = true;
        overlay::show(ui, kOverOpen);
    }
    ui.request_repaint();
}

void register_shortcuts(Ui& ui) {
    static bool registered = false;
    if (registered) return;
    registered = true;
    Ui* host = &ui;
    ui.add_global_key_handler([host](const GlobalKeyEvent& e) -> KeyResult {
        if (!e.pressed()) return {};
        switch (e.key) {
            case GLFW_KEY_UP:
            case GLFW_KEY_W: do_move(*host, -1, 0); return {true, false};
            case GLFW_KEY_DOWN:
            case GLFW_KEY_S: do_move(*host, 1, 0); return {true, false};
            case GLFW_KEY_LEFT:
            case GLFW_KEY_A: do_move(*host, 0, -1); return {true, false};
            case GLFW_KEY_RIGHT:
            case GLFW_KEY_D: do_move(*host, 0, 1); return {true, false};
            case GLFW_KEY_R: reset_game(*host); return {true, false};
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER:
                if (game().over) reset_game(*host);
                return {true, false};
            case GLFW_KEY_ESCAPE:
                if (overlay::open(*host, kWinOpen)) {
                    overlay::hide(*host, kWinOpen);
                    return {true, false};
                }
                return {};
            default: return {};
        }
    });
}

Theme theme() {
    Theme t = Theme::light();
    t.bg = kPaper;
    t.surface = kPaper2;
    t.surface_alt = kPaper3;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kInk;
    t.primary_fg = kPaper3;
    t.danger = kRed;
    t.success = kBlue;
    t.shadow_color = rgba(0x1B1814, 36);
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
                FontWeight weight = FontWeight::SemiBold, float lh = 1.02f) {
    return ui::label(std::move(value), size, color, weight, lh, "URW Gothic");
}

Element ink_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 42.0).set("padding_x", 18.0).set("radius", 0.0)
        .set("size", 12.5).set("weight", "bold").set("border", true)
        .set("border_width", 2.0).set("border_color", "#1B1814")
        .set("background", "#1B1814").set("text_color", "#F3EDE0")
        .set("hover_background", "#2E4CD8").set("hover_border_color", "#1B1814");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Element outline_btn(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 42.0).set("padding_x", 16.0).set("radius", 0.0)
        .set("size", 12.5).set("weight", "bold").set("border", true)
        .set("border_width", 2.0).set("border_color", "#1B1814")
        .set("background", "transparent").set("text_color", "#1B1814")
        .set("hover_background", "#1B1814").set("hover_text_color", "#F3EDE0");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Color tile_color(int value) {
    int idx = 0;
    for (int v = value; v > 2; v /= 2) ++idx;
    const Color pal[11] = {
        kPaper3, kYellow, rgb(0xE7A838), kRed, rgb(0xC53F2A),
        kBlue, kBlueDeep, rgb(0x1D3294), rgb(0x172567), kInk, kInk,
    };
    return pal[std::clamp(idx, 0, 10)];
}

Color tile_text_color(int value) {
    int idx = 0;
    for (int v = value; v > 2; v /= 2) ++idx;
    if (idx >= 3) return rgb(0xF9F3E7);
    return kInk;
}

Element build_result_overlay(Ui& ui, bool won) {
    const Game& g = game();
    overlay::OverlayProps scrim;
    scrim.state_key = won ? kWinOpen : kOverOpen;
    scrim.opacity = 0.48f;
    scrim.background = "#1B1814";
    Element modal = overlay::build(scrim);

    Element panel = div().flex_col().gap(14.0f).w(px(414.0f)).p(26.0f)
                        .bg(kPaper3).border(3.0f, kInk);
    panel.child(display(won ? "YOU REACHED 2048" : "NO MOVES LEFT", 27.0f, kInk,
                        FontWeight::SemiBold, 1.05f));
    Element msg = ui::label(won ? "The grid is settled. Keep going for a higher tile, or start a fresh board."
                                : "Every cell is full and no neighbours match. Start again with a fresh board.",
                            12.5f, kMuted, FontWeight::Regular, 1.5f);
    panel.child(msg);
    Element stats = div().flex().w(pct(100.0f)).border(2.0f, kInk);
    auto cell = [&](const char* title, int value, float grow) {
        Element c = div().flex_col().gap(2.0f).p(10.0f).grow(grow).basis(px(0.0f));
        c.child(ui::label(title, 9.5f, kMuted, FontWeight::SemiBold));
        c.child(display(std::to_string(value), 20.0f, kInk, FontWeight::SemiBold, 1.0f));
        return c;
    };
    Element c1 = cell("SCORE", g.score, 1.4f);
    c1.border(0.0f, kInk);
    stats.child(c1);
    stats.child(div().w(px(2.0f)).bg(kInk));
    stats.child(cell("BEST", g.best, 1.0f));
    stats.child(div().w(px(2.0f)).bg(kInk));
    stats.child(cell("MOVES", g.moves, 1.0f));
    panel.child(stats);
    Element actions = div().flex().items_center().justify_end().gap(8.0f).w(pct(100.0f));
    if (won) {
        actions.child(outline_btn(ui, "KEEP GOING", [&ui] {
            overlay::hide(ui, kWinOpen);
            ui.request_repaint();
        }));
    }
    actions.child(ink_btn(ui, "NEW GAME", [&ui] { reset_game(ui); }));
    panel.child(actions);
    modal.child(panel);
    return modal;
}

Element view(Ui& ui) {
    register_shortcuts(ui);
    const Theme& t = ui.theme();
    Game& g = game();
    if (!g.started) reset_game(ui);
    const float chance4 = std::clamp(ui.state().get_float("blk_chance4", 10.0f), 0.0f, 50.0f);
    const bool show_guides = ui.state().get_bool("blk_guides", true);
    const bool show_key = ui.state().get_bool("blk_key", true);

    Element root = div().flex_col().size_full().bg(kPaper).font_family("Inter");

    // ── Masthead ────────────────────────────────────────────────────────────
    Element top = div().flex().items_center().gap(14.0f).h(px(78.0f)).px(24.0f)
                      .w(pct(100.0f)).bg(kPaper);
    Element brand = div().flex_col().gap(2.0f).grow(1.0f).basis(px(0.0f));
    brand.child(display("BLOCKS", 34.0f, kInk, FontWeight::SemiBold, 0.95f));
    brand.child(ui::label("A small sliding puzzle in three flat colours", 11.5f, kMuted));
    top.child(brand);

    const auto stat_box = [&](const char* title, const std::string& value) {
        Element box = div().flex().items_center().gap(10.0f).px(12.0f).h(px(48.0f))
                          .bg(kPaper3).border(2.0f, kInk);
        box.child(ui::label(title, 9.5f, kMuted, FontWeight::SemiBold));
        box.child(display(value, 21.0f, kInk, FontWeight::SemiBold, 1.0f));
        return box;
    };
    top.child(stat_box("SCORE", std::to_string(g.score)));
    top.child(stat_box("BEST", std::to_string(g.best)));
    top.child(ink_btn(ui, "NEW GAME", [&ui] { reset_game(ui); }));
    root.child(top);
    root.child(ui::rule(kInk, 3.0f));

    Element body = div().flex().gap(24.0f).grow(1.0f).basis(px(0.0f)).w(pct(100.0f))
                       .min_h(px(0.0f)).p(24.0f);

    // ── Board ───────────────────────────────────────────────────────────────
    Element board_area = div().flex().items_center().justify_center()
                             .grow(1.0f).basis(px(0.0f)).h(pct(100.0f));
    // Board wraps both layers on the same 8px inner padding.
    Element board_inner = div().w(px(520.0f)).h(px(520.0f)).p(8.0f).bg(kInk).shrink(0.0f);
    Element layers = div().w(pct(100.0f)).h(pct(100.0f));
    Element bg_cells = div().absolute().left(0.0f).top(0.0f).grid().grid_cols(4).grid_rows(4)
                           .gap(4.0f).size_full();
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            bg_cells.child(div().grid_col(c).grid_row(r).size_full()
                               .bg(show_guides ? kPaper2 : kInk));
        }
    }
    layers.child(bg_cells);
    Element tile_grid = div().absolute().left(0.0f).top(0.0f).grid().grid_cols(4).grid_rows(4)
                            .gap(4.0f).size_full();
    for (const Tile& tile : g.tiles) {
        const Color tc = tile_color(tile.value);
        const Color fg = tile_text_color(tile.value);
        Element el = div().flex().items_center().justify_center()
                         .grid_col(tile.c).grid_row(tile.r).size_full().bg(tc);
        el.key("blk_tile_" + std::to_string(tile.id));
        el.layout_transition("blk_tile_" + std::to_string(tile.id), 110.0);
        el.transition("background-color 120ms ease");
        const int digits = int(std::to_string(tile.value).size());
        const float size = digits >= 4 ? 25.0f : digits == 3 ? 31.0f : 38.0f;
        el.child(display(std::to_string(tile.value), size, fg, FontWeight::SemiBold, 1.0f));
        tile_grid.child(el);
    }
    layers.child(tile_grid);
    board_inner.child(layers);
    board_area.child(board_inner);
    body.child(board_area);

    // ── Rules and controls ──────────────────────────────────────────────────
    Element side = div().flex_col().gap(16.0f).w(px(304.0f)).shrink(0.0f).h(pct(100.0f))
                       .scroll_enabled(true).scroll_key("blk_side");

    Element how = div().flex_col().gap(10.0f).w(pct(100.0f)).p(16.0f).border(2.0f, kInk);
    how.child(display("HOW TO PLAY", 17.0f, kInk, FontWeight::SemiBold));
    Element keys = div().flex().items_center().gap(6.0f);
    for (const icon::Icon* ic : {&pi::arrow_up, &pi::arrow_down, &pi::arrow_left, &pi::arrow_right}) {
        Element cap = div().flex().items_center().justify_center().size(px(36.0f), px(36.0f))
                          .bg(kPaper3).border(2.0f, kInk);
        cap.child(ui::icon_el(*ic, 16.0f, "#1B1814"));
        keys.child(cap);
    }
    keys.child(ui::label("or WASD", 11.0f, kMuted));
    how.child(keys);
    Element how_text = ui::label("Arrow keys or WASD slide every tile. Equal numbers merge into one. Reach 2048 to finish the sheet.",
                                 12.0f, kMuted, FontWeight::Regular, 1.5f);
    how.child(how_text);
    side.child(how);

    Element settings = div().flex_col().gap(10.0f).w(pct(100.0f)).p(16.0f).border(2.0f, kInk);
    settings.child(display("SHEET SETTINGS", 17.0f, kInk, FontWeight::SemiBold));
    Element chance_head = div().flex().items_center().w(pct(100.0f));
    chance_head.child(ui::label("Chance of a 4", 11.0f, kMuted));
    chance_head.child(spacer());
    chance_head.child(display(std::to_string(int(chance4)) + "%", 17.0f, kInk,
                              FontWeight::SemiBold, 1.0f));
    settings.child(chance_head);
    slider::SliderProps cs;
    cs.value = chance4;
    cs.min = 0.0f;
    cs.max = 50.0f;
    cs.step = 5.0f;
    cs.width = 258.0f;
    cs.on_change = [&ui](float v) { ui.state().set_float("blk_chance4", v); };
    settings.child(slider::build(cs, ui));
    Element guide_row = div().flex().items_center().gap(9.0f).w(pct(100.0f));
    checkbox::CheckboxProps gc;
    gc.checked = show_guides;
    gc.size = 17.0f;
    gc.radius = 0.0f;
    gc.background = show_guides ? "#1B1814" : "#F3EDE0";
    gc.border_color = "#1B1814";
    gc.check_color = "#F3EDE0";
    gc.on_change = [&ui](bool v) { ui.state().set_bool("blk_guides", v); };
    guide_row.child(checkbox::build(gc, ui));
    guide_row.child(ui::label("Show empty cells", 11.5f, kInk));
    settings.child(guide_row);
    Element key_row = div().flex().items_center().gap(9.0f).w(pct(100.0f));
    checkbox::CheckboxProps kc;
    kc.checked = show_key;
    kc.size = 17.0f;
    kc.radius = 0.0f;
    kc.background = show_key ? "#1B1814" : "#F3EDE0";
    kc.border_color = "#1B1814";
    kc.check_color = "#F3EDE0";
    kc.on_change = [&ui](bool v) { ui.state().set_bool("blk_key", v); };
    key_row.child(checkbox::build(kc, ui));
    key_row.child(ui::label("Show value key", 11.5f, kInk));
    settings.child(key_row);
    side.child(settings);

    if (show_key) {
        Element legend = div().flex_col().gap(10.0f).w(pct(100.0f)).p(16.0f).border(2.0f, kInk);
        legend.child(display("VALUE KEY", 17.0f, kInk, FontWeight::SemiBold));
        Element grid = div().grid().grid_cols(4).gap(6.0f).w(pct(100.0f));
        const int values[] = {2, 4, 8, 16, 32, 64, 128, 256};
        for (int v : values) {
            Element cell = div().flex().items_center().justify_center().h(px(38.0f))
                               .bg(tile_color(v)).border(1.0f, kInk);
            cell.child(display(std::to_string(v), v >= 128 ? 13.0f : 15.0f,
                               tile_text_color(v), FontWeight::SemiBold, 1.0f));
            grid.child(cell);
        }
        legend.child(grid);
        Element legend_note = ui::label("256, 512 and 1024 continue through deeper blues to ink.",
                                        10.5f, kMuted, FontWeight::Regular, 1.45f);
        legend.child(legend_note);
        side.child(legend);
    }
    side.child(spacer());
    Element foot = div().flex().items_center().gap(9.0f).w(pct(100.0f));
    foot.child(ui::label("Moves", 11.0f, kMuted));
    foot.child(display(std::to_string(g.moves), 18.0f, kInk, FontWeight::SemiBold, 1.0f));
    foot.child(spacer());
    foot.child(ui::label(g.over ? "Finished" : "In play", 11.0f, g.over ? kRed : kBlue,
                         FontWeight::SemiBold));
    side.child(foot);
    body.child(side);
    root.child(body);

    root.child(ui::rule(kInk, 3.0f));
    Element footer = div().flex().items_center().gap(10.0f).h(px(30.0f)).px(24.0f)
                         .w(pct(100.0f)).bg(kPaper);
    footer.child(ui::label("R restarts the sheet. Enter restarts after a finished game.", 10.5f,
                           kMuted));
    footer.child(spacer());
    footer.child(ui::label("Putty / ink / ultramarine / vermilion / yellow", 10.5f, kMuted));
    root.child(footer);

    if (overlay::open(ui, kOverOpen)) root.child(build_result_overlay(ui, false));
    if (overlay::open(ui, kWinOpen)) root.child(build_result_overlay(ui, true));
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Blocks";
    options.width = 1360;
    options.height = 860;
    options.size_limits.min_width = 1060;
    options.size_limits.min_height = 700;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/opentype/urw-base35/URWGothic-Book.otf",
        "/usr/share/fonts/opentype/urw-base35/URWGothic-Demi.otf",
    }, "Inter");
    return App::run(bamboo_app_window(), theme(), view);
}