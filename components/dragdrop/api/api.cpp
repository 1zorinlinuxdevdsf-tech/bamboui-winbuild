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

#include <bamboo/components/dragdrop/DragDropLogic.hpp>
#include <bamboo/components/dragdrop/DragDropSyntax.hpp>
#include <bamboo/core/app.hpp>

#include <utility>

namespace bamboo::dragdrop {

Element build(const DragDropProps& props) {
    const DragDropProps values = logic::resolve(props);

    Element root = div();
    syntax::apply(root, values);
    return root;
}

Element& apply(Element& node, const DragDropProps& props) {
    syntax::attach(node, logic::resolve(props));
    return node;
}

Element& on_drop(Element& node, std::function<void(const DropEvent&)> handler) {
    return node.on_drop(std::move(handler));
}

Props to_props(const DragDropProps& props) {
    Props out;
    out.set("mode", props.mode);
    out.set("key", props.key);
    out.set("group", props.group);
    out.set("accepts", props.accepts);
    out.set("enabled", props.enabled);
    out.set("width", double(props.width));
    out.set("height", double(props.height));
    out.set("padding", double(props.padding));
    out.set("gap", double(props.gap));
    out.set("direction", props.direction);
    out.set("align", props.align);
    out.set("justify", props.justify);
    out.set("background", props.background);
    out.set("border", props.border);
    out.set("border_width", double(props.border_width));
    out.set("border_color", props.border_color);
    out.set("radius", double(props.radius));
    out.set("clip", props.clip);
    return out;
}

} // namespace bamboo::dragdrop
