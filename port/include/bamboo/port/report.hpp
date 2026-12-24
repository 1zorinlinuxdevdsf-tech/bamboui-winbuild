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
// Port coverage report.
//
// The porter never fails silently: every declaration either lands on an
// equivalent (counted per property), becomes a reported gap with a reason, or
// is captured as a pseudo-state for a later pass.

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::port {

class Report {
public:
    struct Mapping {
        std::string target;  // "Element::bg", "component:button.background"
        int count = 0;
    };

    void mapped(std::string_view prop, std::string_view target) {
        auto& slot = m_mapped[std::string(prop)];
        slot.target = std::string(target);
        ++slot.count;
    }

    void gap(std::string_view what, std::string_view reason) {
        ++m_gaps[std::string(what) + ": " + std::string(reason)];
    }

    void state(std::string_view name) { ++m_states[std::string(name)]; }
    void drop(std::string detail) { m_dropped.push_back(std::move(detail)); }
    // Notes are informational and expected to repeat per declaration; keep one
    // line per distinct message so a report stays readable.
    void note(std::string detail) {
        for (const std::string& existing : m_notes) {
            if (existing == detail) return;
        }
        m_notes.push_back(std::move(detail));
    }

    [[nodiscard]] const std::map<std::string, Mapping>& mappings() const { return m_mapped; }
    [[nodiscard]] const std::map<std::string, int>& gaps() const { return m_gaps; }
    [[nodiscard]] const std::map<std::string, int>& states() const { return m_states; }
    [[nodiscard]] const std::vector<std::string>& dropped() const { return m_dropped; }
    [[nodiscard]] const std::vector<std::string>& notes() const { return m_notes; }

    [[nodiscard]] int mapped_count() const {
        int total = 0;
        for (const auto& [_, slot] : m_mapped) total += slot.count;
        return total;
    }

    [[nodiscard]] int gap_count() const {
        int total = 0;
        for (const auto& [_, count] : m_gaps) total += count;
        return total;
    }

    [[nodiscard]] int state_count() const {
        int total = 0;
        for (const auto& [_, count] : m_states) total += count;
        return total;
    }

private:
    std::map<std::string, Mapping> m_mapped;
    std::map<std::string, int> m_gaps;
    std::map<std::string, int> m_states;
    std::vector<std::string> m_dropped;
    std::vector<std::string> m_notes;
};

} // namespace bamboo::port
