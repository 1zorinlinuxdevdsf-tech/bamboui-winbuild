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

#include <bamboo/anim/Lift.hpp>

#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>

#include <functional>
#include <utility>

namespace bamboo {

namespace {

// The clip stores the final transform; `t` is the curve. Multiplying here is
// what makes the same clip play forward on enter and backward on leave.
void apply_sample(Element& element, const AnimStep& step) {
    const float t = step.clip() ? step.t() : 0.0f;
    const float offset_x = step.channel("offset_x", 0.0f);
    const float offset_y = step.channel("offset_y", 0.0f);
    const float scale = step.channel("scale", 1.0f);
    element.anim_offset(offset_x * t, offset_y * t);
    element.anim_scale(1.0f + (scale - 1.0f) * t);
}

} // namespace

LiftHandle lift(Ui& ui, Element& element, const LiftOptions& options) {
    if (!element.valid()) return {};

    AnimStep step = ui.anim().motion(options.component, "lift", options.clip,
                                     options.loop);
    apply_sample(element, step);
    if (step.key().empty()) return {};

    Node& node = detail::frame().node(element.id());
    node.motion_clip = options.clip;
    node.motion_key = step.key();

    const std::string key(step.key());
    switch (options.trigger) {
        case LiftTrigger::Hover:
            // The core re-evaluates this against the laid-out tree, so a
            // rebuild cannot swallow the leave event.
            node.motion_on_hover = true;
            break;
        case LiftTrigger::Click: {
            // Preserve the action the component already wired.
            std::function<void()> previous = node.on_click;
            element.on_click([&ui, key, previous = std::move(previous)] {
                if (previous) previous();
                ui.anim().toggle_target(key);
            });
            break;
        }
        case LiftTrigger::Manual:
            break;
    }

    return LiftHandle(&ui.anim(), key);
}

} // namespace bamboo
