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

#include <bamboo/components/checkbox/CheckboxApi.hpp>

#include <bamboo/anim/anim.hpp>
#include <bamboo/components/checkbox/CheckboxLogic.hpp>
#include <bamboo/components/checkbox/CheckboxSyntax.hpp>
#include <bamboo/components/icon/IconPack.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <utility>

namespace bamboo::checkbox {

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

std::string check_svg(std::string_view check) {
    const std::string_view name = trim(check);
    if (name.empty()) return std::string(logic::default_check_svg());
    if (name.front() == '<') return std::string(name);
    if (const std::string* found = icons::IconPack::instance().find(name)) return *found;
    return std::string(logic::default_check_svg());
}

Element build_box(const CheckboxProps& props, Ui* ui) {
    const CheckboxProps values = logic::resolve(props);
    const Theme& theme = Theme::current();

    // Always asks, even when unchecked: the instance keeps its identity across
    // rebuilds because every checkbox consumes its slot in the same order.
    const float target = values.checked ? 1.0f : 0.0f;
    AnimStep step(target);
    if (ui) step = ui->anim().step("checkbox", "state", target);

    Element root = div();
    syntax::apply(root, values);

    const float t = std::clamp(step.t(), 0.0f, 1.0f);
    // Keep the tick while it is on its way out: unchecking plays the same clip
    // backwards (the progress lands on 0), so the mark fades instead of
    // vanishing on the same frame the click arrives.
    if (values.checked || t > 0.0f) {
        Element mark =
            div().w(px(values.check_size)).h(px(values.check_size)).shrink(0.0f);
        mark.icon_svg(check_svg(values.check));
        mark.icon_tint(syntax::color(values.check_color, theme.primary));
        if (ui) {
            // Two channels of one motion: the tick fades in while it grows past
            // its size and settles. Both come from the clip, not from here.
            mark.opacity(t);
            const float scale = step.channel("scale", 1.0f);
            mark.anim_scale(scale > 0.0f ? scale : 1.0f);
        }
        root.child(mark);
    }

    if (!values.disabled) {
        // The box is controlled: it reports the next value and waits for a
        // rebuild, exactly like the slider reports its new position.
        root.on_click([values] {
            if (values.on_change) values.on_change(!values.checked);
        });
    }

    return root;
}

Element build(const CheckboxProps& props) { return build_box(props, nullptr); }

Element build(const CheckboxProps& props, Ui& ui) { return build_box(props, &ui); }

Props to_props(const CheckboxProps& props) {
    Props out;
    out.set("checked", props.checked);
    out.set("size", double(props.size));
    out.set("radius", double(props.radius));
    out.set("border_width", double(props.border_width));
    out.set("border_color", props.border_color);
    out.set("background", props.background);
    out.set("check", props.check);
    out.set("check_size", double(props.check_size));
    out.set("check_scale", double(props.check_scale));
    out.set("check_color", props.check_color);
    out.set("disabled", props.disabled);
    return out;
}

} // namespace bamboo::checkbox
