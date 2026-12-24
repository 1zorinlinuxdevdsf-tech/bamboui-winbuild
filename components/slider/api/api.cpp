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

#include <bamboo/components/slider/SliderApi.hpp>

#include <bamboo/anim/Motion.hpp>
#include <bamboo/components/slider/SliderLogic.hpp>
#include <bamboo/components/slider/SliderSyntax.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <string>

namespace bamboo::slider {

namespace {

Element build_slider_impl(const SliderProps& props, Ui* ui) {
    const SliderProps values = logic::resolve(props);
    const Theme& theme = Theme::current();
    float fraction = logic::fraction(values);
    if (ui) {
        const AnimStep step = ui->anim().step("slider", "state", fraction);
        fraction = std::clamp(step.t(), 0.0f, 1.0f);
    }
    const bool vertical = values.orientation == SliderOrientation::Vertical;
    const float track_x = vertical ? (values.width - values.track_height) * 0.5f : 0.0f;
    const float track_y = vertical ? 0.0f : (values.height - values.track_height) * 0.5f;
    const float thumb_x = vertical
                              ? (values.width - values.thumb_size) * 0.5f
                              : std::clamp(fraction * values.width - values.thumb_size * 0.5f,
                                           0.0f, values.width - values.thumb_size);
    const float thumb_y = vertical
                              ? std::clamp((1.0f - fraction) * values.height -
                                               values.thumb_size * 0.5f,
                                           0.0f, values.height - values.thumb_size)
                              : (values.height - values.thumb_size) * 0.5f;
    const float cube_radius = values.radius < 0.0f ? theme.radius_xs : values.radius;
    const float track_radius =
        values.shape == SliderShape::Oval
            ? values.track_height * 0.5f
            : std::min(cube_radius, values.track_height * 0.5f);
    const float thumb_radius =
        values.shape == SliderShape::Oval
            ? values.thumb_size * 0.5f
            : std::min(cube_radius, values.thumb_size * 0.5f);

    Element root = div();
    syntax::apply(root, values);

    Element track = div()
                        .absolute()
                        .left(track_x)
                        .top(track_y)
                        .w(px(vertical ? values.track_height : values.width))
                        .h(px(vertical ? values.height : values.track_height))
                        .bg(theme.surface_alt)
                        .rounded(track_radius);
    Element fill = vertical
                       ? div()
                             .absolute()
                             .left(0.0f)
                             .bottom(0.0f)
                             .w(px(values.track_height))
                             .h(pct(fraction * 100.0f))
                             .bg(theme.primary)
                             .rounded(track_radius)
                       : div()
                             .absolute()
                             .left(0.0f)
                             .top(0.0f)
                             .w(pct(fraction * 100.0f))
                             .h(px(values.track_height))
                             .bg(theme.primary)
                             .rounded(track_radius);
    track.child(fill);

    Element thumb = div()
                        .absolute()
                        .left(thumb_x)
                        .top(thumb_y)
                        .w(px(values.thumb_size))
                        .h(px(values.thumb_size))
                        .bg(theme.fg)
                        .border(1.0f, theme.border)
                        .rounded(thumb_radius);

    root.drag_vertical(vertical);
    if (!values.disabled) {
        root.on_drag([values](float normalized) {
            const float next = logic::value_at(values, normalized);
            if (values.on_change) values.on_change(next);
        });
    }

    if (ui) {
        const std::string hover_clip(ui->components().animation("slider", "hover_thumb"));
        if (!hover_clip.empty()) {
            anim::motion_hover(*ui, thumb, "slider", "hover_thumb", hover_clip);
        }
        const std::string press_clip(ui->components().animation("slider", "press_thumb"));
        if (!press_clip.empty()) {
            anim::motion_press(*ui, thumb, "slider", "press_thumb", press_clip);
        }
    }

    root.child(track);
    root.child(thumb);
    return root;
}

} // namespace

Element build(const SliderProps& props) { return build_slider_impl(props, nullptr); }

Element build(const SliderProps& props, Ui& ui) { return build_slider_impl(props, &ui); }

} // namespace bamboo::slider
