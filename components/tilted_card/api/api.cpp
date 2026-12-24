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

#include <bamboo/components/tilted_card/TiltedCardApi.hpp>
#include <bamboo/components/tilted_card/TiltedCardLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>
#include <cmath>
#include <memory>

namespace bamboo::tiltedcard {

namespace {
constexpr Color kCaptionBg = Color{255, 255, 255, 255};
constexpr Color kCaptionFg = Color{24, 24, 27, 255};
constexpr Color kCaptionRing = Color{24, 24, 27, 20};
constexpr Color kShadowColor = Color{0, 0, 0, 140};
constexpr float kCaptionMarginLeft = 14.0f;
constexpr float kCaptionMarginTop = 16.0f;
constexpr float kCaptionPadX = 9.0f;
constexpr float kCaptionPadY = 5.0f;
constexpr float kCaptionRadius = 7.0f;
constexpr float kCaptionFont = 12.0f;

struct TiltedTimer : std::enable_shared_from_this<TiltedTimer> {
    std::shared_ptr<TiltedCardState> state;
    TiltedCardProps props;
    Ui* ui = nullptr;
    double last_now = -1.0;
    bool scheduled = false;

    void ensure() {
        if (!ui || !ui->anim().live() || scheduled || props.paused) return;
        scheduled = true;
        auto self = shared_from_this();
        ui->schedule_after(1.0f / std::max(1.0f, 60.0f), [self]() {
            self->scheduled = false;
            if (!self->ui || !self->ui->anim().live()) return;
            const double now = self->ui->anim().now();
            if (self->last_now < 0.0) self->last_now = now;
            const double dt = std::clamp(now - self->last_now, 0.0, 0.05);
            self->last_now = now;
            const bool busy = self->state->step(dt, self->props);
            if (busy || self->state->pointer_inside) self->ensure();
            else self->last_now = -1.0;
        });
    }
};
} // namespace

TiltedCardBuild build_with_state(const TiltedCardProps& props, Ui* ui) {
    const Theme& th = Theme::current();
    auto state = std::make_shared<TiltedCardState>();
    const float radius = props.radius < 0.0f ? th.radius_md : props.radius;
    const Color surface = shadersurface::resolve_color(props.surface, th.surface);
    const Color border = shadersurface::resolve_color(props.border_color, th.border);
    const Color title_c = shadersurface::resolve_color(props.title_color, th.fg);
    const Color sub_c = shadersurface::resolve_color(props.subtitle_color, th.fg_muted);
    const float cw = std::max(1.0f, props.container_width);
    const float ch = std::max(1.0f, props.container_height);
    const float iw = std::max(1.0f, props.image_width);
    const float ih = std::max(1.0f, props.image_height);
    if (props.intro) {
        state->rotate_x.set(16.0f);
        state->translate_y.set(22.0f);
        state->opacity.set(0.0f);
        state->opacity_value = 0.0f;
        state->intro_started = true;
    }

    Element root = div();
    root.w(px(cw)).h(px(ch)).flex().items_center().justify_center();

    // Shadow layer: absolute centered silhouette with blur(20px), driven by
    // the projected tilt/lift like the original CSS shadow.
    Element shadow_wrap = div();
    shadow_wrap.absolute().left(0).top(0).w(px(cw)).h(px(ch)).flex().items_center()
        .justify_center().ignore_pointer();
    Element shadow = div();
    shadow.w(px(iw)).h(px(ih)).rounded(radius).bg(kShadowColor);
    auto paint_shadow = [props, state](Style& s) {
        logic::apply_shadow_style(s, props, *state);
    };
    paint_shadow(shadow.style());
    shadow.bind_style(paint_shadow, {&state->shadow_offset_x, &state->shadow_offset_y,
                                     &state->shadow_scale_x, &state->shadow_scale_y,
                                     &state->shadow_opacity});
    shadow_wrap.child(shadow);
    root.child(shadow_wrap);

    Element body = div();
    body.w(px(iw)).h(px(ih)).rounded(radius).bg(surface).border(1.0f, border).clip();
    auto paint_tilt = [props, state](Style& s) {
        logic::apply_tilt_style(s, props, *state);
    };
    paint_tilt(body.style());
    body.bind_style(paint_tilt, {&state->rotate_x, &state->rotate_y, &state->scale,
                                 &state->lift, &state->translate_y, &state->opacity,
                                 &state->press});

    Element content = div();
    content.flex_col().gap(6.0f).p(std::max(0.0f, props.padding));
    content.w(pct(100.0f)).h(pct(100.0f));
    if (!props.title.empty()) {
        Element title = text(props.title);
        title.text_size(std::max(6.0f, props.title_size))
            .font_weight(FontWeight::SemiBold)
            .text_color(title_c)
            .text_selectable(false)
            .text_wrap(TextWrap::NoWrap).line_clamp(1);
        content.child(title);
    }
    if (!props.subtitle.empty()) {
        Element sub = text(props.subtitle);
        sub.text_size(std::max(6.0f, props.subtitle_size))
            .text_color(sub_c)
            .text_selectable(false)
            .leading(1.3f);
        content.child(sub);
    }
    body.child(content);

    Element glare = div();
    glare.absolute().left(0).top(0).w(px(iw)).h(px(ih)).ignore_pointer();
    auto paint_glare = [props, state](Style& s) {
        logic::apply_glare_style(s, props, *state);
    };
    paint_glare(glare.style());
    glare.bind_style(paint_glare, {&state->glare, &state->glare_x, &state->glare_y,
                                   &state->lift, &state->opacity});
    body.child(glare);
    root.child(body);

    Element caption;
    if (props.show_tooltip && !props.caption_text.empty()) {
        caption = div();
        caption.absolute().left(kCaptionMarginLeft).top(kCaptionMarginTop)
            .px(kCaptionPadX).py(kCaptionPadY).rounded(kCaptionRadius).bg(kCaptionBg)
            .border(1.0f, kCaptionRing).ignore_pointer();
        Element cap_text = text(props.caption_text);
        cap_text.text_size(kCaptionFont).font_weight(FontWeight::Medium)
            .text_color(kCaptionFg).text_selectable(false).text_wrap(TextWrap::NoWrap)
            .line_clamp(1);
        caption.child(cap_text);
        auto paint_caption = [props, state](Style& s) {
            logic::apply_caption_style(s, props, *state);
        };
        paint_caption(caption.style());
        caption.bind_style(paint_caption, {&state->caption_opacity, &state->caption_offset_x,
                                          &state->caption_offset_y, &state->caption_rotation});
        root.child(caption);
    }

    auto timer = std::make_shared<TiltedTimer>();
    timer->state = state;
    timer->props = props;
    timer->ui = ui;
    root.on_hover_enter([timer]() { timer->ensure(); });
    root.on_hover_move([state, timer, cw, ch](float x, float y) {
        state->move(x, y, cw, ch);
        timer->ensure();
    });
    root.on_hover_leave([state, timer]() {
        state->leave();
        timer->ensure();
    });
    timer->ensure();
    return {root, state};
}

Element build(const TiltedCardProps& props, Ui* ui) { return build_with_state(props, ui).element; }

} // namespace bamboo::tiltedcard
