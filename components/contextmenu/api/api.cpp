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

#include <bamboo/components/contextmenu/ContextMenuApi.hpp>

#include <bamboo/components/button/ButtonApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuLogic.hpp>
#include <bamboo/components/contextmenu/ContextMenuSyntax.hpp>
#include <bamboo/components/icon/IconPack.hpp>
#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/ui/style.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <string_view>

namespace bamboo::menu {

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

std::string icon_svg(std::string_view icon) {
    const std::string_view value = trim(icon);
    if (value.empty()) return {};
    if (value.front() == '<') return std::string(value);
    if (const std::string* found = icons::IconPack::instance().find(value)) return *found;
    return {};
}

Element build(const ContextMenuProps& props) {
    const ContextMenuProps values = logic::resolve(props);
    // Rows fit the panel's content box, outline included: a wider row would
    // poke over the panel's own border.
    const float item_width = std::max(
        1.0f, values.width - values.padding * 2.0f - values.border_width * 2.0f);

    Element root = div();
    syntax::apply(root, values);

    for (const MenuItem& item : values.items) {
        const ResolvedItem row = logic::resolve_item(values, item);

        if (row.separator) {
            // Grouping hairline: a full row of empty space with a thin line in
            // the middle, inset like the labels so groups read as sections.
            Element line_box = div()
                                   .w(px(item_width))
                                   .h(px(values.separator_height))
                                   .shrink(0.0f)
                                   .flex()
                                   .items_center()
                                   .px(values.item_padding);
            line_box.child(div().h(px(1.0f)).grow(1.0f).basis(px(0.0f)).bg(
                syntax::color(values.separator_color, Theme::current().border)));
            root.child(line_box);
            continue;
        }

        Element surface = div()
                              .w(px(item_width))
                              .h(px(values.item_height))
                              .shrink(0.0f)
                              .opacity(row.enabled ? 1.0f : 0.5f);

        // The row's label, hover paint and outline are a real button: the same
        // component an app uses anywhere else.
        surface.child(button::build(syntax::item_button(values, row, item_width)));

        if (const std::string svg = icon_svg(row.icon); !svg.empty()) {
            const logic::Placement place = logic::icon_placement(values, row, item_width);
            Element mark = div()
                               .absolute()
                               .left(place.left)
                               .top(place.top)
                               .w(px(row.icon_size))
                               .h(px(row.icon_size))
                               .shrink(0.0f);
            mark.icon_svg(svg);
            mark.icon_tint(syntax::color(
                row.icon_color, syntax::color(row.text_color, Theme::current().fg)));
            surface.child(mark);
        }

        if (!row.shortcut.empty()) {
            // The keyboard hint sits at the trailing edge, muted and never
            // sharing a line with the label (the label reserves its width).
            const float shortcut_w =
                txt::api::measure(row.shortcut, values.item_shortcut_size).width;
            Element holder = div()
                                 .absolute()
                                 .right(values.item_padding)
                                 .top(0.0f)
                                 .bottom(0.0f)
                                 .w(px(shortcut_w + 1.0f))
                                 .flex()
                                 .items_center()
                                 .shrink(0.0f);
            Element hint = text(row.shortcut);
            hint.text_size(values.item_shortcut_size);
            hint.text_wrap(TextWrap::NoWrap).line_clamp(1);
            hint.text_color(syntax::color(values.item_shortcut_color,
                                          Theme::current().fg_muted));
            holder.child(hint);
            surface.child(holder);
        }

        if (row.enabled) {
            // Clicking the label, the icon or the padding all select the row:
            // the button and the icon have no handler of their own.
            const ResolvedItem pressed = row;
            surface.on_click([pressed] {
                if (pressed.on_select) pressed.on_select();
            });
        }

        root.child(surface);
    }

    return root;
}

Props to_props(const ContextMenuProps& props) {
    Props out;
    out.set("width", double(props.width));
    out.set("min_width", double(props.min_width));
    out.set("padding", double(props.padding));
    out.set("gap", double(props.gap));
    out.set("background", props.background);
    out.set("border", props.border);
    out.set("border_width", double(props.border_width));
    out.set("border_color", props.border_color);
    out.set("radius", double(props.radius));
    out.set("radius_tl", double(props.radius_tl));
    out.set("radius_tr", double(props.radius_tr));
    out.set("radius_br", double(props.radius_br));
    out.set("radius_bl", double(props.radius_bl));
    out.set("item_height", double(props.item_height));
    out.set("item_padding", double(props.item_padding));
    out.set("item_radius", double(props.item_radius));
    out.set("item_border", props.item_border);
    out.set("item_border_width", double(props.item_border_width));
    out.set("item_border_color", props.item_border_color);
    out.set("item_background", props.item_background);
    out.set("item_hover_background", props.item_hover_background);
    out.set("item_text_color", props.item_text_color);
    out.set("item_text_size", double(props.item_text_size));
    out.set("item_weight", props.item_weight);
    out.set("item_icon_size", double(props.item_icon_size));
    out.set("item_icon_gap", double(props.item_icon_gap));
    out.set("item_icon_color", props.item_icon_color);
    out.set("item_shortcut_size", double(props.item_shortcut_size));
    out.set("item_shortcut_color", props.item_shortcut_color);
    out.set("separator_height", double(props.separator_height));
    out.set("separator_color", props.separator_color);
    shadow::write_props(out, props.shadow);
    return out;
}

} // namespace bamboo::menu
