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

#include <bamboo/core/inspector.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace bamboo {

namespace {

std::string color_hex(Color color) {
    if (!color.visible()) return "transparent";
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", color.r, color.g, color.b);
    return buf;
}

std::string trim_text(const std::string& text, size_t max) {
    if (text.size() <= max) return text;
    return text.substr(0, max) + "...";
}

void dump_node(const Frame& frame, NodeId id, int depth, const InspectOptions& options,
               std::string& out) {
    const Node& node = frame.node(id);
    if (!options.include_collapsed && (node.rect.w <= 0.0f || node.rect.h <= 0.0f)) return;
    if (depth > options.max_depth) {
        out += std::string(size_t(depth) * 2, ' ') + "...\n";
        return;
    }

    char line[256];
    std::snprintf(line, sizeof(line), "id=%u %s (%.1f,%.1f,%.1f,%.1f)", id,
                  node.kind == NodeKind::Text ? "text" : "div", node.rect.x, node.rect.y,
                  node.rect.w, node.rect.h);
    out += std::string(size_t(depth) * 2, ' ');
    out += line;

    if (!node.component.empty()) out += " component=" + node.component;
    if (node.style.bg.visible()) out += " bg=" + color_hex(node.style.bg);
    if (node.style.border_width > 0.0f) {
        out += " border=" + color_hex(node.style.border_color);
    }
    if (node.style.scroll.enabled) {
        char scroll[96];
        std::snprintf(scroll, sizeof(scroll), " scroll=%.1f/%.1f",
                      node.scroll_offset, node.scroll_max);
        out += scroll;
    }
    if (node.parent != kInvalidNode && node.parent != id &&
        node.parent < frame.node_count() &&
        rect_overflows_parent(node.rect, frame.node(node.parent).rect)) {
        const Rect& parent_rect = frame.node(node.parent).rect;
        const float excess = std::max(
            {parent_rect.x - node.rect.x, parent_rect.y - node.rect.y,
             node.rect.x + node.rect.w - (parent_rect.x + parent_rect.w),
             node.rect.y + node.rect.h - (parent_rect.y + parent_rect.h)});
        char overflow[48];
        std::snprintf(overflow, sizeof(overflow), " overflow=+%.1f",
                      std::max(0.0f, excess));
        out += overflow;
    }
    std::string text = node.text;
    if (node.runs.size() > 1) {
        text.clear();
        for (const TextRun& run : node.runs) text += run.text;
    }
    if (!text.empty()) out += " text=\"" + trim_text(text, options.max_text) + "\"";
    out += "\n";

    for (const NodeId child : node.children) dump_node(frame, child, depth + 1, options, out);
}

bool contains_point(const Node& node, float x, float y) {
    return x >= node.rect.x && x < node.rect.x + node.rect.w && y >= node.rect.y &&
           y < node.rect.y + node.rect.h;
}

} // namespace

std::string inspect_update_mode(const Frame& frame) {
    std::string out = "update=";
    out += update_mode_name(frame.update_mode());
    return out;
}

std::string inspect_tree(const Frame& frame, InspectOptions options, NodeId root) {
    std::string out;
    if (options.show_update_mode) out += inspect_update_mode(frame) + "\n";
    if (root == kInvalidNode) root = frame.root();
    if (root == kInvalidNode || root >= frame.node_count()) return out;
    dump_node(frame, root, 0, options, out);
    return out;
}

std::vector<NodeId> inspect_path_at(const Frame& frame, float x, float y) {
    std::vector<NodeId> path;
    NodeId current = frame.root();
    if (current == kInvalidNode) return path;
    while (current != kInvalidNode) {
        path.push_back(current);
        NodeId next = kInvalidNode;
        // Later siblings paint on top, so walk the children backwards.
        const Node& node = frame.node(current);
        for (auto it = node.children.rbegin(); it != node.children.rend(); ++it) {
            if (contains_point(frame.node(*it), x, y)) {
                next = *it;
                break;
            }
        }
        current = next;
    }
    return path;
}

} // namespace bamboo
