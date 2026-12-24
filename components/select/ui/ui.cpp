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

#include "SelectUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/select/SelectApi.hpp>

namespace bamboo::select::ui {

Element build(Ui& ui, const SelectProps& props) {
    return ::bamboo::select::build(ui, props);
}

} // namespace bamboo::select::ui

namespace {

using namespace bamboo;

select::SelectProps to_select_props(const Props& props) {
    select::SelectProps out;
    out.name = props.string("name", out.name);
    out.value = props.string("value", out.value);
    out.placeholder = props.string("placeholder", out.placeholder);
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.background = props.string("background", out.background);
    out.text_color = props.string("text_color", out.text_color);
    out.placeholder_color = props.string("placeholder_color", out.placeholder_color);
    out.text_size = static_cast<float>(props.number("text_size", out.text_size));
    out.weight = props.string("weight", out.weight);
    out.padding_x = static_cast<float>(props.number("padding_x", out.padding_x));
    out.chevron = props.string("chevron", out.chevron);
    out.chevron_size = static_cast<float>(props.number("chevron_size", out.chevron_size));
    out.chevron_color = props.string("chevron_color", out.chevron_color);
    out.chevron_padding =
        static_cast<float>(props.number("chevron_padding", out.chevron_padding));
    out.menu_offset = static_cast<float>(props.number("menu_offset", out.menu_offset));
    out.selected_background =
        props.string("selected_background", out.selected_background);
    out.shadow = shadow::from_props(props);
    return out;
}

Element build_select(Ui& ui, const Props& props) {
    return select::ui::build(ui, to_select_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(select, build_select)
