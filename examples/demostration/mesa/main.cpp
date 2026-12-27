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

// Mesa — a quiet recipe notebook.
// Warm paper, editorial serif headings, a generated still life per recipe,
// scaled ingredients, step checklists, cook's notes and a shopping list.

#include "ui_kit.hpp"

#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/checkbox/CheckboxApi.hpp>
#include <bamboo/components/markdown/MarkdownApi.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>
#include <bamboo/components/slider/SliderApi.hpp>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace bamboo;

namespace {

constexpr float kHeroW = 900.0f;
constexpr float kHeroH = 196.0f;
const char* kShopOpen = "ms_shop_open";

const Color kPaper = rgb(0xF3EEE4);
const Color kPaper2 = rgb(0xE9E1D3);
const Color kCotton = rgb(0xFAF6EE);
const Color kInk = rgb(0x241E17);
const Color kMuted = rgb(0x7A6D5F);
const Color kRule = rgb(0xDCD1BF);
const Color kTomato = rgb(0xC14B32);
const Color kDeepTomato = rgb(0x9D3A26);

struct Ingredient {
    float qty;
    const char* unit;
    const char* name;
};

struct Recipe {
    const char* category;
    const char* title;
    const char* blurb;
    int minutes;
    int serves;
    Color main;
    Color secondary;
    Color garnish;
    std::vector<Ingredient> ingredients;
    std::vector<const char*> steps;
    const char* note;
};

const std::vector<Recipe>& recipes() {
    static const std::vector<Recipe> list = {
        {"Dinner", "Roasted tomato and white bean stew",
         "Slow-roasted tomatoes folded into creamy beans, smoked paprika and a spoon of olive oil.",
         45, 4, rgb(0xC14B32), rgb(0xE6B36A), rgb(0xF1D9B0),
         {{800, "g", "plum tomatoes"},
          {700, "g", "cooked white beans"},
          {1, "", "yellow onion"},
          {3, "", "garlic cloves"},
          {2, "tbsp", "olive oil"},
          {1, "tsp", "smoked paprika"},
          {2, "sprigs", "thyme"}},
         {"Heat the oven to 210 C. Halve the tomatoes and roast with garlic, oil and paprika for 25 minutes.",
          "Soften the onion in a wide pan, then add the beans and a splash of water.",
          "Fold in the roasted tomatoes and thyme. Simmer for 10 minutes until the juices thicken.",
          "Season with salt and finish with a thread of olive oil at the table."},
         "> [!tip] Cook's note\n> The stew thickens as it sits. Loosen leftovers with a splash of water or stock."},
        {"Baking", "Lemon and almond cake",
         "A dense, fragrant cake with a crisp almond top and a bright lemon syrup.",
         55, 8, rgb(0xD9A53C), rgb(0xC98A2E), rgb(0xF3DE9E),
         {{180, "g", "butter, softened"},
          {180, "g", "golden caster sugar"},
          {3, "", "eggs"},
          {120, "g", "ground almonds"},
          {120, "g", "plain flour"},
          {2, "", "lemons, zest and juice"},
          {40, "g", "flaked almonds"}},
         {"Heat the oven to 175 C and line a 20 cm tin.",
          "Beat butter and sugar until pale, then add the eggs one at a time.",
          "Fold in almonds, flour and lemon zest. Scatter flaked almonds on top.",
          "Bake for 40 minutes. Spoon the lemon juice over while warm."},
         "> [!tip] Cook's note\n> The cake keeps for three days wrapped in parchment, and freezes well."},
        {"Breakfast", "Charred stone fruit with honey",
         "Plums and apricots caramelised in the pan, served warm with strained yoghurt.",
         20, 4, rgb(0x8E3B5C), rgb(0xE79B54), rgb(0xF2CFA0),
         {{4, "", "ripe plums"},
          {4, "", "apricots"},
          {2, "tbsp", "honey"},
          {300, "g", "strained yoghurt"},
          {1, "tbsp", "toasted sesame"},
          {1, "pinch", "sea salt"}},
         {"Halve the fruit and remove the stones.",
          "Sear cut-side down in a hot pan until deeply caramelised, about 3 minutes.",
          "Turn, add honey and salt, and cook for 2 minutes more.",
          "Spoon over yoghurt and scatter with sesame."},
         "> [!tip] Cook's note\n> Use firm fruit so it holds its shape in the pan."},
        {"Dinner", "Mushroom and barley soup",
         "Earthy mushrooms, pearl barley and a rich, dark broth finished with sour cream.",
         50, 6, rgb(0x6C503C), rgb(0xB98A5A), rgb(0xEAD8BD),
         {{300, "g", "chestnut mushrooms"},
          {120, "g", "pearl barley"},
          {1, "", "leek"},
          {1, "L", "vegetable stock"},
          {2, "tbsp", "sour cream"},
          {1, "tsp", "dried thyme"},
          {2, "tbsp", "olive oil"}},
         {"Slice the mushrooms and sear in olive oil until golden.",
          "Add the sliced leek and thyme, cooking until soft.",
          "Stir in barley and stock. Simmer gently for 30 minutes.",
          "Season and stir through sour cream just before serving."},
         "> [!tip] Cook's note\n> Barley absorbs liquid quickly, so loosen the soup with a little stock when reheating."},
        {"Dessert", "Dark chocolate olive oil mousse",
         "A silky mousse made with dark chocolate, olive oil and a pinch of salt.",
         25, 4, rgb(0x5A3A2E), rgb(0xB87A4A), rgb(0xE6C9A5),
         {{200, "g", "dark chocolate, 70%"},
          {80, "ml", "olive oil"},
          {4, "", "eggs, separated"},
          {40, "g", "caster sugar"},
          {1, "pinch", "flaked sea salt"}},
         {"Melt the chocolate with olive oil and cool slightly.",
          "Whisk yolks into the chocolate, then fold in half the sugar.",
          "Whisk egg whites with the remaining sugar to soft peaks.",
          "Fold into the chocolate and chill for at least 2 hours."},
         "> [!tip] Cook's note\n> Serve with a spoon of creme fraiche and a little more flaky salt."},
    };
    return list;
}

Theme theme() {
    Theme t = Theme::dark();
    t.bg = kPaper;
    t.surface = kPaper2;
    t.surface_alt = kCotton;
    t.fg = kInk;
    t.fg_muted = kMuted;
    t.border = kRule;
    t.primary = kTomato;
    t.primary_fg = rgb(0xFFF6EE);
    t.danger = kDeepTomato;
    t.success = rgb(0x3F5D86);
    t.shadow_color = rgba(0x3A2A1C, 48);
    t.radius_xs = 3.0f;
    t.radius_sm = 5.0f;
    t.radius_md = 8.0f;
    t.radius_lg = 12.0f;
    t.radius_xl = 16.0f;
    t.radius_panel = 10.0f;
    t.radius_input = 6.0f;
    t.font_size = 15.0f;
    return t;
}

Element serif(std::string value, float size, Color color,
              FontWeight weight = FontWeight::Regular, float lh = 1.12f) {
    return ui::label(std::move(value), size, color, weight, lh, "Gelasio");
}

Element btn_primary(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 36.0).set("padding_x", 16.0).set("radius", 6.0)
        .set("size", 12.5).set("weight", "semibold").set("border", false)
        .set("background", "primary").set("text_color", "primary_fg");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

Element btn_outline(Ui& ui, std::string value, std::function<void()> action) {
    Props p;
    p.set("value", std::move(value)).set("compact", true).set("fit_content", true)
        .set("height", 34.0).set("padding_x", 14.0).set("radius", 6.0)
        .set("size", 12.0).set("weight", "medium").set("border", true)
        .set("border_width", 1.0).set("border_color", "border")
        .set("background", "#FAF6EE").set("text_color", "fg")
        .set("hover_background", "#EFE7DA");
    Element b = ui.components().create("button", ui, p);
    if (action) b.on_click(std::move(action));
    return b;
}

struct CanvasState {
    std::shared_ptr<canvas::Canvas2D> canvas;
    int recipe = -1;
};

CanvasState& canvas_state() {
    static CanvasState s;
    return s;
}

void draw_still_life(canvas::Canvas2D& g, const Recipe& r) {
    const float W = kHeroW;
    const float H = kHeroH;
    g.clear();
    g.reset_transform();
    g.reset_clip();
    g.set_global_alpha(1.0f);
    g.set_fill(rgb(0xEADDC9));
    g.fill_round_rect(0.0f, 0.0f, W, H, 10.0f);
    // A quiet linen weave.
    for (float y = 8.0f; y < H; y += 13.0f) {
        g.set_fill(rgba(0x4B3825, 9));
        g.fill_rect(0.0f, y, W, 1.0f);
    }
    for (float x = 12.0f; x < W; x += 22.0f) {
        g.set_fill(rgba(0x4B3825, 5));
        g.fill_rect(x, 0.0f, 1.0f, H);
    }

    // Folded napkin on the left.
    g.set_fill(rgba(0x3A2A1C, 22));
    g.fill_round_rect(58.0f, 42.0f, 214.0f, 120.0f, 8.0f);
    g.set_fill(r.main);
    g.fill_round_rect(54.0f, 36.0f, 214.0f, 120.0f, 8.0f);
    g.set_fill(mix(r.main, rgb(0x000000), 0.18f));
    g.fill_rect(70.0f, 36.0f, 6.0f, 120.0f);
    g.fill_rect(88.0f, 36.0f, 2.0f, 120.0f);
    g.set_fill(rgba(0xFFFFFF, 55));
    g.fill_rect(240.0f, 36.0f, 2.0f, 120.0f);

    // Board and bread on the right.
    g.set_fill(rgba(0x3A2A1C, 20));
    g.fill_round_rect(690.0f, 70.0f, 166.0f, 92.0f, 9.0f);
    g.set_fill(r.secondary);
    g.fill_round_rect(686.0f, 64.0f, 166.0f, 92.0f, 9.0f);
    g.set_fill(mix(r.secondary, rgb(0x000000), 0.12f));
    g.fill_round_rect(704.0f, 78.0f, 48.0f, 64.0f, 16.0f);
    g.set_fill(mix(r.secondary, rgb(0xFFFFFF), 0.28f));
    g.fill_round_rect(716.0f, 84.0f, 24.0f, 52.0f, 12.0f);
    g.set_fill(mix(r.secondary, rgb(0x000000), 0.12f));
    g.fill_round_rect(772.0f, 78.0f, 48.0f, 64.0f, 16.0f);
    g.set_fill(mix(r.secondary, rgb(0xFFFFFF), 0.28f));
    g.fill_round_rect(784.0f, 84.0f, 24.0f, 52.0f, 12.0f);

    // The bowl, seen from above at a slight angle.
    const float cx = 456.0f;
    const float cy = 112.0f;
    g.set_fill(rgba(0x3A2A1C, 34));
    g.fill_ellipse(cx + 6.0f, cy + 8.0f, 176.0f, 66.0f);
    g.set_fill(rgb(0xF6EEE1));
    g.fill_ellipse(cx, cy, 178.0f, 66.0f);
    g.set_fill(rgb(0xE8DCC8));
    g.fill_ellipse(cx, cy, 164.0f, 58.0f);
    g.set_fill(r.main);
    g.fill_ellipse(cx, cy, 148.0f, 50.0f);
    g.set_fill(mix(r.main, rgb(0x000000), 0.16f));
    g.fill_ellipse(cx, cy + 4.0f, 136.0f, 42.0f);
    g.set_fill(r.garnish);
    g.fill_ellipse(cx, cy + 4.0f, 128.0f, 37.0f);

    // Beans and tomato pieces in the soup.
    const canvas::CanvasPoint beans[] = {
        {-82.0f, -4.0f}, {-58.0f, 12.0f}, {-32.0f, -14.0f}, {-8.0f, 10.0f},
        {20.0f, -12.0f}, {46.0f, 8.0f}, {72.0f, -4.0f}, {96.0f, 10.0f},
        {-70.0f, -20.0f}, {-12.0f, -22.0f}, {42.0f, -22.0f}, {80.0f, -18.0f},
        {-40.0f, 20.0f}, {10.0f, 22.0f}, {58.0f, 20.0f},
    };
    for (const auto& b : beans) {
        g.set_fill(mix(r.garnish, rgb(0xFFFFFF), 0.42f));
        g.fill_ellipse(cx + b.x, cy + 4.0f + b.y, 10.0f, 6.0f);
        g.set_fill(rgba(0x3A2A1C, 26));
        g.fill_ellipse(cx + b.x + 1.5f, cy + 6.5f + b.y, 6.0f, 2.0f);
    }
    const canvas::CanvasPoint tomatoes[] = {
        {-96.0f, 10.0f}, {-22.0f, 2.0f}, {34.0f, 2.0f}, {104.0f, -8.0f},
    };
    for (const auto& t : tomatoes) {
        g.set_fill(mix(r.main, rgb(0xFFFFFF), 0.18f));
        g.fill_ellipse(cx + t.x, cy + t.y, 25.0f, 12.0f);
        g.set_fill(mix(r.main, rgb(0x000000), 0.12f));
        g.fill_ellipse(cx + t.x, cy + t.y + 2.0f, 17.0f, 7.0f);
        g.set_fill(rgba(0xFFFFFF, 90));
        g.fill_circle(cx + t.x - 7.0f, cy + t.y - 3.0f, 2.2f);
    }
    // Golden oil drops.
    for (int i = 0; i < 7; ++i) {
        const float a = float(i) * 0.9f;
        g.set_fill(rgba(0xE0A23A, 190));
        g.fill_circle(cx + std::cos(a) * 88.0f, cy + 5.0f + std::sin(a) * 24.0f, 2.5f);
    }

    // Steam rising in three strokes.
    g.set_stroke(rgba(0x6B5846, 78));
    g.set_line_width(2.0f);
    for (int i = 0; i < 3; ++i) {
        const float sx = cx - 70.0f + float(i) * 64.0f;
        g.begin_path();
        g.move_to(sx, 54.0f);
        g.quadratic_to(sx + 18.0f, 38.0f, sx + 4.0f, 22.0f);
        g.quadratic_to(sx - 8.0f, 10.0f, sx + 6.0f, 2.0f);
        g.stroke();
    }

    // A sprig of thyme laid on the cloth (umber, never green).
    g.set_stroke(rgba(0x5A4230, 180));
    g.set_line_width(2.0f);
    g.begin_path();
    g.move_to(92.0f, 156.0f);
    g.quadratic_to(150.0f, 142.0f, 216.0f, 150.0f);
    g.stroke();
    for (int i = 0; i < 6; ++i) {
        const float px = 112.0f + float(i) * 16.0f;
        g.set_fill(rgba(0x5A4230, 150));
        g.fill_ellipse(px, 149.0f - float(i % 2) * 2.0f, 6.0f, 2.5f);
    }
    g.request_redraw();
}

void ensure_canvas(int recipe_index) {
    CanvasState& cs = canvas_state();
    if (!cs.canvas) {
        cs.canvas = std::make_shared<canvas::Canvas2D>();
        cs.canvas->set_paint_hz(0.0f);
    }
    if (cs.recipe != recipe_index) {
        cs.recipe = recipe_index;
        draw_still_life(*cs.canvas, recipes()[size_t(recipe_index)]);
    }
}

void register_shortcuts(Ui& ui) {
    static bool registered = false;
    if (registered) return;
    registered = true;
    Ui* host = &ui;
    ui.add_global_key_handler([host](const GlobalKeyEvent& e) -> KeyResult {
        if (!e.pressed()) return {};
        if (e.ctrl() && e.key == GLFW_KEY_K) {
            host->focus_edit("ms_search");
            return {true, true};
        }
        if (e.key == GLFW_KEY_ESCAPE && overlay::open(*host, kShopOpen)) {
            overlay::hide(*host, kShopOpen);
            return {true, false};
        }
        return {};
    });
}

std::string qty_text(float qty) {
    char buf[32];
    if (std::fabs(qty - std::round(qty)) < 0.04f) {
        std::snprintf(buf, sizeof(buf), "%d", int(std::round(qty)));
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f", qty);
    }
    return buf;
}

Element ingredient_row(Ui& ui, int recipe_idx, int ing_idx, const Ingredient& ing,
                       float scale) {
    const std::string key = "ms_ing_" + std::to_string(recipe_idx) + "_" +
                            std::to_string(ing_idx);
    const bool checked = ui.state().get_bool(key, false);
    Element row = div().flex().items_center().gap(10.0f).py(6.0f).w(pct(100.0f))
                      .cursor(Cursor::Hand);
    checkbox::CheckboxProps cb;
    cb.checked = checked;
    cb.size = 16.0f;
    cb.radius = 3.0f;
    cb.background = checked ? "#C14B32" : "#FAF6EE";
    cb.border_color = checked ? "#C14B32" : "#B3A592";
    cb.check_color = "#FFF6EE";
    cb.on_change = [&ui, key](bool next) { ui.state().set_bool(key, next); };
    row.child(checkbox::build(cb, ui));
    std::string amount = qty_text(ing.qty * scale);
    if (ing.unit[0] != '\0') amount += std::string(" ") + ing.unit;
    Element qty_el = ui::label(amount, 12.0f, checked ? kMuted : kInk, FontWeight::SemiBold,
                               1.25f, "JetBrains Mono");
    qty_el.w(px(88.0f)).shrink(0.0f);
    row.child(qty_el);
    Element name = ui::label(ing.name, 13.0f, checked ? kMuted : kInk, FontWeight::Regular, 1.3f);
    name.grow(1.0f);
    if (checked) name.opacity(0.55f);
    row.child(name);
    row.on_click([&ui, key, checked] { ui.state().set_bool(key, !checked); });
    return row;
}

Element build_shop_overlay(Ui& ui, int recipe_idx, const Recipe& r, float scale) {
    const Theme& t = ui.theme();
    overlay::OverlayProps scrim;
    scrim.state_key = kShopOpen;
    scrim.opacity = 0.34f;
    scrim.background = "#2B2117";
    Element modal = overlay::build(scrim);

    Element panel = div().flex_col().gap(12.0f).w(px(430.0f)).p(24.0f)
                        .rounded(12.0f).bg(kCotton).border(1.0f, kRule);
    panel.shadow(36.0f, 14.0f, rgba(0x3A2A1C, 70));
    panel.child(serif("Shopping list", 24.0f, kInk, FontWeight::SemiBold));
    panel.child(ui::label(std::string(r.title) + ", serves " + std::to_string(int(scale * r.serves)),
                          12.0f, kMuted, FontWeight::Regular, 1.35f));
    panel.child(ui::rule(kRule));
    Element list = div().flex_col().gap(0.0f).w(pct(100.0f));
    std::string copy_text = std::string(r.title) + "\n\n";
    for (int i = 0; i < int(r.ingredients.size()); ++i) {
        const Ingredient& ing = r.ingredients[size_t(i)];
        list.child(ingredient_row(ui, recipe_idx, i, ing, scale));
        copy_text += "- " + qty_text(ing.qty * scale);
        if (ing.unit[0] != '\0') copy_text += std::string(" ") + ing.unit;
        copy_text += " " + std::string(ing.name) + "\n";
    }
    panel.child(list);
    panel.child(ui::rule(kRule));
    Element actions = div().flex().items_center().justify_between().w(pct(100.0f));
    Element copy = btn_outline(ui, "Copy list", [&ui, copy_text] {
        ui.set_clipboard_text(copy_text);
    });
    actions.child(copy);
    Element close = btn_primary(ui, "Done", [&ui] { overlay::hide(ui, kShopOpen); });
    actions.child(close);
    panel.child(actions);
    overlay::dismiss_on_outside(panel, ui, kShopOpen);
    modal.child(panel);
    return modal;
}

Element view(Ui& ui) {
    register_shortcuts(ui);
    const Theme& t = ui.theme();
    const auto& list = recipes();
    const int recipe_count = int(list.size());
    const int recipe_idx = std::clamp(ui.state().get_int("ms_recipe", 0), 0, recipe_count - 1);
    const Recipe& r = list[size_t(recipe_idx)];
    const std::string search = ui.state().get_string("ms_search", "");
    const float serves = std::clamp(ui.state().get_float("ms_serves", 4.0f), 2.0f, 8.0f);
    const float scale = serves / float(r.serves);
    ensure_canvas(recipe_idx);

    Element root = div().flex().size_full().bg(kPaper).font_family("Carlito");

    // ── Notebook index ──────────────────────────────────────────────────────
    Element side = div().flex_col().gap(0.0f).w(px(288.0f)).shrink(0.0f)
                       .h(pct(100.0f)).p(24.0f).bg(kPaper2);
    Element brand_row = div().flex().items_center().gap(8.0f).w(pct(100.0f));
    // Small flat sun mark drawn with circles, no tinted tile.
    Element mark = div().size(px(12.0f), px(12.0f)).rounded_full().bg(kTomato);
    brand_row.child(mark);
    brand_row.child(serif("Mesa", 30.0f, kInk, FontWeight::SemiBold));
    side.child(brand_row);
    side.child(ui::label("A notebook of things to cook", 12.0f, kMuted, FontWeight::Regular, 1.35f));
    side.child(div().h(px(16.0f)));

    Element search_el = ui.components().create(
        "input", ui,
        Props{}.set("name", "ms_search").set("value", search)
            .set("placeholder", "Search recipes").set("height", 34.0)
            .set("size", 12.0).set("padding_x", 10.0).set("radius", 6.0)
            .set("background", "#FAF6EE").set("border_color", "#D8CDBB")
            .set("transparent", false));
    search_el.on_text_change([&ui](const std::string& value) {
        ui.state().set_string("ms_search", value);
    });
    side.child(search_el);
    side.child(div().h(px(14.0f)));
    side.child(ui::label("Recipes", 11.0f, kMuted, FontWeight::Medium));
    side.child(div().h(px(4.0f)));

    std::string q = search;
    std::transform(q.begin(), q.end(), q.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    Element list_col = div().flex_col().gap(2.0f).grow(1.0f).basis(px(0.0f))
                           .min_h(px(0.0f)).scroll_enabled(true).scroll_key("ms_list");
    int shown = 0;
    for (int i = 0; i < recipe_count; ++i) {
        const Recipe& item = list[size_t(i)];
        std::string hay = std::string(item.title) + " " + item.category;
        std::transform(hay.begin(), hay.end(), hay.begin(),
                       [](unsigned char c) { return char(std::tolower(c)); });
        if (!q.empty() && hay.find(q) == std::string::npos) continue;
        ++shown;
        const bool selected = i == recipe_idx;
        Element row = div().flex_col().gap(2.0f).w(pct(100.0f)).p(10.0f).rounded(7.0f)
                          .bg(selected ? kCotton : colors::transparent).cursor(Cursor::Hand);
        if (selected) row.border(1.0f, kRule);
        row.child(serif(item.title, 14.5f, selected ? kTomato : kInk,
                        selected ? FontWeight::SemiBold : FontWeight::Regular, 1.22f));
        char meta[64];
        std::snprintf(meta, sizeof(meta), "%s, %d min", item.category, item.minutes);
        row.child(ui::label(meta, 10.5f, kMuted));
        Style hover = row.style();
        if (!selected) hover.bg = with_alpha(kCotton, 0.6f);
        row.hover_style(hover);
        row.on_click([&ui, i, serves, r] {
            ui.state().set_int("ms_recipe", i);
            if (int(serves) != recipes()[size_t(i)].serves) {
                // Keep the servings count when it is sensible for the new dish.
            }
            (void)r;
        });
        list_col.child(row);
    }
    if (shown == 0) {
        list_col.child(div().p(10.0f).child(ui::label("No recipes match that search.", 12.0f, kMuted)));
    }
    side.child(list_col);
    side.child(ui::rule(kRule));
    side.child(div().h(px(10.0f)));
    Element footer_note = ui::label("Five things worth cooking this week.", 11.0f, kMuted,
                                    FontWeight::Regular, 1.4f, "Gelasio");
    side.child(footer_note);
    root.child(side);

    // ── Recipe page ─────────────────────────────────────────────────────────
    Element main = div().flex_col().gap(0.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f))
                        .h(pct(100.0f)).p(28.0f).scroll_enabled(true).scroll_key("ms_main");

    Element head = div().flex().items_start().gap(12.0f).w(pct(100.0f));
    Element title_col = div().flex_col().gap(6.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
    title_col.child(ui::label(r.category, 11.0f, kTomato, FontWeight::Medium));
    title_col.child(serif(r.title, 33.0f, kInk, FontWeight::SemiBold, 1.06f));
    head.child(title_col);
    const bool fav = ui.state().get_bool("ms_fav_" + std::to_string(recipe_idx), false);
    Element fav_btn = ui::icon_btn(ui, fav ? pi::heart : pi::heart_stylistic, fav ? "Remove from favourites" : "Save to favourites",
                                   [&ui, recipe_idx, fav] {
                                       ui.state().set_bool("ms_fav_" + std::to_string(recipe_idx), !fav);
                                   },
                                   fav ? kTomato : kMuted, with_alpha(kTomato, 0.08f), 34.0f, 999.0f, 16.0f, fav,
                                   with_alpha(kTomato, 0.10f));
    head.child(fav_btn);
    main.child(head);

    Element blurb = ui::label(r.blurb, 13.5f, kMuted, FontWeight::Regular, 1.5f);
    blurb.max_w(px(620.0f));
    main.child(div().h(px(6.0f)));
    main.child(blurb);
    main.child(div().h(px(12.0f)));

    Element meta_row = div().flex().items_center().gap(12.0f).w(pct(100.0f));
    Element meta_1 = div().flex().items_center().gap(6.0f);
    meta_1.child(ui::icon_el(pi::clock, 14.0f, "fg_muted"));
    meta_1.child(ui::label(std::to_string(r.minutes) + " minutes", 11.5f, kMuted));
    meta_row.child(meta_1);
    meta_row.child(div().w(px(1.0f)).h(px(12.0f)).bg(kRule));
    meta_row.child(ui::label("Serves " + std::to_string(int(serves)), 11.5f, kMuted));
    meta_row.child(spacer());
    Element shop_btn = btn_outline(ui, "Shopping list", [&ui] { overlay::show(ui, kShopOpen); });
    meta_row.child(shop_btn);
    main.child(meta_row);
    main.child(div().h(px(14.0f)));

    // Hero still life.
    Element art_frame = div().w(px(kHeroW)).h(px(kHeroH)).rounded(10.0f).clip();
    canvas::CanvasProps cp;
    cp.width = kHeroW;
    cp.height = kHeroH;
    cp.radius = 10.0f;
    cp.canvas = canvas_state().canvas;
    Element art = canvas::build(cp);
    art_frame.child(art);
    main.child(art_frame);
    main.child(div().h(px(20.0f)));

    Element columns = div().flex().items_start().gap(36.0f).w(pct(100.0f));
    // Ingredients column.
    Element ing_col = div().flex_col().gap(0.0f).w(px(318.0f)).shrink(0.0f);
    Element ing_head = div().flex().items_baseline().justify_between().w(pct(100.0f))
                           .pb(8.0f).border(0.0f, kRule);
    ing_head.child(serif("Ingredients", 19.0f, kInk, FontWeight::SemiBold));
    ing_head.child(ui::label(std::to_string(int(serves)) + " servings", 11.0f, kMuted));
    ing_col.child(ing_head);
    ing_col.child(ui::rule(kRule));
    Element serves_row = div().flex().items_center().gap(10.0f).w(pct(100.0f)).pt(10.0f).pb(4.0f);
    serves_row.child(ui::label("Scale", 11.0f, kMuted));
    slider::SliderProps ss;
    ss.value = serves;
    ss.min = 2.0f;
    ss.max = 8.0f;
    ss.step = 1.0f;
    ss.width = 160.0f;
    ss.on_change = [&ui](float v) { ui.state().set_float("ms_serves", v); };
    serves_row.child(slider::build(ss, ui));
    ing_col.child(serves_row);
    Element ing_list = div().flex_col().gap(0.0f).w(pct(100.0f));
    for (int i = 0; i < int(r.ingredients.size()); ++i) {
        ing_list.child(ingredient_row(ui, recipe_idx, i, r.ingredients[size_t(i)], scale));
        if (i + 1 < int(r.ingredients.size())) {
            ing_list.child(div().h(px(1.0f)).w(pct(100.0f)).bg(with_alpha(kRule, 0.7f)));
        }
    }
    ing_col.child(ing_list);
    columns.child(ing_col);

    // Method column.
    Element method_col = div().flex_col().gap(0.0f).grow(1.0f).basis(px(0.0f)).min_w(px(0.0f));
    Element method_head = div().flex().items_baseline().justify_between().w(pct(100.0f)).pb(8.0f);
    method_head.child(serif("Method", 19.0f, kInk, FontWeight::SemiBold));
    method_head.child(ui::label("4 steps", 11.0f, kMuted));
    method_col.child(method_head);
    method_col.child(ui::rule(kRule));
    method_col.child(div().h(px(6.0f)));
    for (int i = 0; i < int(r.steps.size()); ++i) {
        const std::string key = "ms_step_" + std::to_string(recipe_idx) + "_" + std::to_string(i);
        const bool done = ui.state().get_bool(key, false);
        Element step = div().flex().items_start().gap(12.0f).py(7.0f).w(pct(100.0f))
                           .cursor(Cursor::Hand);
        Element num = serif(std::to_string(i + 1), 22.0f, done ? kRule : kTomato,
                            FontWeight::Regular, 1.0f);
        num.w(px(24.0f)).shrink(0.0f);
        step.child(num);
        Element txt = ui::label(r.steps[size_t(i)], 12.8f, done ? kMuted : kInk,
                                FontWeight::Regular, 1.48f);
        txt.grow(1.0f);
        if (done) txt.opacity(0.6f);
        step.child(txt);
        step.on_click([&ui, key, done] { ui.state().set_bool(key, !done); });
        method_col.child(step);
    }
    method_col.child(div().h(px(12.0f)));

    // Cook's note rendered through the Markdown component.
    markdown::ViewProps mp;
    mp.source = r.note;
    mp.key = "ms_note";
    mp.copy_button = false;
    mp.typography.size = 12.2f;
    mp.typography.line_height = 1.45f;
    mp.typography.block_gap = 4.0f;
    mp.typography.text = kInk;
    mp.typography.muted = kMuted;
    mp.typography.link = kTomato;
    mp.typography.quote_bar = kTomato;
    mp.typography.code_bg = kPaper2;
    Element note = markdown::view(ui, mp);
    Element note_box = div().p(12.0f).rounded(8.0f).bg(with_alpha(kTomato, 0.055f))
                          .border(1.0f, with_alpha(kTomato, 0.18f)).w(pct(100.0f));
    note_box.child(note);
    method_col.child(note_box);
    columns.child(method_col);
    main.child(columns);
    main.child(div().h(px(14.0f)));
    root.child(main);

    if (overlay::open(ui, kShopOpen)) root.child(build_shop_overlay(ui, recipe_idx, r, scale));
    return root;
}

} // namespace

WindowOptions bamboo_app_window() {
    WindowOptions options;
    options.title = "Mesa";
    options.width = 1280;
    options.height = 860;
    options.size_limits.min_width = 960;
    options.size_limits.min_height = 620;
    return options;
}

int main() {
    ui::register_fonts({
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Regular.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Medium.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-SemiBold.ttf",
        "/usr/share/fonts/truetype/gelasio-zorin-os/Gelasio-Bold.ttf",
        "/usr/share/fonts/truetype/crosextra/Carlito-Regular.ttf",
        "/usr/share/fonts/truetype/crosextra/Carlito-Bold.ttf",
        "/usr/share/fonts/truetype/crosextra/Carlito-Italic.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Regular.ttf",
        "/usr/share/fonts/truetype/jetbrains-mono-zorin-os/JetBrainsMono-Medium.ttf",
    }, "Carlito");
    return App::run(bamboo_app_window(), theme(), view);
}