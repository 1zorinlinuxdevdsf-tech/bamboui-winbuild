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

#include <bamboo/components/waves/WavesApi.hpp>
#include <bamboo/components/canvas/CanvasApi.hpp>
#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/theme.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace bamboo::waves {
namespace {
float clampf(float v, float a, float b) { return std::min(b, std::max(a, v)); }
float smooth01(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
Color ink_color(Color c) {
    auto lin = [](uint8_t v) { return std::pow(float(v) / 255.0f, 2.2f); };
    const float r = lin(c.r), g = lin(c.g), b = lin(c.b);
    const float tone = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    const float depth = std::min(1.0f, 0.045f / std::max(tone, 0.0001f));
    auto enc = [depth](float v) {
        return uint8_t(clampf(std::pow(v * depth, 1.0f / 2.2f) * 255.0f, 0.0f, 255.0f) + 0.5f);
    };
    return Color{enc(r), enc(g), enc(b), c.a};
}
Color mix_color(Color a, Color b, float t) {
    t = clampf(t, 0.0f, 1.0f);
    auto m = [t](uint8_t x, uint8_t y) {
        return uint8_t(clampf(float(x) + (float(y) - float(x)) * t, 0.0f, 255.0f) + 0.5f);
    };
    return Color{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

void draw_frame(WavesState& state, const WavesProps& props, Color base, Color accent,
                canvas::Canvas2D& g, double t, double& last, std::vector<WaveLine>& lines) {
    state.set_now(t);
    const double dt = last < 0.0 ? 1.0 / 60.0 : std::clamp(t - last, 0.0, 0.05);
    last = t;
    if (dt > 0.0) state.step(dt);
    g.clear();
    state.build_lines(lines);
    const float w = state.view_width();
    const float h = state.view_height();
    const float spacing = std::max(2.0f, props.spacing);
    const float width = std::max(0.25f, props.line_width);
    const float limit = std::max(12.0f, props.mouse_radius * 0.5f);
    const float heat_amt = limit * 0.55f;
    const float opacity = clampf(props.opacity, 0.0f, 1.0f);
    const float base_level = 0.62f;
    const float angle = props.rotation * 3.14159265358979323846f / 180.0f;
    const float cosA = std::cos(angle), sinA = std::sin(angle);
    const float margin = props.amplitude * 1.1f + limit + spacing * 2.0f + 8.0f;
    const float reachU = (w * std::fabs(cosA) + h * std::fabs(sinA)) * 0.5f + margin;
    const float reachV = (w * std::fabs(sinA) + h * std::fabs(cosA)) * 0.5f + margin;
    const float period = spacing * 2.6f;
    const float flow = std::fmod(state.flow() * 16.0f, period);
    const int samples = lines.empty() ? 0 : int(lines[0].points.size());
    const float step = samples > 1 ? (reachV * 2.0f) / float(samples - 1) : 4.0f;

    std::vector<canvas::CanvasPoint> ribbon;
    for (const WaveLine& line : lines) {
        if (line.show <= 0.0f || line.points.size() < 2) continue;
        const size_t n = line.points.size();
        bool heated = false;
        for (float e : line.energy) {
            if (e > 0.0001f) { heated = true; break; }
        }
        if (!heated && !line.dashed) {
            Color c = base;
            c.a = uint8_t(clampf(base_level * line.show * opacity * 255.0f, 0.0f, 255.0f) + 0.5f);
            // Filled ribbon (like the original instanced ribbon fragments)
            // stays continuous under hard triangle rasterization; per-segment
            // 1px polyline quads break into dots on slanted lines.
            const float half = std::max(0.75f, width * 0.5f);
            ribbon.clear();
            ribbon.reserve(n * 2);
            for (size_t i = 0; i < n; ++i) {
                const auto& prev = line.points[i == 0 ? 0 : i - 1];
                const auto& next = line.points[i + 1 < n ? i + 1 : n - 1];
                float tx = next.x - prev.x, ty = next.y - prev.y;
                const float len = std::hypot(tx, ty);
                if (len > 1e-5f) { tx /= len; ty /= len; } else { tx = 1.0f; ty = 0.0f; }
                const float nx = -ty * half, ny = tx * half;
                ribbon.push_back({line.points[i].x + nx, line.points[i].y + ny});
            }
            for (size_t i = n; i-- > 0;) {
                const auto& prev = line.points[i == 0 ? 0 : i - 1];
                const auto& next = line.points[i + 1 < n ? i + 1 : n - 1];
                float tx = next.x - prev.x, ty = next.y - prev.y;
                const float len = std::hypot(tx, ty);
                if (len > 1e-5f) { tx /= len; ty /= len; } else { tx = 1.0f; ty = 0.0f; }
                const float nx = -ty * half, ny = tx * half;
                ribbon.push_back({line.points[i].x - nx, line.points[i].y - ny});
            }
            g.set_fill(c);
            g.fill_polygon(ribbon);
            continue;
        }
        for (size_t i = 0; i + 1 < n; ++i) {
            const float v_mid = -reachV + (float(i) + 0.5f) * step;
            if (line.dashed) {
                const float phase = (v_mid + flow) / std::max(period, 0.001f) + line.phase;
                const float frac = phase - std::floor(phase);
                if (frac < 0.25f || frac > 0.75f) continue;
            }
            const float e = (line.energy[i] + line.energy[i + 1]) * 0.5f;
            const float heat = smooth01(e / std::max(heat_amt, 0.001f));
            Color c = mix_color(base, accent, heat);
            c.a = uint8_t(clampf((base_level + (1.0f - base_level) * heat) * line.show * opacity * 255.0f,
                                 0.0f, 255.0f) + 0.5f);
            g.set_stroke(c);
            g.set_line_width(width);
            g.draw_line(line.points[i].x, line.points[i].y, line.points[i + 1].x, line.points[i + 1].y);
        }
    }
}
} // namespace

WavesBuild build_with_state(const WavesProps& props) {
    const Theme& th = Theme::current();
    Color base = shadersurface::resolve_color(props.line_color, th.fg);
    if (props.light_mode > 0.5f) base = ink_color(base);
    Color accent = props.accent_color.empty() ? base
                                              : shadersurface::resolve_color(props.accent_color, base);
    auto state = std::make_shared<WavesState>();
    state->configure(std::max(1.0f, props.width), std::max(1.0f, props.height), props);
    auto canvas = std::make_shared<canvas::Canvas2D>();
    canvas->set_paint_hz(std::max(1.0f, props.paint_hz));
    if (props.paused) canvas->set_paused(true);
    auto last = std::make_shared<double>(-1.0);
    auto lines = std::make_shared<std::vector<WaveLine>>();
    canvas->set_animation_callback([state, props, base, accent, last, lines](canvas::Canvas2D& g, double t) {
        draw_frame(*state, props, base, accent, g, t, *last, *lines);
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
        if (props.click_ripple) state->click(state->pointer_x(), state->pointer_y());
    });
    return {el, state};
}

Element build(const WavesProps& props) { return build_with_state(props).element; }

} // namespace bamboo::waves
