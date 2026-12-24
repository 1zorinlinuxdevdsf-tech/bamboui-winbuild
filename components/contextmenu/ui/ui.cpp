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

#include "ContextMenuUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>

namespace bamboo::menu::ui {

Element build(const ContextMenuProps& props) { return ::bamboo::menu::build(props); }

} // namespace bamboo::menu::ui

namespace {

using namespace bamboo;

menu::ContextMenuProps to_menu_props(const Props& props) {
    menu::ContextMenuProps out;
    out.width = static_cast<float>(props.number("width", out.width));
    out.min_width = static_cast<float>(props.number("min_width", out.min_width));
    out.padding = static_cast<float>(props.number("padding", out.padding));
    out.gap = static_cast<float>(props.number("gap", out.gap));
    out.background = props.string("background", out.background);
    out.border = props.boolean("border", out.border);
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.radius_tl = static_cast<float>(props.number("radius_tl", out.radius_tl));
    out.radius_tr = static_cast<float>(props.number("radius_tr", out.radius_tr));
    out.radius_br = static_cast<float>(props.number("radius_br", out.radius_br));
    out.radius_bl = static_cast<float>(props.number("radius_bl", out.radius_bl));
    out.item_height = static_cast<float>(props.number("item_height", out.item_height));
    out.item_padding = static_cast<float>(props.number("item_padding", out.item_padding));
    out.item_radius = static_cast<float>(props.number("item_radius", out.item_radius));
    out.item_border = props.boolean("item_border", out.item_border);
    out.item_border_width =
        static_cast<float>(props.number("item_border_width", out.item_border_width));
    out.item_border_color = props.string("item_border_color", out.item_border_color);
    out.item_background = props.string("item_background", out.item_background);
    out.item_hover_background =
        props.string("item_hover_background", out.item_hover_background);
    out.item_text_color = props.string("item_text_color", out.item_text_color);
    out.item_text_size = static_cast<float>(props.number("item_text_size", out.item_text_size));
    out.item_weight = props.string("item_weight", out.item_weight);
    out.item_icon_size = static_cast<float>(props.number("item_icon_size", out.item_icon_size));
    out.item_icon_gap = static_cast<float>(props.number("item_icon_gap", out.item_icon_gap));
    out.item_icon_color = props.string("item_icon_color", out.item_icon_color);
    out.item_shortcut_size =
        static_cast<float>(props.number("item_shortcut_size", out.item_shortcut_size));
    out.item_shortcut_color = props.string("item_shortcut_color", out.item_shortcut_color);
    out.separator_height =
        static_cast<float>(props.number("separator_height", out.separator_height));
    out.separator_color = props.string("separator_color", out.separator_color);
    out.shadow = shadow::from_props(props);
    return out;
}

Element build_contextmenu(Ui&, const Props& props) {
    return menu::ui::build(to_menu_props(props));
}

} // namespace

BAMBOO_COMPONENT_ENTRY(contextmenu, build_contextmenu)
