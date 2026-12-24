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
#include <algorithm>
#include <bamboo/component/props.hpp>
#include <bamboo/components/scroll/ScrollTypes.hpp>
#include <bamboo/ui/element.hpp>

namespace bamboo::scroll {

// Converts the high-level component props into the low-level options any
// layout element accepts through Element::scroll_options(). Keeps geometry,
// scrollbar paint, gradients, hover overrides and liquid glass in one place.
inline ScrollOptions to_options(const ScrollProps& props) {
    ScrollOptions o;
    o.enabled = props.enabled;
    o.mode = props.mode;
    o.mode_x = props.mode_x;
    o.side = props.side;
    o.axis = props.axis;
    o.width = props.width < 1.0f ? 1.0f : props.width;
    o.hover_width = props.hover_width < o.width ? o.width : props.hover_width;
    o.inset = props.inset < 0.0f ? 0.0f : props.inset;
    o.radius = props.radius;
    o.min_thumb = props.min_thumb < 1.0f ? 1.0f : props.min_thumb;
    o.reserve_space = props.reserve_space;
    o.auto_bottom = props.auto_bottom;
    o.thumb = props.thumb;
    o.track = props.track;
    o.thumb.opacity = std::clamp(o.thumb.opacity, 0.0f, 1.0f);
    o.track.opacity = std::clamp(o.track.opacity, 0.0f, 1.0f);
    if (o.thumb.hover_opacity >= 0.0f) {
        o.thumb.hover_opacity = std::clamp(o.thumb.hover_opacity, 0.0f, 1.0f);
    }
    o.thumb_color = props.thumb_color.visible() ? props.thumb_color : o.thumb.color;
    o.track_color = props.track_color.visible() ? props.track_color : o.track.color;
    o.reveal = props.reveal;
    return o;
}

// Applies scroll behavior/options to any layout element (base, container, div).
void apply(Element& el, const ScrollProps& props);

// Builds a standalone vertical scrolling viewport. Add children with .child().
Element build(const ScrollProps& props);

// Parses the flat registry props shared by base, containers and scroll.
ScrollProps from_props(const Props& props, ScrollProps fallback = {});

} // namespace bamboo::scroll
