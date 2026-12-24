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

#include <bamboo/component/manifest.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/anim/CssLayout.hpp>

#include <string>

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

void attach_alt_enter(Ui& ui, Element& element, std::string_view component,
                      std::string_view role, std::string_view clip_id) {
    Node* node = node_of(element);
    if (!node || !node->motion_alt_key.empty()) return;
    AnimStep step = ui.anim().motion(component, role, clip_id, false);
    if (step.key().empty()) return;
    ui.anim().set_target(step.key(), 1.0f);
    AnimStep fresh = ui.anim().sample(step.key());
    node = node_of(element);
    if (!node) return;
    node->motion_alt_key = step.key();
    node->motion_alt_clip.assign(clip_id);
    mark_layout_hint(node, step);
    if (step.clip()) {
        const float op = step.clip()->direct
                             ? step.clip()->sample("opacity", fresh.phase(), -1.0f)
                             : step.clip()->sample("opacity", fresh.t(), -1.0f);
        if (op >= 0.0f) element.style().opacity = op;
    }
}

void attach_alt_loop(Ui& ui, Element& element, std::string_view component,
                     std::string_view role, std::string_view clip_id) {
    Node* node = node_of(element);
    if (!node || !node->motion_alt_key.empty()) return;
    AnimStep step = ui.anim().motion(component, role, clip_id, true);
    if (step.key().empty()) return;
    node = node_of(element);
    if (!node) return;
    node->motion_alt_key = step.key();
    node->motion_alt_clip.assign(clip_id);
    mark_layout_hint(node, step);
    if (step.clip()) {
        const float op = step.clip()->direct
                             ? step.clip()->sample("opacity", step.phase(), -1.0f)
                             : step.clip()->sample("opacity", step.t(), -1.0f);
        if (op >= 0.0f) element.style().opacity = op;
    }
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

void wire_component_animations(Ui& ui, const Manifest& manifest, Element& root,
                               const Props& props) {
    (void)props;
    if (!root.valid() || !ui.anim().live()) return;
    Node* node = node_of(root);
    if (!node) return;

    // Deterministic order regardless of the manifest map: style/hover first
    // (primary slot), then action slots, then alt enter/loop.
    const auto role_clip = [&](std::string_view role) -> std::string {
        const auto it = manifest.animations.find(role);
        return it == manifest.animations.end() ? std::string{} : it->second;
    };

    const std::string hover_transition = role_clip("hover_transition");
    if (!hover_transition.empty() && node->has_hover_style && node->hover_clip.empty()) {
        const Clip* clip = ui.anim().clip(hover_transition);
        if (clip && clip->allows(manifest.id)) root.hover_transition(hover_transition);
    }
    const std::string hover = role_clip("hover");
    if (!hover.empty()) {
        const Clip* clip = ui.anim().clip(hover);
        if (clip && clip->allows(manifest.id)) {
            if (clip->paints_motion()) {
                if (node->motion_key.empty()) {
                    motion_hover(ui, root, manifest.id, "auto:hover:" + hover, hover);
                }
            } else if (node->has_hover_style && node->hover_clip.empty()) {
                root.hover_transition(hover);
            }
        }
    }
    const std::string press = role_clip("press");
    if (!press.empty() && node->motion_press_key.empty()) {
        const Clip* clip = ui.anim().clip(press);
        if (clip && clip->allows(manifest.id) && clip->paints_motion()) {
            motion_press(ui, root, manifest.id, "auto:press:" + press, press);
        }
    }
    for (const std::string_view toggle_role : {"click", "toggle"}) {
        const std::string clip_id = role_clip(toggle_role);
        if (clip_id.empty() || !node->motion_click_key.empty()) continue;
        const Clip* clip = ui.anim().clip(clip_id);
        if (!clip || !clip->allows(manifest.id) || !clip->paints_motion()) continue;
        motion_click(ui, root, manifest.id,
                     std::string("auto:") + std::string(toggle_role) + ":" + clip_id,
                     clip_id, toggle_role == "toggle");
    }

    const auto attach_general = [&](std::string_view role, bool loop) {
        const std::string clip_id = role_clip(role);
        if (clip_id.empty()) return;
        const Clip* clip = ui.anim().clip(clip_id);
        if (!clip || !clip->allows(manifest.id)) return;
        node = node_of(root);
        if (!node) return;
        const std::string player_role = std::string("auto:") + std::string(role) + ":" + clip_id;
        if (node->motion_key.empty()) {
            if (loop) motion_loop(ui, root, manifest.id, player_role, clip_id);
            else motion_enter(ui, root, manifest.id, player_role, clip_id);
        } else if (node->motion_alt_key.empty()) {
            if (loop) attach_alt_loop(ui, root, manifest.id, player_role, clip_id);
            else attach_alt_enter(ui, root, manifest.id, player_role, clip_id);
        }
    };
    attach_general("loop", true);
    attach_general("enter", false);
}

} // namespace bamboo::anim
