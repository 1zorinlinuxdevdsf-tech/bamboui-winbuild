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

#include <bamboo/components/select/SelectApi.hpp>

#include <bamboo/anim/Motion.hpp>
#include <bamboo/components/button/ButtonApi.hpp>
#include <bamboo/components/contextmenu/ContextMenuApi.hpp>
#include <bamboo/components/select/SelectLogic.hpp>
#include <bamboo/components/select/SelectSyntax.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/style.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <functional>
#include <utility>

namespace bamboo::select {

std::string open_key(const SelectProps& props) { return props.name + ".open"; }

Element build(Ui& ui, const SelectProps& props) {
    const SelectProps values = logic::resolve(props);
    const std::string key = open_key(values);
    const bool open = ui.state().get_bool(key, false);

    Element root = div().flex_col().w(px(values.width)).shrink(0.0f);

    Element field = div().w(px(values.width)).h(px(values.height)).shrink(0.0f);
    Element trigger = button::build(syntax::trigger_button(values));
    trigger.on_click([&ui, key, open] {
        ui.state().set_bool(key, !open);
        ui.request_repaint();
    });
    field.child(trigger);

    if (const std::string svg = menu::icon_svg(values.chevron); !svg.empty()) {
        Element chevron = div()
                              .absolute()
                              .right(values.chevron_padding)
                              .top((values.height - values.chevron_size) * 0.5f)
                              .w(px(values.chevron_size))
                              .h(px(values.chevron_size))
                              .shrink(0.0f);
        chevron.icon_svg(svg);
        chevron.icon_tint(syntax::color(
            values.chevron_color, syntax::color(values.text_color, Theme::current().fg)));
        field.child(chevron);
    }

    root.child(field);
    if (!open) return root;

    menu::ContextMenuProps panel = values.menu;
    if (panel.width <= 0.0f) panel.width = std::max(values.width, panel.min_width);

    for (menu::MenuItem& item : panel.items) {
        const std::string option = logic::option_value(item);
        if (logic::is_selected(values, item) && !values.selected_background.empty()) {
            item.background = values.selected_background;
        }
        // Choosing a row closes the panel, reports the value and then lets the
        // row's own handler run.
        const std::function<void()> own = item.on_select;
        item.on_select = [&ui, key, values, option, own] {
            ui.state().set_bool(key, false);
            if (values.on_change) values.on_change(option);
            if (own) own();
            ui.request_repaint();
        };
    }

    Element panel_el = menu::build(panel);
    panel_el.absolute()
        .left(0.0f)
        .top(values.height + values.menu_offset)
        .index(kOverlayIndex);
    // Clicking outside the list closes it, the same way an outside press closes
    // any other overlay.
    panel_el.on_click_outside([&ui, key] {
        ui.state().set_bool(key, false);
        ui.request_repaint();
    });
    // The dropdown panel owns the entrance clip bound to the "menu_drop" role;
    // the root select keeps its own hover/press motion from the generic roles.
    const std::string menu_clip(ui.components().animation("select", "menu_drop"));
    if (!menu_clip.empty()) {
        anim::motion_enter(ui, panel_el, "select", "menu_drop", menu_clip);
    }
    root.child(panel_el);
    return root;
}

void close(Ui& ui, const SelectProps& props) {
    ui.state().set_bool(open_key(props), false);
    ui.request_repaint();
}

Props to_props(const SelectProps& props) {
    Props out;
    out.set("name", props.name);
    out.set("value", props.value);
    out.set("placeholder", props.placeholder);
    out.set("width", double(props.width));
    out.set("height", double(props.height));
    out.set("radius", double(props.radius));
    out.set("border_width", double(props.border_width));
    out.set("border_color", props.border_color);
    out.set("background", props.background);
    out.set("text_color", props.text_color);
    out.set("placeholder_color", props.placeholder_color);
    out.set("text_size", double(props.text_size));
    out.set("weight", props.weight);
    out.set("padding_x", double(props.padding_x));
    out.set("chevron", props.chevron);
    out.set("chevron_size", double(props.chevron_size));
    out.set("chevron_color", props.chevron_color);
    out.set("chevron_padding", double(props.chevron_padding));
    out.set("menu_offset", double(props.menu_offset));
    out.set("selected_background", props.selected_background);
    shadow::write_props(out, props.shadow);
    return out;
}

} // namespace bamboo::select
