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
#include <bamboo/anim/CssEvents.hpp>
#include <bamboo/anim/CssProperties.hpp>
#include <bamboo/anim/CssTransitions.hpp>
#include <bamboo/core/frame.hpp>

#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace bamboo::anim {

// One running general transition (any style property change between frames).
struct TransitionRun {
    Style from{};
    Style to{};
    Style current{};
    std::shared_ptr<const TransitionList> specs{};
    double start_ms = 0.0;
    double duration_ms = 0.0;
    double last_event_ms = -1.0;
    bool active = false;
    bool had_running = false;
};

// Host-owned transition engine keyed by a stable node key (Element::key or
// structural path). It diffs declared transition properties against the last
// target style, starts/interrupts runs from the current blended value, and
// reports transitionrun/transitionend/transitioncancel events with timestamps.
class CssTransitionRuntime {
public:
    // Called after a build/layout for nodes that declared Element::transition.
    // Returns true when a new or retargeted transition started.
    bool update(std::string_view key, const Style& target,
                std::shared_ptr<const TransitionList> specs, double now_ms,
                const CssEventSink& emit = {});

    // Samples the current blended style for key into out. Returns true while
    // any transition for key is active.
    bool sample(std::string_view key, Style& out, double now_ms,
                const CssEventSink& emit = {});

    [[nodiscard]] bool active(std::string_view key) const;
    [[nodiscard]] bool any_active() const;
    [[nodiscard]] bool empty() const { return m_runs.empty(); }
    [[nodiscard]] const Style* target_of(std::string_view key) const;
    void erase(std::string_view key, double now_ms, const CssEventSink& emit = {});
    void clear() { m_runs.clear(); }

private:
    std::map<std::string, TransitionRun, std::less<>> m_runs;
};

// Stable key for a node: explicit Node::key wins, otherwise component/key
// ancestry plus child indexes. Only called for nodes that opted into CSS
// transitions so the default path pays nothing.
[[nodiscard]] std::string transition_node_key(const Frame& frame, NodeId id);

// True when any transition-animatable property differs between a and b.
[[nodiscard]] bool transition_style_differs(const Style& a, const Style& b);

// Property name for event payloads (uses the CSS registry).
[[nodiscard]] const char* transition_property_name(CssProperty property);

} // namespace bamboo::anim
