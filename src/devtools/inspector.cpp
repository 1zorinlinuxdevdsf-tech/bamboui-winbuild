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

#include "inspector.hpp"

#include "protocol.hpp"
#include "session.hpp"

#include "labels.hpp"

#include <bamboo/ui/element.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace bamboo::devtools::detail {

namespace {

bool g_picking = false;
bool g_layout_overlay = false;

// Layout overlay chrome geometry (logical px), centralised instead of inline
// literals; colours always come from Theme::current().
constexpr float kInspectorBadgeHeight = 20.0f;
constexpr float kOverlayStrokeWidth = 1.0f;
constexpr float kOverflowStrokeWidth = 2.0f;
constexpr float kOverlayRadius = 2.0f;
constexpr float kOverlayStrokeAlpha = 0.65f;
constexpr float kOverflowBadgeGap = 2.0f;
constexpr float kOverflowBadgePadX = 5.0f;
constexpr float kOverflowBadgePadY = 1.0f;
constexpr float kOverflowBadgeRadius = 3.0f;
constexpr float kOverflowLabelSize = 11.0f;
constexpr size_t kMaxLayoutOverlayBoxes = 1024;

struct Highlight {
    NodeId id = kInvalidNode;
    Rect rect{};
    std::string label{};
};

Highlight g_hover{};
Highlight g_sel{};
// Selection survives a rebuild: node ids are per-frame. A key is the stable
// identity an app gives an element; the path in the tree is the fallback.
std::string g_sel_path{};
std::string g_sel_key{};

NodeId resolve(const Frame& frame, std::string_view path);

// What the pointer can actually land on. A text node stretched by the flex
// alignment owns a whole row, but its text only covers a line: hit-testing the
// stretched box would make the container behind it unreachable.
Rect pick_area(const Node& node) {
    if (node.kind != NodeKind::Text) return node.rect;
    if (node.measured_text_w <= 0.0f || node.measured_text_h <= 0.0f) return node.rect;
    return Rect{node.rect.x + node.style.padding.left + node.style.border_width +
                    node.style.text_offset_x,
                node.rect.y + node.style.padding.top + node.style.border_width +
                    node.style.text_offset_y,
                node.measured_text_w, node.measured_text_h};
}

bool same_rect(const Rect& a, const Rect& b) {
    return std::fabs(a.x - b.x) < 0.5f && std::fabs(a.y - b.y) < 0.5f &&
           std::fabs(a.w - b.w) < 0.5f && std::fabs(a.h - b.h) < 0.5f;
}

std::string clip(std::string_view text, size_t limit) {
    std::string out(text.substr(0, limit));
    for (char& c : out) {
        if (c == '\n' || c == '\t' || c == '\r') c = ' ';
    }
    if (text.size() > limit) out += "…";
    return out;
}

std::string label_for(const Node& node) {
    std::string name;
    if (node.kind == NodeKind::Text) {
        name = node.text.empty() ? "\"\"" : "\"" + clip(node.text, 16) + "\"";
    } else if (!node.key.empty()) {
        name = clip(node.key, 20);
    } else if (node.style.direction == FlexDirection::Column) {
        name = "col";
    } else {
        name = "div";
    }
    name += "  ";
    name += std::to_string(int(std::lround(node.rect.w)));
    name += "×";
    name += std::to_string(int(std::lround(node.rect.h)));
    return name;
}

Highlight describe(const Frame& frame, NodeId id) {
    Highlight out{};
    if (id == kInvalidNode || id >= frame.node_count()) return out;
    const Node& node = frame.node(id);
    out.id = id;
    out.rect = pick_area(node);
    out.label = label_for(node);
    return out;
}

NodeId resolve_selection(const Frame& frame) {
    if (!g_sel_key.empty()) {
        for (NodeId id = 0; id < frame.node_count(); ++id) {
            const Node& node = frame.node(id);
            if (!node.inspector_chrome && node.key == g_sel_key) return id;
        }
    }
    return resolve(frame, g_sel_path);
}

int depth_of(const Frame& frame, NodeId id) {
    int depth = 0;
    while (id != kInvalidNode && id < frame.node_count()) {
        const Node& node = frame.node(id);
        if (node.parent == kInvalidNode || node.parent >= frame.node_count()) break;
        id = node.parent;
        ++depth;
    }
    return depth;
}

// A node scrolled out of a clipping ancestor is not under the pointer even if
// its own rectangle still contains the point.
bool clipped_out(const Frame& frame, NodeId id, float x, float y) {
    while (id != kInvalidNode && id < frame.node_count()) {
        const Node& node = frame.node(id);
        if ((node.style.clip || node.style.scroll.enabled) && !node.rect.contains(x, y)) {
            return true;
        }
        id = node.parent;
    }
    return false;
}

std::string path_of(const Frame& frame, NodeId id) {
    std::string path;
    int guard = 0;
    while (id != kInvalidNode && id < frame.node_count() && guard++ < 256) {
        const Node& node = frame.node(id);
        if (node.parent == kInvalidNode || node.parent >= frame.node_count()) break;
        const Node& parent = frame.node(node.parent);
        int index = -1;
        for (size_t i = 0; i < parent.children.size(); ++i) {
            if (parent.children[i] == id) {
                index = int(i);
                break;
            }
        }
        if (index < 0) break;
        path.insert(0, "/" + std::to_string(index));
        id = node.parent;
    }
    return path;
}

NodeId resolve(const Frame& frame, std::string_view path) {
    if (path.empty()) return kInvalidNode;
    NodeId id = frame.root();
    size_t at = 0;
    while (at < path.size()) {
        if (path[at] != '/') return kInvalidNode;
        ++at;
        int index = 0;
        bool digits = false;
        while (at < path.size() && path[at] >= '0' && path[at] <= '9') {
            index = index * 10 + (path[at] - '0');
            ++at;
            digits = true;
        }
        if (!digits || id >= frame.node_count()) return kInvalidNode;
        const Node& node = frame.node(id);
        if (index < 0 || size_t(index) >= node.children.size()) return kInvalidNode;
        id = node.children[size_t(index)];
    }
    return id;
}

void mark(Element& el) {
    if (el.valid()) bamboo::detail::frame().node(el.id()).inspector_chrome = true;
}

} // namespace

