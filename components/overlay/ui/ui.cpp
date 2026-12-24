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

#include "OverlayUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/overlay/OverlayApi.hpp>

namespace bamboo::overlay::ui {

Element build(const OverlayProps& props) { return ::bamboo::overlay::build(props); }

} // namespace bamboo::overlay::ui

namespace {

using namespace bamboo;

overlay::OverlayProps to_overlay_props(const Props& props) {
    overlay::OverlayProps out;
    out.index = int(props.number("index", out.index));
    out.visible = props.boolean("visible", out.visible);
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.inset = static_cast<float>(props.number("inset", out.inset));
    out.offset_x = static_cast<float>(props.number("offset_x", out.offset_x));
    out.offset_y = static_cast<float>(props.number("offset_y", out.offset_y));
    out.padding = static_cast<float>(props.number("padding", out.padding));
    out.gap = static_cast<float>(props.number("gap", out.gap));
    out.direction = props.string("direction", out.direction);
    out.align = props.string("align", out.align);
    out.justify = props.string("justify", out.justify);
    out.background = props.string("background", out.background);
    out.opacity = static_cast<float>(props.number("opacity", out.opacity));
    out.gradient_to = props.string("gradient_to", out.gradient_to);
    out.gradient_angle =
        static_cast<float>(props.number("gradient_angle", out.gradient_angle));
    out.border = props.boolean("border", out.border);
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.radius_tl = static_cast<float>(props.number("radius_tl", out.radius_tl));
    out.radius_tr = static_cast<float>(props.number("radius_tr", out.radius_tr));
    out.radius_br = static_cast<float>(props.number("radius_br", out.radius_br));
    out.radius_bl = static_cast<float>(props.number("radius_bl", out.radius_bl));
    out.clip = props.boolean("clip", out.clip);
    out.state_key = props.string("state_key", out.state_key);
    out.shadow = shadow::from_props(props);
    return out;
}

Element build_overlay(Ui&, const Props& props) {
    return overlay::ui::build(to_overlay_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(overlay, build_overlay)
