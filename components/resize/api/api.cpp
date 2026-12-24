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

#include <bamboo/components/resize/ResizeApi.hpp>

#include <bamboo/anim/anim.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/components/resize/ResizeLogic.hpp>
#include <bamboo/components/resize/ResizeSyntax.hpp>
#include <bamboo/ui/theme.hpp>

namespace bamboo::resize {

Element build(const ResizeProps& props) {
    Element handle = div();
    syntax::apply(handle, logic::resolve(props));
    return handle;
}

Element build(const ResizeProps& props, Ui& ui) {
    ResizeProps resolved = logic::resolve(props);

    // Static (non-animated or disabled) handles keep the original behaviour.
    if (!resolved.animated || resolved.disabled ||
        resolved.handle != ResizeHandle::Dots || !ui.anim().live()) {
        Element handle = div();
        syntax::apply(handle, resolved);
        return handle;
    }

    const Theme& theme = Theme::current();
    const bool horizontal = resolved.axis == ResizeAxis::Horizontal;

    Element handle = div();
    handle.bg(colors::transparent).shrink(0.0f);
    if (horizontal) {
        handle.w(px(resolved.thickness)).h(pct(100.0f));
    } else {
        handle.h(px(resolved.thickness)).full_width();
    }

    if (!resolved.disabled) {
        handle.splitter(horizontal ? FlexDirection::Row : FlexDirection::Column)
            .split_ratio(resolved.ratio)
            .split_limits(resolved.min_a, resolved.min_b)
            .split_radius(resolved.radius < 0.0f ? Theme::current().radius_panel
                                                  : resolved.radius)
            .split_key(resolved.key);
    }
    handle.allow_overlap();

    // Dots layer: hidden at rest, shown by the engine's built-in hover style
    // (a paint-only blend). It is the topmost child, so it, and not the
    // press-motion capsule underneath, becomes the node the pointer hovers.
    // The splitter answers the pointer 4 px past each edge (the engine pads
    // its hit rect so the resize cursor appears there). The dots layer spans
    // the same lane, so hovering anywhere the cursor says "resize" also lights
    // the dots instead of only the bare 8 px strip.
    constexpr float kGrabPad = 4.0f;
    Element dots = div().absolute().items_center().justify_center();
    dots.gap(4.0f);
    if (horizontal) {
        dots.flex_col().top(0.0f).bottom(0.0f)
            .left(-kGrabPad).right(-kGrabPad);
    } else {
        dots.flex_row().left(0.0f).right(0.0f)
            .top(-kGrabPad).bottom(-kGrabPad);
    }
    dots.opacity(0.0f);
    Style dots_hover = dots.style();
    dots_hover.opacity = 1.0f;
    dots.hover_style(dots_hover);
    const std::string hover_clip(ui.components().animation("resize", "hover_dots"));
    if (!hover_clip.empty()) dots.hover_transition(hover_clip);
    const std::string dot_press_clip(ui.components().animation("resize", "press_dot"));
    const std::string capsule_press_clip(
        ui.components().animation("resize", "press_capsule"));
    for (int i = 0; i < 3; ++i) {
        Element dot = div().w(px(3.0f)).h(px(3.0f)).rounded(1.5f).bg(theme.fg_muted);
        // On press each dot collapses and fades while the capsule grows behind
        // them: the three melt into the one pill instead of being covered by
        // it. Sampling at rest is neutral (scale 1, opacity 1), and releasing
        // reverses the clip so they pop back out as the pill shrinks.
        const AnimStep dotPress = dot_press_clip.empty()
                                      ? AnimStep(0.0f)
                                      : ui.anim().motion("resize", "press-dot",
                                                         dot_press_clip, false);
        if (dotPress.clip() && dot.valid()) {
            Node& node = detail::frame().node(dot.id());
            node.motion_press_key = dotPress.key();
            node.motion_press_clip = dot_press_clip;
            node.motion_on_press = true;
        }
        dots.child(dot);
    }

    // Capsule layer: appears while pressed (the dots merge into it).
    Element cap = div().absolute().size_full().items_center().justify_center();
    cap.opacity(0.0f);
    Element capsule = div().bg(theme.fg_muted).rounded_full();
    if (horizontal) capsule.w(px(4.0f)).h(px(18.0f));
    else capsule.w(px(18.0f)).h(px(4.0f));
    cap.child(capsule);
    handle.child(cap);

    // The dots are painted above the capsule: they are the only hoverable
    // layer, and while pressed they fade on top of the pill growing behind
    // them, so the crossfade reads as one shape.
    handle.child(dots);

    // Press motion on the capsule: grow and fade in. At rest its value is 0,
    // so it stays hidden and only paints while the handle is dragged.
    const AnimStep capPress =
        capsule_press_clip.empty()
            ? AnimStep(0.0f)
            : ui.anim().motion("resize", "press-capsule", capsule_press_clip, false);
    if (capPress.clip() && cap.valid()) {
        Node& node = detail::frame().node(cap.id());
        node.motion_press_key = capPress.key();
        node.motion_press_clip = capsule_press_clip;
        node.motion_on_press = true;
    }

    return handle;
}

} // namespace bamboo::resize
