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

#include "view.hpp"

#include <bamboo/core/keyboard.hpp>
#include <bamboo/ui/cursor.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace bamboo;

namespace snake_example {
namespace {

constexpr int kCols = 24;
constexpr int kRows = 20;
constexpr float kCell = 26.0f;
constexpr float kBoardW = kCols * kCell;
constexpr float kBoardH = kRows * kCell;

struct Cell {
    int x = 0;
    int y = 0;
};

struct Game {
    std::deque<Cell> body;
    Cell food{};
    int dx = 1;
    int dy = 0;
    std::deque<std::pair<int, int>> turns;
    int score = 0;
    int best = 0;
    uint32_t rng = 0x9E3779B9u;
    uint32_t match = 1;
    bool paused = false;
    bool game_over = false;
    bool won = false;
    bool tick_armed = false;
    uint64_t timer_id = 0;
    uint64_t generation = 1;
};

Game& game() {
    static Game g;
    return g;
}

bool body_contains(const std::deque<Cell>& body, int x, int y) {
    for (const Cell& c : body) {
        if (c.x == x && c.y == y) return true;
    }
    return false;
}

uint32_t next_random(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void spawn_food(Game& g) {
    std::vector<Cell> free_cells;
    free_cells.reserve(size_t(kCols * kRows));
    for (int y = 0; y < kRows; ++y) {
        for (int x = 0; x < kCols; ++x) {
            if (!body_contains(g.body, x, y)) free_cells.push_back({x, y});
        }
    }
    if (free_cells.empty()) {
        g.won = true;
        g.game_over = true;
        return;
    }
    const uint32_t pick = next_random(g.rng) % uint32_t(free_cells.size());
    g.food = free_cells[pick];
}

void reset_state(Game& g) {
    g.body = {{12, 10}, {11, 10}, {10, 10}, {9, 10}};
    g.dx = 1;
    g.dy = 0;
    g.turns.clear();
    g.score = 0;
    g.paused = false;
    g.game_over = false;
    g.won = false;
    g.tick_armed = false;
    g.rng = 0xC0FFEEu + g.match * 2654435761u;
    if (g.rng == 0) g.rng = 0x9E3779B9u;
    ++g.match;
    spawn_food(g);
}

void queue_turn(Game& g, int nx, int ny) {
    if (g.game_over) return;
    if (g.turns.size() >= 2) return;
    const auto [lx, ly] = g.turns.empty() ? std::pair<int, int>{g.dx, g.dy}
                                          : g.turns.back();
    if ((nx == -lx && ny == -ly) || (nx == lx && ny == ly)) return;
    g.turns.emplace_back(nx, ny);
}

float tick_interval(const Game& g) {
    const int level = 1 + g.score / 4;
    return std::max(0.065f, 0.135f - float(level - 1) * 0.0075f);
}

void finish_game(Game& g) {
    g.game_over = true;
    g.best = std::max(g.best, g.score);
}

void step_game(Game& g) {
    if (g.game_over || g.paused) return;
    if (!g.turns.empty()) {
        const auto [nx, ny] = g.turns.front();
        g.turns.pop_front();
        g.dx = nx;
        g.dy = ny;
    }
    const Cell head = g.body.front();
    const Cell next{head.x + g.dx, head.y + g.dy};
    if (next.x < 0 || next.x >= kCols || next.y < 0 || next.y >= kRows) {
        finish_game(g);
        return;
    }
    const bool eating = next.x == g.food.x && next.y == g.food.y;
    const int check_len = eating ? int(g.body.size()) : int(g.body.size()) - 1;
    for (int i = 0; i < check_len; ++i) {
        if (g.body[size_t(i)].x == next.x && g.body[size_t(i)].y == next.y) {
            finish_game(g);
            return;
        }
    }
    g.body.push_front(next);
    if (eating) {
        ++g.score;
        g.best = std::max(g.best, g.score);
        spawn_food(g);
    } else {
        g.body.pop_back();
    }
}

void cancel_timer(Ui& ui, Game& g) {
    if (g.timer_id != 0) {
        ui.cancel_scheduled(g.timer_id);
        g.timer_id = 0;
    }
    g.tick_armed = false;
    ++g.generation;
}

void reset_game(Ui& ui) {
    Game& g = game();
    cancel_timer(ui, g);
    reset_state(g);
    ui.request_repaint();
}

void toggle_pause(Ui& ui) {
    Game& g = game();
    if (g.game_over) return;
    if (g.paused) {
        g.paused = false;
        ++g.generation;
    } else {
        cancel_timer(ui, g);
        g.paused = true;
    }
    ui.request_repaint();
}

void arm_tick(Ui& ui) {
    Game& g = game();
    if (g.tick_armed || g.paused || g.game_over) return;
    g.tick_armed = true;
    const uint64_t generation = g.generation;
    g.timer_id = ui.schedule_after(tick_interval(g), [&ui, generation]() {
        Game& state = game();
        if (generation != state.generation) return;
        state.tick_armed = false;
        state.timer_id = 0;
        if (state.paused || state.game_over) return;
        step_game(state);
        ui.request_repaint();
    });
}

Element label(const std::string& value, float size, Color color,
              FontWeight weight = FontWeight::Regular, float spacing = 0.0f) {
    Element node = text(value);
    node.text_size(size).text_color(color).font_weight(weight).text_selectable(false);
    if (spacing != 0.0f) node.letter_spacing(spacing);
    return node;
}

Element keycap(const std::string& value, const Theme& t) {
    Element cap = div().flex().items_center().justify_center()
                      .px(7.0f).h(px(22.0f)).rounded(6.0f)
                      .bg(t.surface_alt).border(1.0f, rgba(0xFFFFFF, 22));
    cap.child(label(value, 9.5f, t.fg, FontWeight::SemiBold));
    return cap;
}

Element control_row(const std::string& keys, const std::string& action,
                    const Theme& t) {
    Element row = div().flex().items_center().justify_between().gap(8.0f);
    row.child(keycap(keys, t));
    row.child(label(action, 11.0f, t.fg_muted));
    return row;
}

Element action_button(const std::string& caption, Color bg, Color fg,
                      bool enabled, std::function<void()> on_click) {
    Element btn = div().flex().items_center().justify_center()
                      .h(px(36.0f)).grow(1.0f).basis(px(0.0f)).rounded(10.0f)
                      .bg(bg);
    btn.child(label(caption, 11.5f, fg, FontWeight::SemiBold));
    if (!enabled) {
        btn.opacity(0.45f);
        return btn;
    }
    Style hover = btn.style();
    hover.bg = mix(bg, colors::white, 0.08f);
    btn.hover_style(hover);
    btn.cursor(Cursor::Hand).disable_cursor(Cursor::IBeam);
    btn.on_click(std::move(on_click));
    return btn;
}

Element build_board(Ui& ui, const Game& g, const Theme& t) {
    const Color board_bg = rgb(0x05090D);
    const Color board_line = rgba(0xFFFFFF, 7);
    const Color head_c = t.success;
    const Color body_c = t.primary;
    const Color tail_c = rgb(0x166534);
    const Color eye_c = rgb(0x06130B);

    Element card = div().flex().items_center().justify_center().p(13.0f)
                       .rounded(22.0f).bg(t.surface)
                       .border(1.0f, with_alpha(t.primary, 0.20f))
                       .shadow(34.0f, 16.0f, rgba(0x000000, 165));
    Element field = div().w(px(kBoardW)).h(px(kBoardH))
                        .rounded(14.0f).bg(board_bg).clip();

    // Checkerboard drawn as one batched paint call on the field node.
    std::vector<RectPaint> tiles;
    tiles.reserve(size_t(kCols * kRows / 2));
    for (int y = 0; y < kRows; ++y) {
        for (int x = 0; x < kCols; ++x) {
            if (((x + y) & 1) == 0) {
                tiles.push_back(RectPaint{
                    Rect{float(x) * kCell, float(y) * kCell, kCell, kCell},
                    board_line});
            }
        }
    }
    field.paint_rects(std::move(tiles));

    // Food: glowing piece with a tiny highlight.
    const float food_inset = 5.0f;
    Element food = div().absolute()
                       .left(float(g.food.x) * kCell + food_inset)
                       .top(float(g.food.y) * kCell + food_inset)
                       .size(px(kCell - food_inset * 2.0f),
                             px(kCell - food_inset * 2.0f))
                       .rounded_full()
                       .bg_gradient(rgb(0xFFE08A), t.danger, 35.0f);
    food.child(div().absolute().left(4.0f).top(3.5f)
                   .size(px(4.5f), px(4.5f)).rounded_full()
                   .bg(rgba(0xFFFFFF, 190)));
    field.child(food);

    // Snake from tail to head so the head paints on top.
    const int length = int(g.body.size());
    for (int i = length - 1; i >= 0; --i) {
        const Cell c = g.body[size_t(i)];
        const float ratio = length > 1 ? float(i) / float(length - 1) : 0.0f;
        const bool is_head = i == 0;
        const float inset = is_head ? 2.0f : 3.0f;
        const float inner = kCell - inset * 2.0f;
        Color color = is_head ? head_c : mix(body_c, tail_c, ratio * 0.82f);
        Element segment = div().absolute()
                              .left(float(c.x) * kCell + inset)
                              .top(float(c.y) * kCell + inset)
                              .size(px(inner), px(inner))
                              .rounded(is_head ? 9.0f : 8.0f)
                              .bg(color);
        if (is_head) {
            const float eye = 4.0f;
            if (g.dx > 0) {
                segment.child(div().absolute().left(inner - eye - 3.5f).top(4.5f)
                                  .size(px(eye), px(eye)).rounded_full().bg(eye_c));
                segment.child(div().absolute().left(inner - eye - 3.5f).top(inner - eye - 4.5f)
                                  .size(px(eye), px(eye)).rounded_full().bg(eye_c));
            } else if (g.dx < 0) {
                segment.child(div().absolute().left(3.5f).top(4.5f)
                                  .size(px(eye), px(eye)).rounded_full().bg(eye_c));
                segment.child(div().absolute().left(3.5f).top(inner - eye - 4.5f)
                                  .size(px(eye), px(eye)).rounded_full().bg(eye_c));
            } else if (g.dy < 0) {
                segment.child(div().absolute().left(4.5f).top(3.5f)
                                  .size(px(eye), px(eye)).rounded_full().bg(eye_c));
                segment.child(div().absolute().left(inner - eye - 4.5f).top(3.5f)
                                  .size(px(eye), px(eye)).rounded_full().bg(eye_c));
            } else {
                segment.child(div().absolute().left(4.5f).top(inner - eye - 3.5f)
                                  .size(px(eye), px(eye)).rounded_full().bg(eye_c));
                segment.child(div().absolute().left(inner - eye - 4.5f).top(inner - eye - 3.5f)
                                  .size(px(eye), px(eye)).rounded_full().bg(eye_c));
            }
        }
        field.child(segment);
    }

    if (g.paused || g.game_over) {
        const Color title_c = g.game_over ? t.danger : t.primary;
        const std::string title = g.game_over ? (g.won ? "¡TABLERO COMPLETO!" : "GAME OVER")
                                               : "PAUSA";
        Element veil = div().absolute().left(0.0f).top(0.0f).size_full()
                           .flex_col().items_center().justify_center().gap(8.0f)
                           .bg(rgba(0x04070A, 195)).rounded(14.0f);
        veil.child(label(title, g.game_over ? 25.0f : 30.0f, title_c,
                         FontWeight::Bold, 1.2f));
        if (g.game_over) {
            veil.child(label("Puntuación: " + std::to_string(g.score), 14.0f,
                             t.fg, FontWeight::SemiBold));
        }
        veil.child(label(g.game_over ? "Enter o R para reiniciar"
                                     : "Espacio para continuar",
                         11.5f, t.fg_muted));
        veil.cursor(Cursor::Hand);
        veil.on_click([&ui]() {
            if (game().game_over) reset_game(ui);
            else toggle_pause(ui);
        });
        field.child(veil);
    }

    card.child(field);
    return card;
}

} // namespace

Element build(Ui& ui) {
    const Theme& t = ui.theme();
    Game& g = game();
    if (g.match == 1 && g.body.empty()) {
        reset_state(g);
    }
    if (!ui.surface_focused("snake.root")) ui.request_focus("snake.root");
    arm_tick(ui);

    Element root = div().flex_col().size_full().p(24.0f).gap(16.0f)
                       .bg_gradient(rgb(0x070B10), rgb(0x0C151D), 90.0f)
                       .cursor(Cursor::Arrow);
    root.focusable(true).key("snake.root");
    root.on_key([&ui](int key, int action, int /*mods*/) -> bool {
        const bool press = action == GLFW_PRESS;
        Game& state = game();
        switch (key) {
            case GLFW_KEY_UP:
            case GLFW_KEY_W:
                if (press) queue_turn(state, 0, -1);
                return true;
            case GLFW_KEY_DOWN:
            case GLFW_KEY_S:
                if (press) queue_turn(state, 0, 1);
                return true;
            case GLFW_KEY_LEFT:
            case GLFW_KEY_A:
                if (press) queue_turn(state, -1, 0);
                return true;
            case GLFW_KEY_RIGHT:
            case GLFW_KEY_D:
                if (press) queue_turn(state, 1, 0);
                return true;
            case GLFW_KEY_SPACE:
                if (press) toggle_pause(ui);
                return true;
            case GLFW_KEY_R:
                if (press) reset_game(ui);
                return true;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER:
                if (press && state.game_over) reset_game(ui);
                return true;
            default:
                return false;
        }
    });

    // Header.
    Element header = div().flex().items_center().justify_between().w(pct(100.0f));
    Element brand = div().flex().items_center().gap(12.0f);
    Element mark = div().flex().items_center().justify_center()
                       .size(px(40.0f), px(40.0f)).rounded(12.0f)
                       .bg_gradient(t.success, rgb(0x16A34A), 135.0f);
    mark.child(label("S", 21.0f, t.primary_fg, FontWeight::Bold));
    brand.child(mark);
    Element brand_col = div().flex_col().gap(1.0f);
    Element brand_row = div().flex().items_center().gap(8.0f);
    brand_row.child(label("SNAKE", 24.0f, t.fg, FontWeight::Bold, 1.6f));
    Element badge = div().px(7.0f).py(2.0f).rounded(6.0f)
                        .bg(with_alpha(t.primary, 0.14f));
    badge.child(label("BAMBOUI", 8.5f, t.primary, FontWeight::SemiBold, 0.8f));
    brand_row.child(badge);
    brand_col.child(brand_row);
    brand_col.child(label("Come, crecé y no choques · render GPU en vivo",
                          11.0f, t.fg_muted));
    brand.child(brand_col);
    header.child(brand);

    Element header_hint = div().flex().items_center().gap(8.0f)
                              .px(12.0f).py(7.0f).rounded(10.0f)
                              .bg(with_alpha(t.surface, 0.72f))
                              .border(1.0f, with_alpha(t.border, 0.8f));
    header_hint.child(keycap("↑ ↓ ← →", t));
    header_hint.child(label("moverte", 10.5f, t.fg_muted));
    header_hint.child(div().w(px(1.0f)).h(px(14.0f)).bg(t.border));
    header_hint.child(keycap("Espacio", t));
    header_hint.child(label("pausa", 10.5f, t.fg_muted));
    header.child(header_hint);
    root.child(header);

    // Main play area.
    Element main = div().flex().items_center().justify_center().gap(22.0f)
                        .w(pct(100.0f)).grow(1.0f).basis(px(0.0f));

    Element side = div().flex_col().w(px(252.0f)).shrink(0.0f).gap(13.0f);

    // Score card.
    Element score_card = div().flex_col().gap(8.0f).p(18.0f).rounded(18.0f)
                              .bg(t.surface)
                              .border(1.0f, with_alpha(t.border, 0.9f))
                              .shadow(26.0f, 12.0f, rgba(0x000000, 130));
    score_card.child(label("PUNTUACIÓN", 9.5f, t.fg_muted, FontWeight::SemiBold, 1.4f));
    score_card.child(label(std::to_string(g.score), 46.0f, g.game_over ? t.danger : t.fg,
                           FontWeight::Bold));
    Element stats = div().flex().gap(8.0f);
    auto stat_tile = [&](const std::string& title, const std::string& value) {
        Element tile = div().flex_col().gap(2.0f).grow(1.0f).basis(px(0.0f))
                           .p(9.0f).rounded(10.0f).bg(t.surface_alt);
        tile.child(label(title, 8.5f, t.fg_muted, FontWeight::SemiBold, 0.8f));
        tile.child(label(value, 15.0f, t.fg, FontWeight::SemiBold));
        return tile;
    };
    stats.child(stat_tile("RÉCORD", std::to_string(g.best)));
    stats.child(stat_tile("NIVEL", std::to_string(1 + g.score / 4)));
    score_card.child(stats);
    side.child(score_card);

    // Status + actions.
    Element status_card = div().flex_col().gap(11.0f).p(14.0f).rounded(16.0f)
                              .bg(t.surface).border(1.0f, with_alpha(t.border, 0.9f));
    const Color status_c = g.game_over ? t.danger : (g.paused ? rgb(0xFBBF24) : t.primary);
    const std::string status_text = g.game_over
                                        ? (g.won ? "¡Completado!" : "Fin de la partida")
                                        : (g.paused ? "En pausa" : "En juego");
    Element status_row = div().flex().items_center().gap(9.0f);
    status_row.child(div().size(px(9.0f), px(9.0f)).rounded_full().bg(status_c));
    status_row.child(label(status_text, 12.0f, t.fg, FontWeight::SemiBold));
    status_card.child(status_row);
    Element actions = div().flex().gap(8.0f);
    actions.child(action_button(g.game_over ? "Reiniciar" : (g.paused ? "Continuar" : "Pausa"),
                                g.paused || g.game_over ? t.primary : t.surface_alt,
                                g.paused || g.game_over ? t.primary_fg : t.fg,
                                true, [&ui]() {
                                    Game& state = game();
                                    if (state.game_over) reset_game(ui);
                                    else toggle_pause(ui);
                                }));
    actions.child(action_button("Reiniciar", t.surface_alt, t.fg, true,
                                [&ui]() { reset_game(ui); }));
    status_card.child(actions);
    side.child(status_card);

    // Controls card.
    Element controls = div().flex_col().gap(9.0f).p(16.0f).rounded(16.0f)
                           .bg(t.surface).border(1.0f, with_alpha(t.border, 0.9f));
    controls.child(label("CONTROLES", 9.5f, t.fg_muted, FontWeight::SemiBold, 1.4f));
    controls.child(control_row("Flechas / WASD", "Mover", t));
    controls.child(control_row("Espacio", "Pausa / continuar", t));
    controls.child(control_row("R", "Reiniciar", t));
    controls.child(control_row("Enter", "Reiniciar al terminar", t));
    Element tip = label("Cada 4 manzanas sube la velocidad. La serpiente no puede "
                        "salir del tablero ni tocarse a sí misma.",
                        10.5f, t.fg_muted);
    tip.leading(1.45f);
    controls.child(tip);
    side.child(controls);

    main.child(build_board(ui, g, t));
    main.child(side);
    root.child(main);

    // Bottom status bar.
    Element footer = div().flex().items_center().justify_between().w(pct(100.0f));
    Element footer_left = div().flex().items_center().gap(7.0f);
    footer_left.child(div().size(px(7.0f), px(7.0f)).rounded_full()
                          .bg(g.paused ? rgb(0xFBBF24) : (g.game_over ? t.danger : t.primary)));
    footer_left.child(label(g.game_over ? "Partida terminada" : (g.paused ? "Pausa" : "Tick activo"),
                            10.5f, t.fg_muted));
    footer.child(footer_left);
    footer.child(label("BamboUI · ejemplo/juego con APIs públicas", 10.0f, t.fg_muted));
    root.child(footer);

    return root;
}

} // namespace snake_example
