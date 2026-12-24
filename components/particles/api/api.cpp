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

#include <bamboo/components/particles/ParticlesApi.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <sstream>

namespace bamboo::particles {
namespace {
float clampf(float v, float a, float b) { return std::min(b, std::max(a, v)); }

std::vector<Color> parse_palette(const std::string& csv, const Theme& th, bool light_mode) {
    std::vector<Color> out;
    std::stringstream stream(csv);
    std::string item;
    while (std::getline(stream, item, ',')) {
        const size_t a = item.find_first_not_of(" \t");
        const size_t b = item.find_last_not_of(" \t");
        if (a == std::string::npos) continue;
        Color c = shadersurface::resolve_color(item.substr(a, b - a + 1), th.fg);
        if (light_mode) {
            // React Bits `ink()`: darken light-mode colors relative to luma.
            auto lin = [](uint8_t v) { return std::pow(float(v) / 255.0f, 2.2f); };
            float r = lin(c.r), g = lin(c.g), bl = lin(c.b);
            const float tone = 0.2126f * r + 0.7152f * g + 0.0722f * bl;
            const float depth = std::min(1.0f, 0.06f / std::max(tone, 0.0001f));
            auto enc = [depth](float v) {
                return uint8_t(clampf(std::pow(v * depth, 1.0f / 2.2f) * 255.0f, 0.0f, 255.0f) + 0.5f);
            };
            c = Color{enc(r), enc(g), enc(bl), 255};
        }
        out.push_back(c);
    }
    if (out.empty()) out.push_back(light_mode ? Color{0, 0, 0, 255} : Color{255, 255, 255, 255});
    return out;
}

Color shimmer_color(Color base, float time, float seed, bool light_mode) {
    if (light_mode) return base;
    const float phase = time + seed * 6.28f;
    auto ch = [phase](uint8_t v, float off) {
        const float c = float(v) / 255.0f + 0.2f * std::sin(phase + off);
        return uint8_t(clampf(c, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    return Color{ch(base.r, 0.0f), ch(base.g, 1.0f), ch(base.b, 2.0f), base.a};
}

void draw_frame(ParticlesState& state, const ParticlesProps& props, canvas::Canvas2D& g,
                double t, double& last) {
    state.set_now(t);
    const double dt = last < 0.0 ? 1.0 / 60.0 : std::clamp(t - last, 0.0, 0.05);
    last = t;
    if (dt > 0.0) state.step(dt);
    state.project();
    g.clear();
    const float w = state.view_width();
    const float h = state.view_height();
    const float opacity = clampf(props.opacity, 0.0f, 1.0f);
    const bool light = props.light_mode > 0.5f;
    const int count = state.count();
    const float ratio = 1.0f;
    const float soft_base = props.alpha_particles ? 0.2f : 0.0f;

    auto canvas_y = [h](float y) { return h - y; };
    if (props.connections) {
        const float reach = std::max(10.0f, props.connection_distance);
        const float limit = reach * reach;
        int lines = 0;
        for (int i = 0; i < count && lines < 9000; ++i) {
            const float ai = state.screen_alpha(i);
            if (ai < 0.02f) continue;
            for (int j = i + 1; j < count && lines < 9000; ++j) {
                const float aj = state.screen_alpha(j);
                if (aj < 0.02f) continue;
                const float dx = state.screen_x(i) - state.screen_x(j);
                const float dy = state.screen_y(i) - state.screen_y(j);
                const float gap = dx * dx + dy * dy;
                if (gap > limit) continue;
                const float layer = clampf(1.0f - std::fabs(state.screen_ahead(i) - state.screen_ahead(j)) / 18.0f, 0.0f, 1.0f);
                if (layer <= 0.0f) continue;
                const float fade = 1.0f - std::sqrt(gap) / reach;
                const float alpha = fade * fade * layer * 0.7f * std::min(ai, aj) * opacity;
                if (alpha < 0.002f) continue;
                const Color ci = state.tint(i), cj = state.tint(j);
                const Color c{uint8_t((int(ci.r) + int(cj.r)) / 2), uint8_t((int(ci.g) + int(cj.g)) / 2),
                              uint8_t((int(ci.b) + int(cj.b)) / 2), uint8_t(clampf(alpha * 255.0f, 0.0f, 255.0f))};
                g.set_stroke(c);
                g.set_line_width(1.0f);
                g.draw_line(state.screen_x(i), canvas_y(state.screen_y(i)), state.screen_x(j),
                            canvas_y(state.screen_y(j)));
                ++lines;
            }
        }
    }

    for (int i = 0; i < count; ++i) {
        const float vAlpha = state.screen_alpha(i);
        if (vAlpha <= 0.002f) continue;
        const float radius = state.screen_radius(i);
        if (radius <= 0.05f) continue;
        const auto& p = state.props();
        const float soft = soft_base;
        const float body_alpha = clampf(std::min(1.0f, state.screen_flash(i)) * vAlpha *
                                            state.screen_alpha_particle(i) * opacity * (1.0f - soft),
                                        0.0f, 1.0f);
        if (body_alpha <= 0.002f) continue;
        Color color = shimmer_color(state.tint(i), state.clock(), state.random(i, 1), light);
        color.a = uint8_t(body_alpha * 255.0f + 0.5f);
        const float x = state.screen_x(i);
        const float y = canvas_y(state.screen_y(i));
        if (p.glow > 0.0f) {
            const float halo_r = radius * 2.5f + 2.0f;
            const float halo_a = clampf(p.glow * 0.4f * body_alpha, 0.0f, 1.0f);
            if (halo_a > 0.002f) {
                Color c0 = color; c0.a = uint8_t(halo_a * 255.0f + 0.5f);
                Color c1 = color; c1.a = uint8_t(halo_a * 0.25f * 255.0f + 0.5f);
                Color c2 = color; c2.a = 0;
                g.set_fill(canvas::Paint::radial(x, y, halo_r, {{0.0f, c0}, {0.5f, c1}, {1.0f, c2}}));
                g.fill_circle(x, y, halo_r);
            }
        }
        color.a = uint8_t(body_alpha * 255.0f + 0.5f);
        const int shape = state.shape_code();
        if (shape == 1) {
            const float half = radius * 0.86f;
            g.set_fill(color);
            g.fill_rect(x - half, y - half, half * 2.0f, half * 2.0f);
        } else if (shape == 2) {
            const float edge = std::max(radius * 0.22f, 0.6f / ratio);
            g.set_stroke(color);
            g.set_line_width(std::max(edge * 2.0f, 1.0f));
            g.stroke_circle(x, y, radius * 0.8f);
        } else if (shape == 3) {
            const float reach = radius * 1.6f;
            g.set_stroke(color);
            g.set_line_width(std::max(radius * 0.28f, 1.0f));
            g.draw_line(x - reach, y, x + reach, y);
            g.draw_line(x, y - reach, x, y + reach);
            g.set_fill(color);
            g.fill_circle(x, y, radius * 0.32f);
        } else {
            g.set_fill(color);
            g.fill_circle(x, y, std::max(radius, 0.35f));
        }
    }
}
} // namespace

ParticlesBuild build_with_state(const ParticlesProps& props) {
    const Theme& th = Theme::current();
    const std::vector<Color> palette = parse_palette(props.particle_colors, th, props.light_mode > 0.5f);
    auto state = std::make_shared<ParticlesState>();
    state->configure(std::max(1.0f, props.width), std::max(1.0f, props.height), props, palette);
    auto canvas = std::make_shared<canvas::Canvas2D>();
    canvas->set_paint_hz(std::max(1.0f, props.paint_hz));
    if (props.paused) canvas->set_paused(true);
    auto last = std::make_shared<double>(-1.0);
    canvas->set_animation_callback([state, props, last](canvas::Canvas2D& g, double t) {
        draw_frame(*state, props, g, t, *last);
    });
    canvas::CanvasProps cp;
    cp.canvas = canvas;
    cp.width = props.width;
    cp.height = props.height;
    cp.radius = props.radius;
    cp.opacity = props.opacity;
    Element el = canvas::build(cp);
    el.on_hover_move([state](float x, float y) { state->set_pointer(x, y, true); });
    el.on_hover_leave([state]() { state->set_pointer_inside(false); });
    el.on_click([state, props]() {
        if (props.click_burst) state->click(state->pointer_local_x(), state->pointer_local_y());
    });
    return {el, state};
}

Element build(const ParticlesProps& props) { return build_with_state(props).element; }

} // namespace bamboo::particles
