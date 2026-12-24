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
#include <bamboo/anim/Timing.hpp>
#include <bamboo/core/frame.hpp>

#include <map>
#include <memory>
#include <string>

namespace bamboo {

// One running FLIP (First-Last-Invert-Play) animation for a node keyed by
// Element::layout_transition(key, ...). The layout rect is final immediately;
// intermediate frames only write paint-only anim_offset/scale fields.
struct FlipRun {
    Rect from{};
    Rect to{};
    double start_ms = 0.0;
    double duration_ms = 300.0;
    anim::TimingFunction timing = anim::TimingFunction::ease();
    bool active = true;
};

// Captures old rects, diffs them against the newly laid-out tree and samples
// paint-only transforms without triggering layout. Data-driven: only nodes
// that opted in via Element::layout_transition carry a key.
class FlipTracker {
public:
    // Records rects of all nodes carrying a non-empty layout_transition_key.
    void capture(const Frame& frame);

    // Compares the current rects against the last capture and arms FlipRun
    // state on each node whose key moved/resized. Returns number of armed runs.
    int start(Frame& frame, double now_ms);

    // Writes intermediate paint transforms for every active run; when a run
    // finishes it snaps to identity and records the final rect. Returns true
    // while any run is still active.
    bool advance(Frame& frame, double now_ms);

    // Drops state for keys no longer present (optional, host calls on rebuild).
    void prune(const Frame& frame);

    [[nodiscard]] size_t active_count() const { return m_active; }

private:
    std::map<std::string, Rect, std::less<>> m_rects;
    size_t m_active = 0;
};

} // namespace bamboo
