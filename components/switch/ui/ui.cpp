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

#include "SwitchUi.hpp"

#include <bamboo/component/entry.hpp>
#include <bamboo/components/switch/SwitchApi.hpp>

namespace bamboo::toggle::ui {

Element build(const SwitchProps& props) { return ::bamboo::toggle::build(props); }

Element build(const SwitchProps& props, Ui& ui) { return ::bamboo::toggle::build(props, ui); }

} // namespace bamboo::toggle::ui

namespace {

using namespace bamboo;

toggle::SwitchProps to_switch_props(const Props& props) {
    toggle::SwitchProps out;
    out.checked = props.boolean("checked", out.checked);
    out.width = static_cast<float>(props.number("width", out.width));
    out.height = static_cast<float>(props.number("height", out.height));
    out.radius = static_cast<float>(props.number("radius", out.radius));
    out.track_color = props.string("track_color", out.track_color);
    out.track_on_color = props.string("track_on_color", out.track_on_color);
    out.border_width = static_cast<float>(props.number("border_width", out.border_width));
    out.border_color = props.string("border_color", out.border_color);
    out.inset = static_cast<float>(props.number("inset", out.inset));
    out.thumb_size = static_cast<float>(props.number("thumb_size", out.thumb_size));
    out.thumb_radius = static_cast<float>(props.number("thumb_radius", out.thumb_radius));
    out.thumb_color = props.string("thumb_color", out.thumb_color);
    out.thumb_on_color = props.string("thumb_on_color", out.thumb_on_color);
    out.thumb = props.string("thumb", out.thumb);
    out.thumb_content_size =
        static_cast<float>(props.number("thumb_content_size", out.thumb_content_size));
    out.thumb_content_color = props.string("thumb_content_color", out.thumb_content_color);
    out.disabled = props.boolean("disabled", out.disabled);
    return out;
}

Element build_switch(Ui& ui, const Props& props) {
    return toggle::ui::build(to_switch_props(props), ui);
}

} // namespace

BAMBOO_COMPONENT_ENTRY(switch, build_switch)
