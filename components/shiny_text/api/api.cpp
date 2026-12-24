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

#include <bamboo/components/shiny_text/ShinyTextApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/ui/signal.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <memory>

namespace bamboo::shinytext {
using namespace bamboo::shinytext::contract;

namespace {
struct ShinyRuntime : std::enable_shared_from_this<ShinyRuntime> {
    logic::SweepState state{};
    Signal<double> tick{0.0};
    Ui* ui = nullptr;
    ShinyTextProps props{};
    Color base{};
    Color shine{};
    double last_now = -1.0;
    bool scheduled = false;
    bool timer_active = false;
    NodeId node_id = kInvalidNode;

    bool should_continue() const {
        if (props.disabled) return false;
        if (props.trigger == "loop") return true;
        if (state.active || state.returning) return true;
        if (props.follow_pointer && (state.inside || std::fabs(state.vel) > 0.002f)) return true;
        return false;
    }

    void schedule() {
        if (!ui || !ui->anim().live() || scheduled || props.disabled) return;
        if (!should_continue()) return;
        scheduled = true;
        auto self = shared_from_this();
        ui->schedule_after(1.0f / std::max(1.0f, props.paint_hz), [self]() {
            self->scheduled = false;
            if (!self->ui || !self->ui->anim().live()) return;
            const double now = self->ui->anim().now();
            if (self->last_now < 0.0) self->last_now = now;
            const double dt = std::clamp(now - self->last_now, 0.0, 0.05);
            self->last_now = now;
            self->timer_active = true;
            const bool keep = logic::advance(self->state, self->props, dt);
            self->tick.set(self->tick.get() + 1.0);
            self->timer_active = keep || self->should_continue();
            if (self->should_continue()) self->schedule();
        });
    }
};
} // namespace

Element build(const ShinyTextProps& props, Ui* ui) {
    const Theme& th = Theme::current();
    const Color base = shadersurface::resolve_color(props.color, th.fg_muted);
    const Color shine = shadersurface::resolve_color(props.shine_color, th.fg);
    Element el = text(props.text);
    el.text_size(std::max(kMinFontSize, props.size))
        .font_weight(props.bold ? FontWeight::Bold : FontWeight::Regular)
        .text_selectable(false)
        .leading(kLeading)
        .text_wrap(TextWrap::NoWrap)
        .line_clamp(1);
    if (props.disabled) {
        el.disable_text_gradient();
        el.text_color(base);
        return el;
    }
    auto rt = std::make_shared<ShinyRuntime>();
    rt->ui = ui;
    rt->props = props;
    rt->base = base;
    rt->shine = shine;
    logic::reset(rt->state, props);
    if (props.trigger == "view") rt->state.active = true;
    auto paint = [rt](Style& s) {
        const bool sweeping = logic::has_sweep(rt->state, rt->props);
        TextGradientStops ext = sweeping
            ? logic::build_text_gradient(rt->base, rt->shine,
                                         logic::sweep_position(rt->state, rt->props), rt->props)
            : logic::build_solid_text_gradient(rt->base);
        s.gradient = logic::solid_gradient(rt->base, rt->props.angle);
        s.gradient.enabled = true;
        s.text_gradient_stops = std::make_shared<const TextGradientStops>(std::move(ext));
        s.text_gradient = true;
        s.text_color = colors::transparent;
    };
    Style initial;
    paint(initial);
    {
        Node& n = detail::frame().node(el.id());
        n.style.gradient = initial.gradient;
        n.style.text_gradient_stops = initial.text_gradient_stops;
        n.style.text_gradient = true;
        n.style.text_color = colors::transparent;
    }
    el.bind_style(paint, {&rt->tick});
    el.on_hover_enter([rt]() {
        rt->state.inside = true;
        if (rt->props.trigger == "hover") {
            rt->state.active = true;
            rt->state.elapsed = 0.0;
        }
        if (rt->props.follow_pointer && !rt->state.has_pos) {
            rt->state.pos = logic::entry_position(rt->props);
            rt->state.has_pos = true;
        }
        rt->schedule();
    });
    rt->node_id = el.id();
    el.on_hover_move([rt](float x, float y) {
        rt->state.inside = true;
        if (rt->props.follow_pointer) {
            const Rect r = detail::frame().node(rt->node_id).rect;
            rt->state.target = logic::locate_pointer(x, y, std::max(1.0f, r.w), std::max(1.0f, r.h),
                                                     rt->props.angle);
            if (!rt->state.has_pos) {
                rt->state.pos = rt->state.target < 50.0f ? logic::entry_position(rt->props)
                                                         : logic::exit_position(rt->props);
                rt->state.has_pos = true;
            }
            rt->schedule();
        }
    });
    el.on_hover_leave([rt]() {
        rt->state.inside = false;
        if (rt->props.follow_pointer) rt->schedule();
    });
    rt->schedule();
    return el;
}

} // namespace bamboo::shinytext
