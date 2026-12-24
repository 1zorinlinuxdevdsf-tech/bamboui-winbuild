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

#pragma once
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/paint_visibility.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace bamboo::render {

// One visible DynamicTexture observed during a frame. The renderer only
// switches to a direct full-frame present when this set changes (generation,
// size, or visible appearance/disappearance); static and off-screen dynamic
// textures keep the partial/retained path.
struct VisibleDynamicTexture {
    std::string key;
    uint64_t generation = 0;
    int width = 0;
    int height = 0;
};

// Fills next with the visible dynamic textures of frame and returns true when
// anything changed relative to prev. Swaps prev/next; buffers keep capacity so
// steady-state frames do not allocate.
[[nodiscard]] inline bool update_visible_dynamic(
    const Frame& frame, std::vector<VisibleDynamicTexture>& prev,
    std::vector<VisibleDynamicTexture>& next) {
    // Reuse existing slots in place so steady-state frames keep the string
    // capacities instead of destroying/hashing keys every repaint.
    size_t used = 0;
    auto slot = [&]() -> VisibleDynamicTexture& {
        if (used >= next.size()) next.emplace_back();
        return next[used++];
    };
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        const Node& n = frame.node(id);
        if (!n.image_rgba) continue;
        if (!paint::node_paint_visible(frame, id)) continue;
        VisibleDynamicTexture& stamp = slot();
        if (!n.image_key.empty()) {
            if (stamp.key != n.image_key) stamp.key = n.image_key;
        } else if (!n.key.empty()) {
            if (stamp.key != n.key) stamp.key = n.key;
        } else {
            stamp.key.clear();
            stamp.key += "node#";
            stamp.key += std::to_string(id);
        }
        stamp.generation = n.image_generation;
        stamp.width = n.image_rgba_width;
        stamp.height = n.image_rgba_height;
    }
    if (next.size() > used) next.resize(used);
    bool changed = prev.size() != next.size();
    if (!changed) {
        for (const VisibleDynamicTexture& cur : next) {
            bool found = false;
            for (const VisibleDynamicTexture& old : prev) {
                if (old.key != cur.key) continue;
                found = old.generation == cur.generation && old.width == cur.width &&
                        old.height == cur.height;
                break;
            }
            if (!found) {
                changed = true;
                break;
            }
        }
    }
    std::swap(prev, next);
    return changed;
}

} // namespace bamboo::render
