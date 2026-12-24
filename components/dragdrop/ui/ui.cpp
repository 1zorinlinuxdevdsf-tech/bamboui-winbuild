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

#include <bamboo/components/dragdrop/DragDropApi.hpp>

#include <bamboo/component/entry.hpp>

namespace {

using namespace bamboo;

dragdrop::DragDropProps to_dragdrop_props(const Props& props) {
    dragdrop::DragDropProps out;
    out.mode = props.string("mode", out.mode);
    out.key = props.string("key", out.key);
    out.group = props.string("group", out.group);
    out.accepts = props.string("accepts", out.accepts);
    out.enabled = props.boolean("enabled", out.enabled);
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.padding = static_cast<float>(props.number("padding", out.padding));
    out.gap = static_cast<float>(props.number("gap", out.gap));
    out.direction = props.string("direction", out.direction);
    out.align = props.string("align", out.align);
    out.justify = props.string("justify", out.justify);
    out.background = props.string("background", out.background);
    out.border = props.boolean("border", out.border);
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.clip = props.boolean("clip", out.clip);
    return out;
}

Element build_dragdrop(Ui&, const Props& props) {
    return dragdrop::build(to_dragdrop_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(dragdrop, build_dragdrop)