bool picking() { return g_picking; }

void set_picking(bool on) {
    if (on == g_picking) return;
    g_picking = on;
    if (!on) g_hover = {};
    // The window owns the button, so it also has to learn about Esc in the app.
    send_to_window(std::string("pick\tmode=") + (on ? "1" : "0") + "\n");
}

NodeId hovered() { return g_hover.id; }
NodeId selected() { return g_sel.id; }

bool layout_overlay() { return g_layout_overlay; }

void set_layout_overlay(bool on, bool notify_window) {
    if (on == g_layout_overlay) return;
    g_layout_overlay = on;
    if (notify_window) {
        send_to_window(std::string("overlay\tmode=") + (on ? "1" : "0") + "\n");
    }
}

void select(NodeId id) {
    if (id == kInvalidNode || id >= bamboo::detail::frame().node_count()) {
        g_sel = Highlight{};
        g_sel_path.clear();
        g_sel_key.clear();
        return;
    }
    const Frame& frame = bamboo::detail::frame();
    g_sel_key = frame.node(id).key;
    g_sel_path = path_of(frame, id);
    g_sel = describe(frame, id);
}

NodeId pick(const Frame& frame, float x, float y) {
    NodeId best = kInvalidNode;
    int best_depth = -1;
    int best_layer = -1;
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        const Node& node = frame.node(id);
        if (node.inspector_chrome) continue;
        if (node.rect.w <= 0.0f || node.rect.h <= 0.0f) continue;
        if (node.style.opacity <= 0.0f) continue;
        if (!pick_area(node).contains(x, y)) continue;
        if (clipped_out(frame, id, x, y)) continue;

        const int depth = depth_of(frame, id);
        const int layer = node.style.index;
        // Deeper wins; on a tie the higher paint index wins, and equal ones keep
        // the later node, which is what paints on top.
        if (depth < best_depth) continue;
        if (depth == best_depth && layer < best_layer) continue;
        best = id;
        best_depth = depth;
        best_layer = layer;
    }
    return best;
}

