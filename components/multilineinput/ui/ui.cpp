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

#include "MultiLineInputUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/multilineinput/MultiLineInputApi.hpp>
#include <bamboo/components/scroll/ScrollApi.hpp>

namespace bamboo::multilineinput::ui {

Element build(const MultilineInputProps& props) { return multilineinput::build(props); }

} // namespace bamboo::multilineinput::ui

namespace {

using namespace bamboo;

multilineinput::MultilineInputProps to_multiline_props(const Props& props) {
    multilineinput::MultilineInputProps out;
    out.name = props.string("name", out.name);
    out.value = props.string("value", out.value);
    out.placeholder = props.string("placeholder", out.placeholder);
    out.size = static_cast<float>(props.number("size", out.size));
    out.weight = props.string("weight", out.weight);
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.min_width = static_cast<float>(props.number("min_width", out.min_width));
    out.min_height = static_cast<float>(props.number("min_height", out.min_height));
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
    // The multiline field owns its viewport dimensions; keep only the shared
    // scrollbar/scroll behavior from the scroll component's prop names.
    out.scroll.viewport_width = 0.0f;
    out.scroll.viewport_height = 0.0f;
    out.scroll.padding = 0.0f;
    out.scroll.gap = 0.0f;
    return out;
}

Element build_multiline_input(Ui&, const Props& props) {
    return multilineinput::ui::build(to_multiline_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(multilineinput, build_multiline_input)
