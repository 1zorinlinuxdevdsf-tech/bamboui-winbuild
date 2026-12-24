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
#include "retained.hpp"

#include <bamboo/core/frame.hpp>
#include <bamboo/ui/signal.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace bamboo::bindings {

struct Update {
    bool changed = false;
    bool layout_changed = false;
    bool style_changed = false;
    // Visual rects (already expanded for shadows/beams) that need repainting.
    std::vector<Rect> damage{};
    // True when the accumulated damage is effectively the whole viewport.
    bool full = false;
};

// Holds the live bindings registered by the last build. Bindings are evaluated
// in place against the current Frame (no build, no node reallocation). Sources
// are Signal objects and/or State keys declared when the binding was attached.
class BindingEngine {
public:
    void reset();

    // Consumes Frame::pending_bindings(). Node ids in the pending list refer to
    // the frame that was just built.
    void install(Frame& frame);

    [[nodiscard]] bool has_signal(const SignalBase* signal) const;
    [[nodiscard]] bool has_state_key(std::string_view key) const;
    [[nodiscard]] bool empty() const { return m_entries.empty(); }
    [[nodiscard]] size_t size() const { return m_entries.size(); }

    // Evaluates every binding (or only those depending on signal/state_key).
    // include_bounds=false is the pre-layout pass (style + text only);
    // record_damage=false is used for the initial authoritative application.
    Update evaluate(Frame& frame, const SignalBase* signal,
                    const std::string_view* state_key, bool include_bounds,
                    bool record_damage);

    Update apply_all(Frame& frame, bool include_bounds, bool record_damage) {
        return evaluate(frame, nullptr, nullptr, include_bounds, record_damage);
    }

private:
    struct Entry {
        NodeId node = kInvalidNode;
        uint32_t depth = 0;
        BindingKind kind = BindingKind::Style;
        std::function<void(Style&)> apply_style{};
        std::function<std::string()> eval_text{};
        std::function<Rect(const Rect&, const Rect&)> eval_bounds{};
        std::vector<const SignalBase*> signals{};
        std::vector<std::string> state_keys{};
    };

    void apply_entry(Frame& frame, const Entry& entry, bool record_damage,
                     Update& update);
    [[nodiscard]] bool ancestor_has_bounds(Frame& frame, NodeId id) const;

    std::vector<Entry> m_entries{};
    std::unordered_map<const SignalBase*, std::vector<size_t>> m_signal_index{};
    std::map<std::string, std::vector<size_t>, std::less<>> m_state_index{};
    std::unordered_set<NodeId> m_bounds_nodes{};
};

} // namespace bamboo::bindings
