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

#include <bamboo/components/spotlight_card/SpotlightCardApi.hpp>
#include <bamboo/components/spotlight_card/SpotlightCardLogic.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/theme.hpp>
#include <algorithm>
#include <cmath>
#include <memory>

namespace bamboo::spotlightcard {

namespace {
struct Palette {
    Color surface;
    Color border;
    Color shadow;
    Color light;
    float fill;
    float edge;
};
Palette palette_for(const std::string& name) {
    if (name == "light") {
        return {Color{255, 255, 255, 255}, Color{24, 24, 27, 26}, Color{24, 24, 27, 41},
                Color{24, 24, 27, 255}, 0.28f, 0.7f};
    }
    return {Color{17, 17, 17, 255}, Color{255, 255, 255, 20}, Color{0, 0, 0, 153},
            Color{255, 255, 255, 255}, 1.0f, 1.0f};
}

struct SpotlightTimer : std::enable_shared_from_this<SpotlightTimer> {
    std::shared_ptr<SpotlightCardState> state;
    SpotlightCardProps props;
    Ui* ui = nullptr;
    NodeId node_id = kInvalidNode;
    double last_now = -1.0;
    bool scheduled = false;

    void ensure() {
        if (!ui || !ui->anim().live() || props.paused || scheduled) return;
        scheduled = true;
        auto self = shared_from_this();
        ui->schedule_after(1.0f / std::max(1.0f, 60.0f), [self]() {
            self->scheduled = false;
            if (!self->ui || !self->ui->anim().live() || self->props.paused) return;
            const double now = self->ui->anim().now();
            if (self->last_now < 0.0) self->last_now = now;
            const double dt = std::clamp(now - self->last_now, 0.0, 0.05);
            self->last_now = now;
            if (self->node_id == kInvalidNode || self->node_id >= detail::frame().node_count()) return;
            const Rect rect = detail::frame().node(self->node_id).rect;
            const PointerPosition ptr = self->ui->pointer_position();
            if (rect.w > 0.0f && rect.h > 0.0f) {
                self->state->set_target(ptr.x - rect.x, ptr.y - rect.y, self->props.width,
                                        self->props.height, self->props.proximity, ptr.inside);
            }
            self->state->step(dt, self->props);
            self->ensure();
        });
    }
};
} // namespace

SpotlightCardBuild build_with_state(const SpotlightCardProps& props, Ui* ui) {
    const Theme& th = Theme::current();
    const Palette pal = palette_for(props.theme);
    auto state = std::make_shared<SpotlightCardState>();
    const float w = std::max(1.0f, props.width);
    const float h = std::max(1.0f, props.height);
    const float radius = props.radius < 0.0f ? th.radius_md : props.radius;
    const Color surface = shadersurface::resolve_color(props.surface, pal.surface);
    const Color border = shadersurface::resolve_color(props.border_color, pal.border);
    const Color spot = props.spotlight_color.empty()
                           ? pal.light
                           : shadersurface::resolve_color(props.spotlight_color, pal.light);
    const Color title_c = shadersurface::resolve_color(props.title_color, pal.light);
    const Color sub_c = shadersurface::resolve_color(props.subtitle_color, th.fg_muted);
    const bool beam = props.shape == "beam";

    Element card = div();
    card.w(px(w)).h(px(h)).rounded(radius).bg(surface).border(1.0f, border).clip();
    card.shadow(ShadowLayer{0.0f, 24.0f, 48.0f, -24.0f, pal.shadow, 1.0f, 1.0f, 1.0f, 1.0f});
    card.cursor(Cursor::Hand);

    Element light = div();
    light.absolute().left(0).top(0).w(px(w)).h(px(h)).ignore_pointer();
    auto paint_light = [props, state, spot, pal, beam](Style& s) {
        const float presence = std::clamp(state->presence.get(), 0.0f, 1.0f);
        const float flare = std::clamp(state->flare.get(), 0.0f, 1.0f);
        const float intensity = std::clamp(props.intensity, 0.0f, 1.0f) * pal.fill;
        s.bg = colors::transparent;
        s.gradient = logic::light_gradient(state->px.get(), state->py.get(), props.width,
                                           props.height, std::max(20.0f, props.spotlight_size),
                                           props.softness, intensity, spot, presence, beam, flare);
        s.opacity = std::clamp(presence * intensity * (1.0f + 0.7f * flare), 0.0f, 1.0f);
    };
    paint_light(light.style());
    light.bind_style(paint_light, {&state->px, &state->py, &state->presence, &state->flare});
    card.child(light);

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
    card.child(content);

    Element edge = div();
    edge.absolute().left(0).top(0).w(px(w)).h(px(h)).rounded(radius).ignore_pointer();
    auto paint_edge = [props, state, spot, pal](Style& s) {
        const float presence = std::clamp(state->presence.get(), 0.0f, 1.0f);
        const float flare = std::clamp(state->flare.get(), 0.0f, 1.0f);
        const float glow = std::clamp(presence * std::clamp(props.border_glow, 0.0f, 1.0f) *
                                          pal.edge * (1.0f + 0.7f * flare),
                                      0.0f, 1.0f);
        s.bg = colors::transparent;
        s.gradient.enabled = false;
        s.border_width = 1.0f;
        Color c = spot;
        c.a = uint8_t(std::clamp(glow * 255.0f, 0.0f, 255.0f) + 0.5f);
        s.border_color = c;
        s.opacity = 1.0f;
    };
    paint_edge(edge.style());
    edge.bind_style(paint_edge, {&state->presence, &state->flare});
    card.child(edge);

    auto timer = std::make_shared<SpotlightTimer>();
    timer->state = state;
    timer->props = props;
    timer->ui = ui;
    timer->node_id = card.id();
    card.on_click([state, timer]() {
        state->pulse_flare();
        timer->ensure();
    });
    card.on_hover_enter([timer]() { timer->ensure(); });
    card.on_hover_move([state, timer, w, h, props, ui](float x, float y) {
        if (!ui) state->set_target(x, y, w, h, props.proximity, true);
        timer->ensure();
    });
    card.on_hover_leave([state, timer, ui]() {
        if (!ui) state->leave();
        timer->ensure();
    });
    timer->ensure();
    return {card, state};
}

Element build(const SpotlightCardProps& props, Ui* ui) { return build_with_state(props, ui).element; }

} // namespace bamboo::spotlightcard
