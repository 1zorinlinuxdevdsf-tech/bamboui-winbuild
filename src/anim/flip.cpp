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

#include <bamboo/anim/Flip.hpp>

#include <algorithm>
#include <cmath>

namespace bamboo {

namespace {
float ease_progress(const FlipRun& run, double now_ms) {
    if (run.duration_ms <= 0.0) return 1.0f;
    const double u = (now_ms - run.start_ms) / run.duration_ms;
    if (u <= 0.0) return 0.0f;
    if (u >= 1.0) return 1.0f;
    return run.timing.evaluate(float(u));
}
}

void FlipTracker::capture(const Frame& frame) {
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        const Node& node = frame.node(id);
        if (node.layout_transition_key.empty()) continue;
        m_rects[node.layout_transition_key] = node.rect;
    }
}

int FlipTracker::start(Frame& frame, double now_ms) {
    int armed = 0;
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        Node& node = frame.node(id);
        const std::string& key = node.layout_transition_key;
        if (key.empty()) continue;
        auto it = m_rects.find(key);
        if (it == m_rects.end()) {
            m_rects[key] = node.rect;
            continue;
        }
        const Rect old_rect = it->second;
        const Rect new_rect = node.rect;
        it->second = new_rect;
        const bool changed =
            std::fabs(old_rect.x - new_rect.x) > 1e-3f ||
            std::fabs(old_rect.y - new_rect.y) > 1e-3f ||
            std::fabs(old_rect.w - new_rect.w) > 1e-3f ||
            std::fabs(old_rect.h - new_rect.h) > 1e-3f;
        if (!changed) continue;
        if (node.layout_transition_duration_ms <= 0.0) continue;
        auto run = std::make_shared<FlipRun>();
        run->from = old_rect;
        run->to = new_rect;
        run->start_ms = now_ms;
        run->duration_ms = node.layout_transition_duration_ms;
        run->timing = node.layout_transition_timing;
        run->active = true;
        node.flip_run = std::move(run);
        ++armed;
    }
    return armed;
}

bool FlipTracker::advance(Frame& frame, double now_ms) {
    size_t active = 0;
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        Node& node = frame.node(id);
        FlipRun* run = node.flip_run.get();
        if (!run) continue;
        if (!run->active) continue;
        const float t = ease_progress(*run, now_ms);
        const float remain = 1.0f - t;
        if (remain <= 1e-4f) {
            run->active = false;
            node.flip_run.reset();
            node.style.anim_offset_x = 0.0f;
            node.style.anim_offset_y = 0.0f;
            node.style.anim_scale_x = 1.0f;
            node.style.anim_scale_y = 1.0f;
            continue;
        }
        ++active;
        const Rect& from = run->from;
        const Rect& to = run->to;
        const float sx = to.w > 1e-4f ? from.w / to.w : 1.0f;
        const float sy = to.h > 1e-4f ? from.h / to.h : 1.0f;
        // Renderer scales around the centre, so compensate the half-size delta
        // to land the transformed box exactly on the old rect.
        const float dx = from.x - to.x + (from.w - to.w) * 0.5f;
        const float dy = from.y - to.y + (from.h - to.h) * 0.5f;
        node.style.anim_offset_x = dx * remain;
        node.style.anim_offset_y = dy * remain;
        node.style.anim_scale_x = 1.0f + (sx - 1.0f) * remain;
        node.style.anim_scale_y = 1.0f + (sy - 1.0f) * remain;
    }
    m_active = active;
    return active > 0;
}

void FlipTracker::prune(const Frame& frame) {
    if (m_rects.empty()) return;
    for (auto it = m_rects.begin(); it != m_rects.end();) {
        bool found = false;
        for (NodeId id = 0; id < frame.node_count(); ++id) {
            if (frame.node(id).layout_transition_key == it->first) {
                found = true;
                break;
            }
        }
        if (found) ++it;
        else it = m_rects.erase(it);
    }
}

} // namespace bamboo