void chrome(Frame& frame) {
    if (frame.root() == kInvalidNode) return;
    if (!g_picking && g_sel.id == kInvalidNode && !g_layout_overlay) return;

    const Theme& t = Theme::current();
    const Color accent = t.primary;
    const Color hover_fill = with_alpha(accent, 0.12f);

    Element layer = div()
                        .absolute()
                        .left(0.0f)
                        .top(0.0f)
                        .w(px(frame.viewport().w))
                        .h(px(frame.viewport().h))
                        .index(kOverlayIndex);
    mark(layer);

    if (g_layout_overlay) {
        const Color normal_stroke = with_alpha(accent, kOverlayStrokeAlpha);
        size_t drawn = 0;
        for (NodeId id = 0; id < frame.node_count() && drawn < kMaxLayoutOverlayBoxes;
             ++id) {
            const Node& node = frame.node(id);
            if (node.inspector_chrome || node.rect.w <= 0.0f || node.rect.h <= 0.0f) {
                continue;
            }
            const bool has_parent = node.parent != kInvalidNode &&
                                    node.parent < frame.node_count() &&
                                    node.parent != id;
            const bool overflow =
                has_parent && !frame.node(node.parent).inspector_chrome &&
                rect_overflows_parent(node.rect, frame.node(node.parent).rect);
            Element box = div()
                              .absolute()
                              .left(node.rect.x)
                              .top(node.rect.y)
                              .w(px(node.rect.w))
                              .h(px(node.rect.h))
                              .border(overflow ? kOverflowStrokeWidth : kOverlayStrokeWidth,
                                      overflow ? t.danger : normal_stroke)
                              .rounded(kOverlayRadius)
                              .index(kOverlayIndex);
            mark(box);
            layer.child(box);
            ++drawn;

            if (overflow && drawn < kMaxLayoutOverlayBoxes) {
                const Rect& parent_rect = frame.node(node.parent).rect;
                const float excess = std::max(
                    {parent_rect.x - node.rect.x, parent_rect.y - node.rect.y,
                     node.rect.x + node.rect.w - (parent_rect.x + parent_rect.w),
                     node.rect.y + node.rect.h - (parent_rect.y + parent_rect.h)});
                std::string label(labels::kOverflowPrefix);
                label += std::to_string(int(std::lround(std::max(0.0f, excess))));
                label.append(labels::kOverflowSuffix);
                const float badge_top =
                    node.rect.y >= kInspectorBadgeHeight + kOverflowBadgeGap
                        ? node.rect.y - kInspectorBadgeHeight - kOverflowBadgeGap
                        : node.rect.y + node.rect.h + kOverflowBadgeGap;
                Element badge = div()
                                    .absolute()
                                    .left(std::max(0.0f, node.rect.x))
                                    .top(badge_top)
                                    .rounded(kOverflowBadgeRadius)
                                    .bg(t.danger)
                                    .px(kOverflowBadgePadX)
                                    .py(kOverflowBadgePadY)
                                    .index(kOverlayIndex);
                mark(badge);
                Element badge_label = text(label)
                                          .text_size(kOverflowLabelSize)
                                          .text_color(t.primary_fg);
                mark(badge_label);
                badge.child(badge_label);
                layer.child(badge);
                ++drawn;
            }
        }
    }

    if (g_sel.id != kInvalidNode && g_sel.rect.w > 0.0f && g_sel.rect.h > 0.0f) {
        Element box = div()
                          .absolute()
                          .left(g_sel.rect.x)
                          .top(g_sel.rect.y)
                          .w(px(g_sel.rect.w))
                          .h(px(g_sel.rect.h))
                          .border(2.0f, accent)
                          .rounded(2.0f)
                          .index(kOverlayIndex);
        mark(box);
        layer.child(box);
    }

    if (g_hover.id != kInvalidNode && g_hover.rect.w > 0.0f && g_hover.rect.h > 0.0f) {
        Element box = div()
                          .absolute()
                          .left(g_hover.rect.x)
                          .top(g_hover.rect.y)
                          .w(px(g_hover.rect.w))
                          .h(px(g_hover.rect.h))
                          .bg(hover_fill)
                          .border(1.0f, accent)
                          .rounded(2.0f)
                          .index(kOverlayIndex);
        mark(box);
        layer.child(box);

        // The badge sits above the element, or below it when there is no room,
        // like the tag readout a browser shows next to the selection.
        const float badge_top = g_hover.rect.y >= kInspectorBadgeHeight + kOverflowBadgeGap
                                    ? g_hover.rect.y - kInspectorBadgeHeight -
                                          kOverflowBadgeGap
                                    : g_hover.rect.y + g_hover.rect.h + kOverflowBadgeGap;
        Element badge = div()
                            .absolute()
                            .left(std::max(0.0f, g_hover.rect.x))
                            .top(badge_top)
                            .rounded(kOverflowBadgeRadius)
                            .bg(accent)
                            .px(kOverflowBadgePadX)
                            .py(kOverflowBadgePadY)
                            .index(kOverlayIndex);
        mark(badge);

        Element label = text(g_hover.label).text_size(kOverflowLabelSize).text_color(t.primary_fg);
        mark(label);
        badge.child(label);
        layer.child(badge);
    }

    frame.append(frame.root(), layer.id());
}

