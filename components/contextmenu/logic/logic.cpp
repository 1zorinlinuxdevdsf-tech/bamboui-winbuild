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

#include <bamboo/components/contextmenu/ContextMenuLogic.hpp>

#include <bamboo/ui/style.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>

namespace bamboo::menu::logic {

namespace {

std::string_view trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' ||
                              value.front() == '\n' || value.front() == '\r')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                              value.back() == '\n' || value.back() == '\r')) {
        value.remove_suffix(1);
    }
    return value;
}

} // namespace

IconSlot icon_slot(std::string_view position) {
    position = trim(position);
    if (position == "start" || position == "left") return IconSlot::Start;
    if (position == "end" || position == "right") return IconSlot::End;
    if (position == "top") return IconSlot::Top;
    if (position == "bottom") return IconSlot::Bottom;
    return IconSlot::None;
}

ContextMenuProps resolve(ContextMenuProps props) {
    const Theme& theme = Theme::current();

    props.padding = std::max(0.0f, props.padding);
    props.gap = std::max(0.0f, props.gap);
    props.width = std::max(0.0f, props.width);
    props.min_width = std::max(0.0f, props.min_width);
    if (props.width <= 0.0f) props.width = props.min_width;
    props.width = std::max(props.width, props.min_width);

    props.border_width = props.border ? std::max(0.0f, props.border_width) : 0.0f;
    props.radius = props.radius < 0.0f ? theme.radius_md : std::max(0.0f, props.radius);
    const auto corner = [&](float value) {
        return value < 0.0f ? props.radius : std::max(0.0f, value);
    };
    props.radius_tl = corner(props.radius_tl);
    props.radius_tr = corner(props.radius_tr);
    props.radius_br = corner(props.radius_br);
    props.radius_bl = corner(props.radius_bl);


    props.item_height = std::max(1.0f, props.item_height);
    props.item_padding = std::max(0.0f, props.item_padding);
    props.item_radius = props.item_radius < 0.0f ? theme.radius_sm
                                                 : std::max(0.0f, props.item_radius);
    props.item_border_width =
        props.item_border ? std::max(0.0f, props.item_border_width) : 0.0f;
    props.item_text_size = std::clamp(props.item_text_size, 1.0f, 512.0f);
    props.item_icon_size = props.item_icon_size <= 0.0f ? 14.0f : props.item_icon_size;
    props.item_icon_size = std::min(props.item_icon_size, props.item_height);
    props.item_icon_gap = std::max(0.0f, props.item_icon_gap);
    props.item_shortcut_size = std::clamp(props.item_shortcut_size, 1.0f, 512.0f);
    props.separator_height = std::max(1.0f, props.separator_height);
    return props;
}

ResolvedItem resolve_item(const ContextMenuProps& menu, const MenuItem& item) {
    ResolvedItem out;
    out.label = item.label;
    out.value = option_value(item);
    out.icon = item.icon;
    out.icon_position = item.icon_position;
    out.icon_size = item.icon_size > 0.0f ? item.icon_size : menu.item_icon_size;
    out.icon_size = std::clamp(out.icon_size, 1.0f, menu.item_height);
    out.icon_offset_x = item.icon_offset_x;
    out.icon_offset_y = item.icon_offset_y;
    out.icon_color = item.icon_color.empty() ? menu.item_icon_color : item.icon_color;
    out.shortcut = item.shortcut;
    out.separator = item.separator;
    out.danger = item.danger;
    out.enabled = item.enabled;
    out.radius = item.radius < 0.0f ? menu.item_radius : std::max(0.0f, item.radius);
    out.border_width = item.border_width < 0.0f ? menu.item_border_width
                                               : std::max(0.0f, item.border_width);
    out.border_color =
        item.border_color.empty() ? menu.item_border_color : item.border_color;
    out.background = item.background.empty() ? menu.item_background : item.background;
    out.hover_background = item.hover_background.empty() ? menu.item_hover_background
                                                         : item.hover_background;
    out.text_color = item.text_color.empty() ? menu.item_text_color : item.text_color;
    if (item.danger) {
        // Danger rows inherit the theme's danger color unless they override it.
        if (out.text_color.empty()) out.text_color = "danger";
        if (out.icon_color.empty()) out.icon_color = "danger";
    }
    out.on_select = item.on_select;
    return out;
}

LabelInsets label_insets(const ContextMenuProps& menu, const ResolvedItem& item) {
    LabelInsets out{menu.item_padding, menu.item_padding};
    if (item.icon.empty()) return out;

    const IconSlot slot = icon_slot(item.icon_position);
    if (slot != IconSlot::Start && slot != IconSlot::End) return out;

    const float inset = menu.item_padding + item.icon_size + menu.item_icon_gap;
    if (slot == IconSlot::Start) {
        out.left = inset;
    } else {
        out.right = inset;
    }
    return out;
}

Placement icon_placement(const ContextMenuProps& menu, const ResolvedItem& item,
                         float item_width) {
    Placement out;
    const float centred_y = (menu.item_height - item.icon_size) * 0.5f;
    const float centred_x = (item_width - item.icon_size) * 0.5f;

    switch (icon_slot(item.icon_position)) {
        case IconSlot::Start:
            out.left = menu.item_padding;
            out.top = centred_y;
            break;
        case IconSlot::End:
            out.left = item_width - menu.item_padding - item.icon_size;
            out.top = centred_y;
            break;
        case IconSlot::Top:
            out.left = centred_x;
            out.top = menu.item_padding;
            break;
        case IconSlot::Bottom:
            out.left = centred_x;
            out.top = menu.item_height - menu.item_padding - item.icon_size;
            break;
        case IconSlot::None:
            out.left = centred_x;
            out.top = centred_y;
            break;
    }

    out.left += item.icon_offset_x;
    out.top += item.icon_offset_y;
    return out;
}

std::string option_value(const MenuItem& item) {
    return item.value.empty() ? item.label : item.value;
}

} // namespace bamboo::menu::logic
