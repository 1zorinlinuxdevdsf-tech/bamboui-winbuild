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

#include "ButtonUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/button/ButtonApi.hpp>

namespace bamboo::button::ui {

Element build(const ButtonProps& props) { return ::bamboo::button::build(props); }

} // namespace bamboo::button::ui

namespace {

using namespace bamboo;

button::ButtonProps to_button_props(const Props& props) {
    button::ButtonProps out;
    out.value = props.string("value", out.value);
    out.size = static_cast<float>(props.number("size", out.size));
    out.weight = props.string("weight", out.weight);
    out.leading = static_cast<float>(props.number("leading", out.leading));
    out.width = static_cast<float>(props.number("width", out.width));
    out.fit_content = props.boolean("fit_content", out.fit_content);
    out.height = static_cast<float>(props.number("height", out.height));
    out.padding_x = static_cast<float>(props.number("padding_x", out.padding_x));
    out.padding_left = static_cast<float>(props.number("padding_left", out.padding_left));
    out.padding_right = static_cast<float>(props.number("padding_right", out.padding_right));
    out.compact = props.boolean("compact", out.compact);
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.border = props.boolean("border", out.border);
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.background = props.string("background", out.background);
    out.text_color = props.string("text_color", out.text_color);
    out.align = props.string("align", out.align);
    out.text_x = static_cast<float>(props.number("text_x", out.text_x));
    out.text_y = static_cast<float>(props.number("text_y", out.text_y));
    out.hover = props.boolean("hover", out.hover);
    out.hover_background = props.string("hover_background", out.hover_background);
    out.hover_border_color = props.string("hover_border_color", out.hover_border_color);
    out.hover_text_color = props.string("hover_text_color", out.hover_text_color);
    out.shadow = shadow::from_props(props);
    return out;
}

Element build_button(Ui&, const Props& props) {
    return button::ui::build(to_button_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(button, build_button)