bool track(const Frame& frame, float x, float y, bool pointer_inside) {
    if (frame.root() == kInvalidNode) return false;
    bool changed = false;

    const NodeId selection_id = resolve_selection(frame);
    const Highlight next_selection = describe(frame, selection_id);
    if (next_selection.id != g_sel.id) changed = true;
    if (next_selection.id != kInvalidNode && !same_rect(next_selection.rect, g_sel.rect)) {
        changed = true;
    }
    if (selection_id != kInvalidNode) g_sel_path = path_of(frame, selection_id);
    g_sel = next_selection;

    const NodeId hover_id =
        (g_picking && pointer_inside) ? pick(frame, x, y) : kInvalidNode;
    const Highlight next_hover = describe(frame, hover_id);
    if (next_hover.id != g_hover.id) changed = true;
    if (next_hover.id != kInvalidNode && !same_rect(next_hover.rect, g_hover.rect)) {
        changed = true;
    }
    g_hover = next_hover;
    return changed;
}

bool handle_commands() {
    std::string line;
    bool changed = false;
    while (take_command(line)) {
        const protocol::Fields fields = protocol::parse(line);
        if (fields.type == "pick") {
            const bool on = fields.integer("mode", 1) != 0;
            if (on == g_picking) continue;
            g_picking = on;
            if (!on) g_hover = {};
            changed = true;
        } else if (fields.type == "sel") {
            const int id = fields.integer("id", -1);
            select(id < 0 ? kInvalidNode : NodeId(id));
            changed = true;
        } else if (fields.type == "overlay") {
            const bool on = fields.integer("mode", 1) != 0;
            if (on != g_layout_overlay) {
                g_layout_overlay = on;
                changed = true;
            }
        }
    }
    return changed;
}

void reset() {
    g_picking = false;
    g_layout_overlay = false;
    g_hover = Highlight{};
    g_sel = Highlight{};
    g_sel_path.clear();
    g_sel_key.clear();
}

} // namespace bamboo::devtools::detail
