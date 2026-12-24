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

#include <bamboo/components/switch/SwitchApi.hpp>

#include <bamboo/anim/anim.hpp>
#include <bamboo/components/icon/IconPack.hpp>
#include <bamboo/components/switch/SwitchLogic.hpp>
#include <bamboo/components/switch/SwitchSyntax.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <utility>

namespace bamboo::toggle {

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

// `t` is the eased progress of the toggle, 0 for off and 1 for on. The
// component owns the geometry: the clip only says how fast it travels there.
Element build_switch(const SwitchProps& props, Ui* ui, const Element* content) {
    const SwitchProps values = logic::resolve(props);
    const float target = values.checked ? 1.0f : 0.0f;
    AnimStep step(target);
    if (ui) step = ui->anim().step("switch", "state", target);
    const float t = std::clamp(step.t(), 0.0f, 1.0f);

    const Theme& theme = Theme::current();
    const Color track_off = syntax::color(values.track_color, theme.surface_alt);
    const Color track_on = syntax::color(values.track_on_color, theme.primary);
    const Color thumb_off = syntax::color(values.thumb_color, theme.fg);
    const Color thumb_on = syntax::color(values.thumb_on_color, theme.primary_fg);

    Element root = div();
    syntax::apply(root, values);
    // A track in mid-flight is neither of its two colors: mixing here keeps the
    // transition in the component, where the palette lives.
    root.bg(mix(track_off, track_on, t));

    Element thumb = div()
                        .absolute()
                        .left(logic::thumb_x(values, t))
                        .top(logic::thumb_y(values))
                        .w(px(values.thumb_size))
                        .h(px(values.thumb_size))
                        .shrink(0.0f)
                        .items_center()
                        .justify_center()
                        .bg(mix(thumb_off, thumb_on, t))
                        .rounded(values.thumb_radius);

    if (content) {
        thumb.child(*content);
    } else if (const std::string svg = thumb_svg(values.thumb); !svg.empty()) {
        Element mark = div()
                           .w(px(values.thumb_content_size))
                           .h(px(values.thumb_content_size))
                           .shrink(0.0f);
        mark.icon_svg(std::move(svg));
        mark.icon_tint(syntax::content_color(values));
        thumb.child(mark);
    }

    root.child(thumb);

    if (!values.disabled) {
        // Controlled: report the next value and wait for a rebuild, exactly
        // like the checkbox and the slider.
        root.on_click([values] {
            if (values.on_change) values.on_change(!values.checked);
        });
    }

    return root;
}

} // namespace

std::string thumb_svg(std::string_view thumb) {
    const std::string_view value = trim(thumb);
    if (value.empty()) return {};
    if (value.front() == '<') return std::string(value);
    if (const std::string* found = icons::IconPack::instance().find(value)) return *found;
    return {};
}

Element build(const SwitchProps& props) { return build_switch(props, nullptr, nullptr); }

Element build(const SwitchProps& props, Element content) {
    return build_switch(props, nullptr, &content);
}

Element build(const SwitchProps& props, Ui& ui) { return build_switch(props, &ui, nullptr); }

Element build(const SwitchProps& props, Element content, Ui& ui) {
    return build_switch(props, &ui, &content);
}

Props to_props(const SwitchProps& props) {
    Props out;
    out.set("checked", props.checked);
    out.set("width", double(props.width));
    out.set("height", double(props.height));
    out.set("radius", double(props.radius));
    out.set("track_color", props.track_color);
    out.set("track_on_color", props.track_on_color);
    out.set("border_width", double(props.border_width));
    out.set("border_color", props.border_color);
    out.set("inset", double(props.inset));
    out.set("thumb_size", double(props.thumb_size));
    out.set("thumb_radius", double(props.thumb_radius));
    out.set("thumb_color", props.thumb_color);
    out.set("thumb_on_color", props.thumb_on_color);
    out.set("thumb", props.thumb);
    out.set("thumb_content_size", double(props.thumb_content_size));
    out.set("thumb_content_color", props.thumb_content_color);
    out.set("disabled", props.disabled);
    return out;
}

} // namespace bamboo::toggle
