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

#include <bamboo/core/dragdrop.hpp>

#include "../input/input.hpp"

#include <algorithm>
#include <cmath>

namespace bamboo {

namespace {

DragSession g_idle;
thread_local DragSession* g_session = nullptr;

} // namespace

float DropEvent::distance() const { return std::sqrt(dx * dx + dy * dy); }

bool DragSession::travels(const Node& node) const {
    if (!active || !node.drag_item) return false;
    if (node.drag_key == item) return true;
    return !group.empty() && node.drag_group == group;
}

void DragSession::begin(const Frame& frame, NodeId source, float px, float py) {
    reset();
    if (source == kInvalidNode || source >= frame.node_count()) return;

    const Node& node = frame.node(source);
    if (!node.drag_item) return;

    active = true;
    source_node = source;
    item = node.drag_key;
    group = node.drag_group;
    start_x = px;
    start_y = py;
    grab_x = px - node.rect.x;
    grab_y = py - node.rect.y;
    x = px;
    y = py;

    // The group is a set of keys, not nodes: a rebuild may reorder the tree, so
    // the payload is collected once and then matched by key.
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        const Node& candidate = frame.node(id);
        if (!travels(candidate)) continue;
        if (candidate.drag_key.empty()) continue;
        if (std::find(items.begin(), items.end(), candidate.drag_key) != items.end()) {
            continue;
        }
        items.push_back(candidate.drag_key);
    }
    if (items.empty() && !item.empty()) items.push_back(item);
}

bool DragSession::update(const Frame& frame, float px, float py) {
    if (!active) return false;

    x = px;
    y = py;

    bool crossed = false;
    if (!moved && (std::fabs(dx()) > kThreshold || std::fabs(dy()) > kThreshold)) {
        moved = true;
        crossed = true;
    }
    if (!moved) return crossed;

    const NodeId hit = input::drop_target_at(frame, x, y, item, group);
    target_node = hit;
    target = hit == kInvalidNode ? std::string{} : frame.node(hit).key;
    side = DropSide::None;
    if (hit != kInvalidNode) {
        const Rect& r = frame.node(hit).rect;
        side = (x < r.x + r.w * 0.5f) ? DropSide::Before : DropSide::After;
    }
    return crossed;
}

void DragSession::reset() {
    active = false;
    moved = false;
    item.clear();
    group.clear();
    target.clear();
    items.clear();
    source_node = kInvalidNode;
    target_node = kInvalidNode;
    side = DropSide::None;
    start_x = 0.0f;
    start_y = 0.0f;
    grab_x = 0.0f;
    grab_y = 0.0f;
    x = 0.0f;
    y = 0.0f;
}

namespace dragdrop {

bool active() { return detail::drag_session().active; }

std::string_view item() { return detail::drag_session().item; }

std::string_view group() { return detail::drag_session().group; }

std::string_view target() { return detail::drag_session().target; }

DropSide side() { return detail::drag_session().side; }

const std::vector<std::string>& items() { return detail::drag_session().items; }

bool moving(std::string_view key_or_group) {
    const DragSession& drag = detail::drag_session();
    if (!drag.active || key_or_group.empty()) return false;
    if (key_or_group == drag.item) return true;
    if (!drag.group.empty() && key_or_group == drag.group) return true;
    return std::find(drag.items.begin(), drag.items.end(), key_or_group) !=
           drag.items.end();
}

float dx() { return detail::drag_session().active ? detail::drag_session().dx() : 0.0f; }

float dy() { return detail::drag_session().active ? detail::drag_session().dy() : 0.0f; }

float x() { return detail::drag_session().active ? detail::drag_session().x : 0.0f; }

float y() { return detail::drag_session().active ? detail::drag_session().y : 0.0f; }

bool accepts(std::string_view spec, std::string_view item_key, std::string_view group_name) {
    // Walk the spec once: it is short, and this runs on a handful of nodes per
    // pointer sample.
    size_t begin = 0;
    while (begin <= spec.size()) {
        size_t end = begin;
        while (end < spec.size() && spec[end] != ',' && spec[end] != ' ') ++end;
        const std::string_view token = spec.substr(begin, end - begin);
        if (!token.empty()) {
            if (token == "*" || token == item_key) return true;
            if (!group_name.empty() && token == group_name) return true;
            // A trailing '*' accepts a payload namespace: "tab\n*" admits
            // every tab and lets a card fall through to the target below.
            if (token.back() == '*' && token.size() > 1) {
                const std::string_view prefix = token.substr(0, token.size() - 1);
                if (item_key.substr(0, prefix.size()) == prefix) return true;
            }
        }
        if (end >= spec.size()) break;
        begin = end + 1;
    }
    return spec.empty();
}

bool carries(const Node& node) { return detail::drag_session().travels(node); }

} // namespace dragdrop

namespace detail {

DragSession& drag_session() { return g_session ? *g_session : g_idle; }

void set_drag_session(DragSession* session) { g_session = session; }

} // namespace detail

} // namespace bamboo
