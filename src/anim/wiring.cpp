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

#include "wiring.hpp"

#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/anim/CssLayout.hpp>


namespace bamboo::anim {

namespace {
void mark_layout_hint(Node* node, const AnimStep& step) {
    if (!node || !step.clip() || !step.clip()->is_css() || !step.clip()->css) return;
    if (anim::css_animation_has_layout(*step.clip()->css)) {
        node->motion_layout_hint = true;
        detail::frame().note_layout_motion();
    }
}

Node* node_of(Element& element) {
    if (!element.valid()) return nullptr;
    return &detail::frame().node(element.id());
}

} // namespace

AnimStep motion_hover(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id) {
    AnimStep step = ui.anim().motion(component, role, clip_id, false);
    Node* node = node_of(element);
    if (step.key().empty() || !node) return step;
    element.motion(step);
    node = node_of(element);
    if (node) node->motion_on_hover = true;
    return step;
}

AnimStep motion_press(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id) {
    AnimStep step = ui.anim().motion(component, role, clip_id, false);
    Node* node = node_of(element);
    if (step.key().empty() || !node) return step;
    node->motion_press_key = step.key();
    node->motion_press_clip.assign(clip_id);
    mark_layout_hint(node, step);
    node->motion_on_press = true;
    return step;
}

AnimStep motion_click(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id,
                      bool toggle) {
    AnimStep step = ui.anim().motion(component, role, clip_id, false);
    Node* node = node_of(element);
    if (step.key().empty() || !node) return step;
    node->motion_click_key = step.key();
    node->motion_click_clip.assign(clip_id);
    mark_layout_hint(node, step);
    node->motion_on_click = true;
    node->motion_click_toggle = toggle;
    return step;
}

AnimStep motion_loop(Ui& ui, Element& element, std::string_view component,
                     std::string_view role, std::string_view clip_id,
                     float phase_offset) {
    AnimStep step = ui.anim().motion(component, role, clip_id, true, phase_offset);
    if (step.key().empty()) return step;
    element.motion(step);
    return step;
}

AnimStep motion_enter(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id) {
    AnimStep step = ui.anim().motion(component, role, clip_id, false);
    if (step.key().empty()) return step;
    ui.anim().set_target(step.key(), 1.0f);
    AnimStep fresh = ui.anim().sample(step.key());
    element.motion(fresh);
    return fresh;
}

AnimStep motion_manual(Ui& ui, Element& element, std::string_view component,
                       std::string_view role, std::string_view clip_id) {
    AnimStep step = ui.anim().motion(component, role, clip_id, false);
    if (step.key().empty()) return step;
    element.motion(step);
    return step;
}


} // namespace bamboo::anim
