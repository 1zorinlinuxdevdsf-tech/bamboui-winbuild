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

#include <bamboo/components/dot_grid/DotGridApi.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <memory>

namespace bamboo::dotgrid {

namespace {
float clampf(float v, float a, float b) { return std::min(b, std::max(a, v)); }
float smoother01(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}
float back_out(float t) {
    constexpr float s = 1.9f;
    const float x = t - 1.0f;
    return 1.0f + x * x * ((s + 1.0f) * x + s);
}
Color mix_color(Color a, Color b, float t) {
    t = clampf(t, 0.0f, 1.0f);
    auto mixc = [t](uint8_t x, uint8_t y) {
        return uint8_t(std::clamp(float(x) + (float(y) - float(x)) * t, 0.0f, 255.0f) + 0.5f);
    };
    return Color{mixc(a.r, b.r), mixc(a.g, b.g), mixc(a.b, b.b),
                 uint8_t(std::clamp(float(a.a) + (float(b.a) - float(a.a)) * t, 0.0f, 255.0f) + 0.5f)};
}

void draw_frame(DotGridState& state, const DotGridProps& props, Color base, Color active,
                canvas::Canvas2D& g, double t, double& last) {
    state.set_now(t);
    const double dt = last < 0.0 ? 1.0 / 60.0 : std::clamp(t - last, 0.0, 0.05);
    last = t;
    if (dt > 0.0) state.step(dt);
    g.clear();
    const float w = std::max(1.0f, props.width);
    const float h = std::max(1.0f, props.height);
    const float size = std::max(0.5f, props.dot_size);
    const float cell = state.cell();
    const float reach = state.reach();
    const float intro_age = state.intro_age();
    const float intro_front = intro_age * reach * 1.25f;
    const float intro_band = cell * 4.0f;
    const float min_dim = std::min(w, h);
    const bool square = props.shape == "square";
    const float presence = state.pointer_presence();

    for (int i = 0; i < state.count(); ++i) {
        const float rx = state.rest_x(i);
        const float ry = state.rest_y(i);
        const float x = rx + state.offset_x(i) + state.wave_x(i);
        const float y = ry + state.offset_y(i) + state.wave_y(i);
        float glowing = state.energy(i);
        if (presence > 0.001f && props.mouse_interaction) {
            const float d = std::hypot(x - state.pointer_x(), y - state.pointer_y());
            if (d < props.proximity) {
                glowing = std::max(glowing, smoother01(1.0f - d / std::max(1.0f, props.proximity)) * 0.4f * presence);
            }
        }
        float scale = 1.0f;
        if (props.intro) {
            const float d = std::hypot(rx - state.center_x(), ry - state.center_y());
            const float appear = clampf((intro_front - d) / intro_band, 0.0f, 1.0f);
            scale = appear >= 1.0f ? 1.0f : std::max(0.0f, back_out(appear));
            glowing = std::max(glowing, std::sin(appear * 3.14159265f) * 0.6f);
        }
        float fade = 1.0f;
        if (props.fade > 0.0f) {
            const float edge_scale = props.fade * 0.4f * min_dim;
            const float ex = std::min(x, w - x) / std::max(edge_scale, 0.001f);
            const float ey = std::min(y, h - y) / std::max(edge_scale, 0.001f);
            fade = smoother01(ex) * smoother01(ey);
        }
        const float alpha = clampf(props.opacity * fade, 0.0f, 1.0f);
        if (alpha <= 0.001f || scale <= 0.01f) continue;
        const float radius = 0.5f * size * scale * (1.0f + props.swell * state.energy(i));
        if (radius <= 0.05f) continue;
        const Color color = mix_color(base, active, clampf(state.energy(i) * 1.2f, 0.0f, 1.0f));
        const float glow_a = clampf(props.glow * glowing * 0.5f, 0.0f, 1.0f);
        if (glow_a > 0.004f) {
            const float halo_r = radius * (1.0f + props.glow * glowing * 2.5f) + 2.0f;
            Color c0 = color;
            c0.a = uint8_t(clampf(glow_a * alpha * 255.0f, 0.0f, 255.0f));
            Color c1 = color;
            c1.a = uint8_t(clampf(glow_a * 0.35f * alpha * 255.0f, 0.0f, 255.0f));
            Color c2 = color;
            c2.a = 0;
            g.set_fill(canvas::Paint::radial(x, y, halo_r, {{0.0f, c0}, {0.35f, c1}, {1.0f, c2}}));
            g.fill_circle(x, y, halo_r);
        }
        if (square) {
            g.set_fill(with_alpha(color, alpha));
            g.fill_round_rect(x - radius, y - radius, radius * 2.0f, radius * 2.0f, radius * 0.6f);
        } else {
            if (props.stretch > 0.0f) {
                const float vx = state.velocity_x(i);
                const float vy = state.velocity_y(i);
                const float speed = std::hypot(vx, vy);
                const float half_len = std::min(size * 2.0f, speed * props.stretch * 0.02f);
                if (speed > 0.001f && half_len > 0.05f) {
                    const float raw = std::atan2(vy, vx);
                    const float axis = std::floor(raw / 1.5707963f + 0.5f) * 1.5707963f;
                    const float angle = axis + (raw - axis) * clampf((speed - 8.0f) / 62.0f, 0.0f, 1.0f);
                    g.save();
                    g.translate(x, y);
                    g.rotate(angle);
                    g.set_fill(with_alpha(color, alpha));
                    g.fill_ellipse(0.0f, 0.0f, radius + half_len, radius);
                    g.restore();
                    continue;
                }
            }
            g.set_fill(with_alpha(color, alpha));
            g.fill_circle(x, y, radius);
        }
    }
}
} // namespace

DotGridBuild build_with_state(const DotGridProps& props) {
    const Theme& th = Theme::current();
    const Color base = shadersurface::resolve_color(props.base_color, th.fg_muted);
    const Color active = shadersurface::resolve_color(props.active_color, th.fg);
    auto state = std::make_shared<DotGridState>();
    state->configure(std::max(1.0f, props.width), std::max(1.0f, props.height), props, base, active);

    auto canvas = std::make_shared<canvas::Canvas2D>();
    canvas->set_paint_hz(std::max(1.0f, props.paint_hz));
    if (props.paused) canvas->set_paused(true);
    auto last = std::make_shared<double>(-1.0);
    canvas->set_animation_callback([state, props, base, active, last](canvas::Canvas2D& g, double t) {
        draw_frame(*state, props, base, active, g, t, *last);
    });

    canvas::CanvasProps cp;
    cp.canvas = canvas;
    cp.width = props.width;
    cp.height = props.height;
    cp.radius = props.radius;
    cp.opacity = props.opacity;
    Element el = canvas::build(cp);
    el.on_hover_enter([state]() { state->set_pointer_inside(true); });
    el.on_hover_move([state](float x, float y) { state->set_pointer(x, y, true); });
    el.on_hover_leave([state]() { state->set_pointer_inside(false); });
    el.on_click([state, props]() {
        if (props.click_shock) state->click(state->pointer_x(), state->pointer_y());
    });
    return {el, state};
}

Element build(const DotGridProps& props) { return build_with_state(props).element; }

} // namespace bamboo::dotgrid
