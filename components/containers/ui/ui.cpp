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

#include "ContainersUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/containers/ContainersApi.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>

namespace bamboo::containers::ui {

Element build(const ContainersProps& props) {
    return ::bamboo::containers::build(props);
}

} // namespace bamboo::containers::ui

namespace {

using namespace bamboo;

containers::ContainersProps to_containers_props(const Props& props) {
    containers::ContainersProps out;
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.padding = static_cast<float>(props.number("padding", out.padding));
    out.gap = static_cast<float>(props.number("gap", out.gap));
    out.direction = props.string("direction", out.direction);
    out.align = props.string("align", out.align);
    out.background = props.string("background", out.background);
    out.border = props.boolean("border", out.border);
    out.border_width =
        static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.radius_tl = static_cast<float>(props.number("radius_tl", out.radius_tl));
    out.radius_tr = static_cast<float>(props.number("radius_tr", out.radius_tr));
    out.radius_br = static_cast<float>(props.number("radius_br", out.radius_br));
    out.radius_bl = static_cast<float>(props.number("radius_bl", out.radius_bl));
    out.scroll = scroll::from_props(props, out.scroll);
    // The container owns its viewport size; don't let the shared scroll parser
    // apply the width/height twice through the Element API.
    out.scroll.viewport_width = 0.0f;
    out.scroll.viewport_height = 0.0f;
    out.scroll.padding = 0.0f;
    out.scroll.gap = 0.0f;
    return out;
}

Element build_containers(Ui&, const Props& props) {
    return containers::ui::build(to_containers_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(containers, build_containers)
