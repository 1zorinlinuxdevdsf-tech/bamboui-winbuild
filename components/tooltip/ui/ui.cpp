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

#include "TooltipUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/tooltip/TooltipApi.hpp>

namespace bamboo::tooltip::ui {

Element build(const TooltipProps& props) { return ::bamboo::tooltip::build(props); }

} // namespace bamboo::tooltip::ui

namespace {

using namespace bamboo;

tooltip::TooltipProps to_tooltip_props(const Props& props) {
    tooltip::TooltipProps out;
    out.value = props.string("value", out.value);
    out.size = static_cast<float>(props.number("size", out.size));
    out.weight = props.string("weight", out.weight);
    out.compact = props.boolean("compact", out.compact);
    out.delay = static_cast<float>(props.number("delay", out.delay));
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.padding_x = static_cast<float>(props.number("padding_x", out.padding_x));
    out.padding_y = static_cast<float>(props.number("padding_y", out.padding_y));
    out.background = props.string("background", out.background);
    out.text_color = props.string("text_color", out.text_color);
    out.border = props.boolean("border", out.border);
    out.border_width =
        static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.radius_tl = static_cast<float>(props.number("radius_tl", out.radius_tl));
    out.radius_tr = static_cast<float>(props.number("radius_tr", out.radius_tr));
    out.radius_br = static_cast<float>(props.number("radius_br", out.radius_br));
    out.radius_bl = static_cast<float>(props.number("radius_bl", out.radius_bl));
    out.shadow = shadow::from_props(props);
    return out;
}

Element build_tooltip(Ui&, const Props& props) {
    return tooltip::ui::build(to_tooltip_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(tooltip, build_tooltip)
