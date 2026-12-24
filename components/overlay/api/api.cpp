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

#include <bamboo/components/overlay/OverlayApi.hpp>

#include <bamboo/components/overlay/OverlayLogic.hpp>
#include <bamboo/components/overlay/OverlaySyntax.hpp>
#include <bamboo/core/app.hpp>

#include <string>
#include <utility>

namespace bamboo::overlay {

Element build(const OverlayProps& props) {
    const OverlayProps values = logic::resolve(props);

    Element root = div();
    if (!values.visible) return root;

    syntax::apply(root, values);
    return root;
}

Props to_props(const OverlayProps& props) {
    Props out;
    out.set("index", double(props.index));
    out.set("visible", props.visible);
    out.set("width", double(props.width));
    out.set("height", double(props.height));
    out.set("inset", double(props.inset));
    out.set("offset_x", double(props.offset_x));
    out.set("offset_y", double(props.offset_y));
    out.set("padding", double(props.padding));
    out.set("gap", double(props.gap));
    out.set("direction", props.direction);
    out.set("align", props.align);
    out.set("justify", props.justify);
    out.set("background", props.background);
    out.set("opacity", double(props.opacity));
    out.set("gradient_to", props.gradient_to);
    out.set("gradient_angle", double(props.gradient_angle));
    out.set("border", props.border);
    out.set("border_width", double(props.border_width));
    out.set("border_color", props.border_color);
    out.set("radius", double(props.radius));
    out.set("radius_tl", double(props.radius_tl));
    out.set("radius_tr", double(props.radius_tr));
    out.set("radius_br", double(props.radius_br));
    out.set("radius_bl", double(props.radius_bl));
    out.set("clip", props.clip);
    out.set("state_key", props.state_key);
    shadow::write_props(out, props.shadow);
    return out;
}

bool open(Ui& ui, std::string_view key) { return ui.state().get_bool(key, false); }

void set_open(Ui& ui, std::string_view key, bool value) {
    if (open(ui, key) == value) return;
    ui.state().set_bool(key, value);
    ui.request_repaint();
}

void show(Ui& ui, std::string_view key) { set_open(ui, key, true); }

void hide(Ui& ui, std::string_view key) { set_open(ui, key, false); }

void toggle(Ui& ui, std::string_view key) { set_open(ui, key, !open(ui, key)); }

void dismiss_on_outside(Element& panel, Ui& ui, std::string_view key) {
    Ui* ui_ptr = &ui;
    std::string state_key(key);
    panel.on_click_outside([ui_ptr, state_key] { hide(*ui_ptr, state_key); });
}

} // namespace bamboo::overlay
