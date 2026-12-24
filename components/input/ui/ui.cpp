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

#include "InputUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/input/InputApi.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>

namespace bamboo::field::ui {

Element build(const InputProps& props) { return field::build(props); }

} // namespace bamboo::field::ui

namespace {

using namespace bamboo;

field::InputProps to_input_props(const Props& props) {
    field::InputProps out;
    out.name = props.string("name", out.name);
    out.value = props.string("value", out.value);
    out.placeholder = props.string("placeholder", out.placeholder);
    out.size = static_cast<float>(props.number("size", out.size));
    out.weight = props.string("weight", out.weight);
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.padding_x = static_cast<float>(props.number("padding_x", out.padding_x));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.border = static_cast<float>(props.number("border", out.border));
    out.border_width =
        static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.background = props.string("background", out.background);
    out.text_color = props.string("text_color", out.text_color);
    out.placeholder_color = props.string("placeholder_color", out.placeholder_color);
    out.focused = props.boolean("focused", out.focused);
    out.disabled = props.boolean("disabled", out.disabled);
    out.enable_select_all = props.boolean("enable_select_all", out.enable_select_all);
    out.enable_copy = props.boolean("enable_copy", out.enable_copy);
    out.enable_cut = props.boolean("enable_cut", out.enable_cut);
    out.enable_paste = props.boolean("enable_paste", out.enable_paste);
    out.ime_enabled = props.boolean("ime_enabled", out.ime_enabled);
    out.scroll = scroll::from_props(props, out.scroll);
    // The input owns its viewport dimensions; keep only the shared scroll and
    // scrollbar behavior from the scroll component's prop names.
    out.scroll.viewport_width = 0.0f;
    out.scroll.viewport_height = 0.0f;
    out.scroll.padding = 0.0f;
    out.scroll.gap = 0.0f;
    out.shadow = shadow::from_props(props);
    return out;
}

Element build_input(Ui&, const Props& props) {
    return field::ui::build(to_input_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(input, build_input)
