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
#include <bamboo/anim/anim.hpp>
#include <bamboo/ui/element.hpp>

#include <string>
#include <utility>

namespace bamboo {

class Ui;

// What makes the item lift. The clip only describes the motion; this is the
// action the code chose, so nothing here is hardcoded to hover.
enum class LiftTrigger {
    Hover,  // the core follows the pointer over the node
    Click,  // click toggles lifted/resting
    Manual, // the caller drives the returned handle
};

struct LiftOptions {
    // Optional owner for target/scope validation. Empty means "a loose
    // element": only global clips are accepted for it.
    std::string component{};
    std::string clip{"global/feedback/lift"};
    LiftTrigger trigger = LiftTrigger::Hover;
    bool loop = false;
};

// A live handle to one lift. It is safe to capture in any callback: the key is
// stable across rebuilds for the same call order.
class LiftHandle {
public:
    LiftHandle() = default;

    void set(bool lifted) const {
        if (m_anim && !m_key.empty()) m_anim->set_target(m_key, lifted ? 1.0f : 0.0f);
    }
    void toggle() const {
        if (m_anim && !m_key.empty()) m_anim->toggle_target(m_key);
    }
    [[nodiscard]] bool lifted() const {
        return m_anim && !m_key.empty() && m_anim->target(m_key) >= 0.5f;
    }
    [[nodiscard]] bool valid() const { return m_anim != nullptr && !m_key.empty(); }
    [[nodiscard]] const std::string& key() const { return m_key; }

private:
    friend LiftHandle lift(Ui& ui, Element& element, const LiftOptions& options);

    LiftHandle(Anim* anim, std::string key)
        : m_anim(anim), m_key(std::move(key)) {}

    Anim* m_anim = nullptr;
    std::string m_key{};
};

// Attaches the lift clip to `element` and applies the standard motion channels
// (offset_x, offset_y, scale). Paint only: layout and hit-testing do not move.
LiftHandle lift(Ui& ui, Element& element, const LiftOptions& options = {});

} // namespace bamboo
