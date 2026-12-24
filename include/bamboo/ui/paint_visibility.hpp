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
#include <algorithm>
#include <cmath>

#include <bamboo/core/frame.hpp>

namespace bamboo::paint {

// Paint-time visibility test shared by the core motion pass, the renderer's
// dynamic-texture bookkeeping and visibility-aware hosts (the gallery).
// A node is visible when its box (expanded by paint-only offsets and an
// optional margin) intersects the viewport and survives every ancestor clip /
// scroll viewport. It mirrors the renderer's paint culling and is deliberately
// conservative: transforms are approximated by their paint offsets, so a
// transformed node may be considered visible slightly outside its silhouette.
[[nodiscard]] inline bool node_paint_visible(const Frame& frame, NodeId id,
                                             float margin = 0.0f) {
    if (id >= frame.node_count()) return false;
    const Node& node = frame.node(id);
    if (node.rect.w <= 0.0f || node.rect.h <= 0.0f) return false;
    const Style& s = node.style;
    const float dx = std::fabs(s.anim_offset_x) +
                     std::fabs(node.rect.w * s.anim_translate_pct_x * 0.01f);
    const float dy = std::fabs(s.anim_offset_y) +
                     std::fabs(node.rect.h * s.anim_translate_pct_y * 0.01f);
    const float pad = std::max(0.0f, margin) + 1.0f;
    const float nx0 = node.rect.x - dx - pad;
    const float ny0 = node.rect.y - dy - pad;
    const float nx1 = node.rect.x + node.rect.w + dx + pad;
    const float ny1 = node.rect.y + node.rect.h + dy + pad;

    const Rect& vp = frame.viewport();
    float cx0 = vp.x;
    float cy0 = vp.y;
    float cx1 = vp.x + vp.w;
    float cy1 = vp.y + vp.h;
    NodeId cur = node.parent;
    while (cur != kInvalidNode && cur < frame.node_count()) {
        const Node& ancestor = frame.node(cur);
        const bool clips = ancestor.style.clip ||
                           (ancestor.style.scroll.enabled &&
                            (ancestor.scroll_max > 0.0f || ancestor.scroll_max_x > 0.0f));
        if (clips) {
            cx0 = std::max(cx0, ancestor.rect.x);
            cy0 = std::max(cy0, ancestor.rect.y);
            cx1 = std::min(cx1, ancestor.rect.x + ancestor.rect.w);
            cy1 = std::min(cy1, ancestor.rect.y + ancestor.rect.h);
            if (cx1 <= cx0 || cy1 <= cy0) return false;
        }
        if (cur == frame.root()) break;
        cur = ancestor.parent;
    }
    return nx0 < cx1 && nx1 > cx0 && ny0 < cy1 && ny1 > cy0;
}

} // namespace bamboo::paint
