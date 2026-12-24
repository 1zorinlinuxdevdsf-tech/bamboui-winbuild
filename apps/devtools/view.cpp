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

// The inspector's own UI. It is an ordinary BamboUI app: a header with tabs,
// a tree of what the app laid out, a canvas that draws the real rectangles, and
// a console that mirrors the app's logs. Nothing here reaches into the app's
// memory; it only reads the snapshots the core published.

#include "view.hpp"

#include "client.hpp"
#include "devtools/labels.hpp"

#include <bamboo/components/shapes/ShapesApi.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

using namespace bamboo;

namespace devtools_app {

namespace protocol = bamboo::devtools::protocol;
namespace labels = bamboo::devtools::labels;

namespace {

protocol::DevSnapshot g_snapshot{};
std::vector<protocol::DevLog> g_logs{};
int g_depth_cap = 24;
constexpr float kCanvasShapeMinSize = 1.0f;
constexpr float kCanvasShapeRadius = 1.0f;
constexpr float kCanvasStrokeSelected = 2.0f;
constexpr float kCanvasStrokeHovered = 1.4f;
constexpr float kCanvasStrokeNormal = 1.0f;
constexpr float kCanvasStrokeOverflow = 1.6f;

void poll(Ui& ui) {
    if (client().poll(g_snapshot, g_logs)) ui.request_repaint();
    // Nothing wakes the window when the app publishes a new frame, so the view
    // asks for one poll ahead: cheap (a flag and a timer) and it stops the
    // moment the window closes.
    if (!ui.state().get_bool("poll_pending")) {
        ui.state().set_bool("poll_pending", true);
        ui.schedule_after(0.1f, [&ui] {
            ui.state().set_bool("poll_pending", false);
            ui.request_repaint();
        });
    }
}

std::string clip_text(std::string_view text, size_t limit) {
    std::string out(text.substr(0, limit));
    for (char& c : out) {
        if (c == '\n' || c == '\t' || c == '\r') c = ' ';
    }
    if (text.size() > limit) out += "…";
    return out;
}

std::string label_for(const protocol::DevNode& node) {
    if (node.kind == 1) return clip_text(node.text, 34);
    if (!node.key.empty()) return clip_text(node.key, 30);
    return clip_text(node.text, 30);
}

int depth_of(const std::vector<protocol::DevNode>& nodes, int index) {
    int depth = 0;
    int parent = nodes[size_t(index)].parent;
    while (parent >= 0 && parent != nodes[size_t(index)].id && depth < g_depth_cap) {
        if (size_t(parent) >= nodes.size()) break;
        parent = nodes[size_t(parent)].parent;
        ++depth;
    }
    return depth;
}

std::string hex_of(Color c) {
    char buffer[10];
    std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X", c.r, c.g, c.b);
    return buffer;
}

std::string dims(float value) { return std::to_string(int(std::lround(value))); }

const protocol::DevNode* find_node(const protocol::DevSnapshot& snapshot, int id) {
    if (id < 0) return nullptr;
    for (const protocol::DevNode& node : snapshot.nodes) {
        if (node.id == id) return &node;
    }
    return nullptr;
}

std::string describe_node(const protocol::DevNode& node) {
    std::string out = "#" + std::to_string(node.id);
    if (!node.key.empty()) out += " " + clip_text(node.key, 24);
    out += "  " + dims(node.w) + "×" + dims(node.h);
    out += "  en " + dims(node.x) + "," + dims(node.y);
    out += "  gap " + dims(node.gap);
    out += "  pad " + dims(node.pad);
    if (!node.text.empty()) out += "  \"" + clip_text(node.text, 24) + "\"";
    if (node.overflow) {
        out += "  " + std::string(labels::kOverflowLabel) + " +" +
               dims(node.overflow_px) + std::string(labels::kOverflowSuffix);
    }
    return out;
}

Element tab_button(Ui& ui, const Theme& t, const char* label, int tab, int active) {
    Element button = ui.components().create(
        "button", ui,
        Props{}
            .set("value", label)
            .set("height", 32.0)
            .set("size", 13.0)
            .set("padding_x", 14.0)
            .set("border", false)
            .set("radius", 8.0)
            .set("background", tab == active ? hex_of(t.surface_alt) : "")
            .set("text_color", tab == active ? hex_of(t.fg) : ""));
    button.on_click([&ui, tab] {
        ui.state().set_int("tab", tab);
        ui.request_repaint();
    });
    return button;
}

// The browser's arrow: arms the picker in the app and stays lit while it is on.
Element pick_button(Ui& ui, const Theme& t, bool picking) {
    Element button = ui.components().create(
        "button", ui,
        Props{}
            .set("value", picking ? "Seleccionando…" : "Seleccionar")
            .set("height", 32.0)
            .set("size", 13.0)
            .set("padding_x", 14.0)
            .set("border", false)
            .set("radius", 8.0)
            .set("background", hex_of(picking ? t.primary : t.surface_alt))
            .set("text_color", hex_of(picking ? t.primary_fg : t.fg)));
    button.on_click([&ui, picking] {
        const bool next = !picking;
        // Optimistic locally, then the app confirms with its own pick echo.
        client().set_picking(next);
        client().send(next ? "pick\tmode=1\n" : "pick\tmode=0\n");
        ui.request_repaint();
    });
    return button;
}

Element overlay_button(Ui& ui, const Theme& t, bool overlay) {
    Element button = ui.components().create(
        "button", ui,
        Props{}
            .set("value", std::string(labels::kLayoutOverlayButton))
            .set("height", 32.0)
            .set("size", 13.0)
            .set("padding_x", 14.0)
            .set("border", false)
            .set("radius", 8.0)
            .set("background", hex_of(overlay ? t.primary : t.surface_alt))
            .set("text_color", hex_of(overlay ? t.primary_fg : t.fg)));
    button.on_click([&ui, overlay] {
        const bool next = !overlay;
        client().set_layout_overlay(next);
        client().send(next ? "overlay\tmode=1\n" : "overlay\tmode=0\n");
        ui.request_repaint();
    });
    return button;
}

// ── inspector ──────────────────────────────────────────────────────────────

Element tree_panel(Ui& ui, const Theme& t, const protocol::DevSnapshot& snapshot, int selected,
                   int hovered) {
    // No fixed width and no border: the split bar next to this panel owns the
    // split, and the surface itself is what separates the panels.
    Element panel = div()
                        .flex_col()
                        .gap(6.0f)
                        .grow(0.34f)
                        .min_w(px(170.0f))
                        .p(10.0f)
                        .bg(t.surface)
                        .rounded(10.0f);

    Element caption = ui.components().create(
        "text", ui,
        Props{}
            .set("value", "Elementos · " + std::to_string(snapshot.nodes.size()))
            .set("size", 11.0));
    caption.text_color(t.fg_muted);
    panel.child(caption);

    Element list = ui.components().create(
        "scroll", ui,
        Props{}
            .set("height", std::max(160.0, double(ui.height() - 190.0)))
            .set("gap", 1.0)
            .set("scroll_axis", "both")
            .set("scroll_key", "tree"));
    // Rows keep their natural width, so a long label widens the list and the
    // panel's horizontal bar can reach the rest of it instead of clipping it.
    list.items_start();

    if (!snapshot.valid) {
        Element waiting = ui.components().create(
            "text", ui,
            Props{}.set("value", "Esperando a la app…").set("size", 12.0));
        waiting.text_color(t.fg_muted);
        list.child(waiting);
    }

    // Deep trees are still worth inspecting, but a thousand rows cost more than
    // they show; the cap keeps the panel responsive on a pathological frame.
    const size_t limit = std::min<size_t>(snapshot.nodes.size(), 400);
    for (size_t i = 0; i < limit; ++i) {
        const protocol::DevNode& node = snapshot.nodes[i];
        // Deep trees would indent the label off the panel: the browser stops
        // indenting once the nesting is read, and so does this list.
        const int depth = std::min(depth_of(snapshot.nodes, int(i)), 8);
        const bool is_selected = node.id == selected;
        const bool is_hovered = node.id == hovered;

        Element row = div()
                          .flex()
                          .items_center()
                          .gap(6.0f)
                          .min_w(pct(100.0f))
                          .py(3.0f)
                          .pl(6.0f + float(depth) * 12.0f)
                          .pr(6.0f)
                          .rounded(4.0f)
                          .bg(is_selected ? with_alpha(t.primary, 0.3f)
                                          : (is_hovered ? t.surface_alt
                                                        : colors::transparent));
        const int id = node.id;
        row.on_click([&ui, id] {
            ui.state().set_int("select", id);
            // The app draws the selection too, so a click here also selects it
            // there.
            client().send("sel\tid=" + std::to_string(id) + "\n");
            ui.request_repaint();
        });

        Element tag = ui.components().create(
            "text", ui,
            Props{}
                .set("value", node.kind == 1 ? "T" : (node.shape != 0 ? "◆" : "▢"))
                .set("size", 11.0));
        tag.text_color(node.kind == 1 ? t.primary : t.fg_muted);
        row.child(tag);
        if (node.overflow) {
            Element flag = ui.components().create(
                "text", ui,
                Props{}
                    .set("value", std::string(labels::kOverflowMarker))
                    .set("size", 11.0)
                    .set("markdown", false));
            flag.text_color(t.danger);
            row.child(flag);
        }

        std::string label = label_for(node);
        if (label.empty()) label = "#" + std::to_string(node.id);
        Element name = ui.components().create(
            "text", ui,
            Props{}
                .set("value", label)
                .set("size", 12.0)
                .set("markdown", false)
                // One line, never a column of single characters. Long labels
                // are read by scrolling sideways, not by cutting them short.
                .set("wrap", "nowrap"));
        name.text_color(node.kind == 1 ? t.fg : t.fg_muted);
        row.child(name);

        list.child(row);
    }
    panel.child(list);
    return panel;
}

Element canvas_panel(Ui& ui, const Theme& t, const protocol::DevSnapshot& snapshot, int selected,
                     int hovered) {
    Element panel = div()
                        .flex_col()
                        .gap(6.0f)
                        .grow()
                        .p(10.0f)
                        .bg(t.surface)
                        .rounded(10.0f);

    const float app_w = snapshot.w > 1.0f ? snapshot.w : 900.0f;
    const float app_h = snapshot.h > 1.0f ? snapshot.h : 600.0f;
    std::string caption_text = "Layout · " + std::to_string(int(std::lround(app_w))) +
                               "×" + std::to_string(int(std::lround(app_h))) + " · " +
                               std::to_string(snapshot.nodes.size()) + " nodos";
    if (!snapshot.update.empty()) caption_text += " · update=" + snapshot.update;
    int overflow_count = 0;
    const size_t count_limit = std::min<size_t>(snapshot.nodes.size(), 400);
    for (size_t i = 0; i < count_limit; ++i) {
        if (snapshot.nodes[i].overflow) ++overflow_count;
    }
    if (overflow_count > 0) {
        caption_text += " · " + std::to_string(overflow_count) + " " +
                        std::string(labels::kOverflowLabel);
    }
    if (const protocol::DevNode* node = find_node(snapshot, selected)) {
        caption_text += "   ·   " + describe_node(*node);
    }
    Element caption = ui.components().create(
        "text", ui,
        Props{}.set("value", caption_text).set("size", 11.0).set("markdown", false));
    caption.text_color(t.fg_muted);
    panel.child(caption);

    // The canvas keeps the app's aspect ratio inside whatever room the window
    // gives it, so a rectangle here is the rectangle the app painted.
    const float available_w = std::max(240.0f, ui.width() - 404.0f);
    const float available_h = std::max(200.0f, ui.height() - 196.0f);
    const float fit = std::min(available_w / app_w, available_h / app_h);
    const float canvas_w = app_w * fit;
    const float canvas_h = app_h * fit;

    Element canvas = div()
                         .w(px(canvas_w))
                         .h(px(canvas_h))
                         .bg(t.bg)
                         .rounded(8.0f)
                         .clip();
    panel.child(canvas);

    if (!snapshot.valid) return panel;

    const size_t limit = std::min<size_t>(snapshot.nodes.size(), 400);
    for (size_t i = 0; i < limit; ++i) {
        const protocol::DevNode& node = snapshot.nodes[i];
        if (node.w <= 0.0f || node.h <= 0.0f) continue;
        if (node.id == 0) continue; // the root is the canvas itself

        shapes::ShapesProps outline;
        outline.shape = shapes::Shape::Rect;
        outline.width = std::max(kCanvasShapeMinSize, node.w * fit);
        outline.height = std::max(kCanvasShapeMinSize, node.h * fit);
        outline.radius = kCanvasShapeRadius;
        outline.fill = node.shape != 0 ? "surface_alt" : "none";
        const bool is_selected = node.id == selected;
        const bool is_hovered = node.id == hovered;
        const bool is_overflow = node.overflow != 0;
        outline.thickness = is_selected
                                ? kCanvasStrokeSelected
                                : (is_hovered ? kCanvasStrokeHovered
                                              : (is_overflow ? kCanvasStrokeOverflow
                                                             : kCanvasStrokeNormal));
        outline.stroke = is_selected || is_hovered
                             ? "primary"
                             : (is_overflow ? "danger" : "border");

        Element box = shapes::build(outline)
                          .absolute()
                          .left(node.x * fit)
                          .top(node.y * fit);
        canvas.child(box);
    }
    return panel;
}

// ── console ────────────────────────────────────────────────────────────────

Element console_panel(Ui& ui, const Theme& t) {
    Element panel = div()
                        .flex_col()
                        .gap(6.0f)
                        .grow()
                        .p(10.0f)
                        .bg(t.surface)
                        .rounded(10.0f);

    Element caption = ui.components().create(
        "text", ui,
        Props{}.set("value", "Consola · " + std::to_string(g_logs.size()) + " líneas")
            .set("size", 11.0));
    caption.text_color(t.fg_muted);
    panel.child(caption);

    Element list = ui.components().create(
        "scroll", ui,
        Props{}
            .set("height", std::max(160.0, double(ui.height() - 190.0)))
            .set("gap", 2.0)
            .set("scroll_key", "console"));

    if (g_logs.empty()) {
        Element empty = ui.components().create(
            "text", ui,
            Props{}.set("value", "Sin salida todavía.").set("size", 12.0));
        empty.text_color(t.fg_muted);
        list.child(empty);
    }

    for (const protocol::DevLog& log : g_logs) {
        const char* tag = log.level >= 3 ? "ERROR" : (log.level == 2 ? "WARN" : "INFO");
        const Color color = log.level >= 3 ? t.danger : (log.level == 2 ? t.fg : t.fg_muted);
        Element row = div().flex().gap(8.0f).w(pct(100.0f)).py(1.0f);
        Element level = ui.components().create(
            "text", ui, Props{}.set("value", tag).set("size", 11.0).set("markdown", false));
        level.text_color(color).w(px(42.0f));
        Element message = ui.components().create(
            "text", ui,
            Props{}.set("value", clip_text(log.text, 400)).set("size", 12.0).set("markdown", false));
        message.text_color(color).grow();
        row.child(level).child(message);
        list.child(row);
    }
    panel.child(list);
    return panel;
}

} // namespace

Element view(Ui& ui) {
    const Theme& t = ui.theme();
    poll(ui);

    const int tab = ui.state().get_int("tab", 0);
    // The app owns the selection while it is connected; the local value keeps a
    // row click highlighted until its next frame arrives.
    const int selected = g_snapshot.selected >= 0 ? g_snapshot.selected
                                                  : ui.state().get_int("select", -1);
    const int hovered = g_snapshot.hover;

    Element root = ui.components().create(
        "base", ui, Props{}.set("padding", 14.0).set("gap", 10.0));
    root.bg(t.bg);

    Element header = div().flex().wrap().items_center().gap(10.0f).w(pct(100.0f));

    Element title = ui.components().create(
        "text", ui, Props{}.set("value", "**BamboUI** devtools").set("size", 18.0));
    title.text_color(t.fg);

    // Title and three actions, right aligned. No connection line: the tree and
    // canvas captions already say what this window is showing.
    header.child(title)
        .child(spacer())
        .child(overlay_button(ui, t, client().layout_overlay()))
        .child(pick_button(ui, t, client().picking()))
        .child(tab_button(ui, t, "Inspector", 0, tab))
        .child(tab_button(ui, t, "Consola", 1, tab));
    root.child(header);

    if (tab == 1) {
        root.child(console_panel(ui, t));
    } else {
        // The split bar already separates the panels; a gap here would add
        // dead pixels on both sides of it.
        Element body = div().flex().gap(0.0f).w(pct(100.0f)).grow();
        body.child(tree_panel(ui, t, g_snapshot, selected, hovered));
        // A real split bar between the two panels: dragging it shares their
        // width, and the ratio is kept by the core under this key.
        Element split = ui.components().create(
            "resize", ui,
            Props{}
                .set("axis", "horizontal")
                .set("handle", "dots")
                .set("thickness", 8.0)
                .set("ratio", 0.34)
                .set("min_a", 170.0)
                .set("min_b", 240.0)
                .set("key", "devtools-split"));
        body.child(split);
        body.child(canvas_panel(ui, t, g_snapshot, selected, hovered));
        root.child(body);
    }
    return root;
}

} // namespace devtools_app
