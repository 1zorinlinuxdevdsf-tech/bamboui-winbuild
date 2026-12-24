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
#include <bamboo/ui/theme.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

namespace bamboo::shinytext {

using namespace contract;

namespace logic {

namespace {
int round_byte(float v) {
    return int(std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f));
}
Color blend_impl(Color from, Color to, float amount) {
    amount = std::clamp(amount, 0.0f, 1.0f);
    const float fa = float(from.a) / 255.0f;
    const float ta = float(to.a) / 255.0f;
    const float alpha = fa * (1.0f - amount) + ta * amount;
    if (alpha <= 0.0f) return Color{0, 0, 0, 0};
    auto chan = [amount](uint8_t a, uint8_t b) {
        const float la = std::pow(float(a) / 255.0f, 2.2f);
        const float lb = std::pow(float(b) / 255.0f, 2.2f);
        const float mixed = std::pow(la * (1.0f - amount) + lb * amount, 1.0f / 2.2f);
        return uint8_t(round_byte(mixed));
    };
    auto weigh = [amount, fa, ta, alpha](uint8_t a, uint8_t b) {
        const float w = (float(a) * fa * (1.0f - amount) + float(b) * ta * amount) / alpha;
        return uint8_t(std::clamp(std::lround(w), 0L, 255L));
    };
    if (from.a == to.a) {
        return Color{chan(from.r, to.r), chan(from.g, to.g), chan(from.b, to.b),
                     uint8_t(round_byte(alpha))};
    }
    return Color{weigh(from.r, to.r), weigh(from.g, to.g), weigh(from.b, to.b),
                 uint8_t(round_byte(alpha))};
}
} // namespace

Color blend_color(Color from, Color to, float amount) { return blend_impl(from, to, amount); }

float extent(const ShinyTextProps& props) {
    const float width = std::clamp(props.shine_width, kMinShineWidth, kMaxShineWidth);
    const int bands = std::clamp(props.bands, 1, kMaxBands);
    return width / 2.0f + float(bands - 1) * width * 1.3f + 2.0f;
}

float entry_position(const ShinyTextProps& props) {
    const float e = extent(props);
    return props.direction == "right" ? -e : 100.0f + e;
}
float exit_position(const ShinyTextProps& props) {
    const float e = extent(props);
    return props.direction == "right" ? 100.0f + e : -e;
}

float ease_sweep(const std::string& easing, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    if (easing == "linear") return t;
    if (easing == "snappy") {
        return t < 0.5f ? 16.0f * std::pow(t, 5.0f)
                        : 1.0f - std::pow(-2.0f * t + 2.0f, 5.0f) / 2.0f;
    }
    // smooth (default)
    return 0.5f - std::cos(kPi * t) / 2.0f;
}

float bamboo_angle(const ShinyTextProps& props) { return props.angle - 90.0f; }

float locate_pointer(float x, float y, float width, float height, float angle_css_deg) {
    const float rad = angle_css_deg * kPi / 180.0f;
    const float dx = std::sin(rad);
    const float dy = -std::cos(rad);
    const float length = std::abs(width * dx) + std::abs(height * dy);
    const float along = (x - width * 0.5f) * dx + (y - height * 0.5f) * dy;
    return 50.0f + (along / (length > 0.001f ? length : 1.0f)) * 100.0f;
}

void reset(SweepState& state, const ShinyTextProps& props) {
    state = {};
    state.active = props.trigger != "hover" || false;
    if (props.trigger == "view") state.active = true;
    if (props.trigger == "hover") state.active = false;
    state.pos = entry_position(props);
}

bool advance(SweepState& state, const ShinyTextProps& props, double dt) {
    if (props.disabled) return false;
    dt = std::clamp(dt, 0.0, 0.05);
    const float speed = std::max(kMinSpeed, props.speed);
    const float delay = std::max(0.0f, props.delay);
    if (props.follow_pointer) {
        if (state.inside) {
            state.returning = false;
            const float stiffness = 220.0f;
            const float damping = 2.0f * std::sqrt(stiffness);
            state.vel += ((state.target - state.pos) * stiffness - state.vel * damping) * float(dt);
            state.pos += state.vel * float(dt);
            state.has_pos = true;
            return true;
        }
        if (!state.returning && state.has_pos) {
            state.returning = true;
            state.return_from = state.pos;
            state.return_to = state.target < 50.0f ? entry_position(props) : exit_position(props);
            state.return_elapsed = 0.0;
        }
        if (state.returning) {
            state.return_elapsed += dt;
            const float span = std::max(1.0f, std::abs(exit_position(props) - entry_position(props)));
            const float duration = speed * std::max(0.15f, std::abs(state.return_to - state.return_from) / span);
            const float t = std::clamp(float(state.return_elapsed / std::max(0.001, double(duration))), 0.0f, 1.0f);
            const float eased = ease_sweep(props.easing, t);
            state.pos = state.return_from + (state.return_to - state.return_from) * eased;
            state.has_pos = true;
            if (t >= 1.0f) state.returning = false;
            return true;
        }
        return state.inside;
    }
    if (props.pause_on_hover && state.inside) {
        return props.trigger == "loop" || state.active;
    }
    if (props.trigger == "hover" || props.trigger == "view") {
        if (!state.active) return false;
        state.elapsed += dt;
        if (state.elapsed >= double(speed)) {
            state.elapsed = double(speed);
            state.active = false;
            return false;
        }
        return true;
    }
    state.elapsed += dt;
    return true;
}

bool has_sweep(const SweepState& state, const ShinyTextProps& props) {
    if (props.disabled) return false;
    if (props.follow_pointer) return state.has_pos && !state.returning;
    if (props.trigger == "loop") return true;
    return state.active;
}

float sweep_position(const SweepState& state, const ShinyTextProps& props) {
    const float speed = std::max(kMinSpeed, props.speed);
    const float delay = std::max(0.0f, props.delay);
    if (props.follow_pointer) return state.pos;
    const float from = entry_position(props);
    const float to = exit_position(props);
    if (props.trigger == "hover" || props.trigger == "view") {
        const float t = std::clamp(float(state.elapsed) / speed, 0.0f, 1.0f);
        return from + (to - from) * ease_sweep(props.easing, t);
    }
    const double cycle = props.yoyo ? 2.0 * (double(speed) + double(delay))
                                    : (double(speed) + double(delay));
    double local = std::fmod(std::max(0.0, state.elapsed), std::max(0.001, cycle));
    if (props.yoyo) {
        const double half = double(speed) + double(delay);
        const bool backwards = local >= half;
        if (backwards) local -= half;
        const float t = std::clamp(float(local) / speed, 0.0f, 1.0f);
        const float eased = ease_sweep(props.easing, t);
        const float a = backwards ? to : from;
        const float b = backwards ? from : to;
        return a + (b - a) * eased;
    }
    const float t = std::clamp(float(local) / speed, 0.0f, 1.0f);
    return from + (to - from) * ease_sweep(props.easing, t);
}

Gradient solid_gradient(Color base, float angle_css_deg) {
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Linear;
    g.angle = angle_css_deg - 90.0f;
    g.stop_count = 2;
    g.stops[0] = {base, 0.0f, true};
    g.stops[1] = {base, 1.0f, true};
    g.from = base;
    g.to = base;
    return g;
}

TextGradientStops build_solid_text_gradient(Color base) {
    TextGradientStops out;
    out.count = 2;
    out.stops[0] = {base, 0.0f, true};
    out.stops[1] = {base, 1.0f, true};
    return out;
}

TextGradientStops build_text_gradient(Color base, Color shine, float pos, const ShinyTextProps& props) {
    const float width = std::clamp(props.shine_width, kMinShineWidth, kMaxShineWidth);
    const float soft = std::clamp(props.softness, 0.0f, 1.0f);
    const int bands = std::clamp(props.bands, 1, kMaxBands);
    const float sign = props.direction == "right" ? 1.0f : -1.0f;
    const float half = width / 2.0f;
    const float core = half * (1.0f - soft);
    const float fade = half - core;
    std::vector<StopSample> stops;
    stops.reserve(size_t(2 + bands * 12));
    float order = 0.0f;
    stops.push_back({base, 0.0f, 0.0f, order++});
    for (int band = 0; band < bands; ++band) {
        const float center = pos - sign * float(band) * width * 1.3f;
        const float strength = 1.0f - float(band) * 0.28f;
        for (int side = -1; side <= 1; side += 2) {
            for (int k = 0; k < kFalloffCount; ++k) {
                const float f = kFalloff[k];
                const float at = center + float(side) * (core + fade * (1.0f - f));
                const float amount = f * f * (3.0f - 2.0f * f) * strength;
                stops.push_back({blend_impl(base, shine, amount), amount, at, order++});
            }
        }
    }
    stops.push_back({base, 0.0f, 100.0f, order++});
    std::stable_sort(stops.begin(), stops.end(), [](const StopSample& a, const StopSample& b) {
        return a.position < b.position;
    });
    if (stops.size() > size_t(kMaxTextGradientStops)) {
        // Keep both endpoints plus the strongest interior stops (default
        // bands=1 produces 14 stops and never hits this branch).
        std::vector<StopSample> trimmed;
        trimmed.reserve(size_t(kMaxTextGradientStops));
        trimmed.push_back(stops.front());
        trimmed.push_back(stops.back());
        std::vector<StopSample> inner(stops.begin() + 1, stops.end() - 1);
        std::stable_sort(inner.begin(), inner.end(), [](const StopSample& a, const StopSample& b) {
            return a.amount > b.amount;
        });
        if (inner.size() > size_t(kMaxTextGradientStops - 2)) inner.resize(size_t(kMaxTextGradientStops - 2));
        trimmed.insert(trimmed.end(), inner.begin(), inner.end());
        std::stable_sort(trimmed.begin(), trimmed.end(), [](const StopSample& a, const StopSample& b) {
            if (a.position != b.position) return a.position < b.position;
            return a.order < b.order;
        });
        stops.swap(trimmed);
    }
    TextGradientStops out;
    out.count = int(std::min<size_t>(stops.size(), size_t(kMaxTextGradientStops)));
    for (int i = 0; i < out.count; ++i) {
        out.stops[i] = {stops[size_t(i)].color, stops[size_t(i)].position / 100.0f, true};
    }
    return out;
}

} // namespace logic

Gradient initial_gradient(const ShinyTextProps& props) {
    const Theme& th = Theme::current();
    const Color base = shadersurface::resolve_color(props.color, th.fg_muted);
    const Color shine = shadersurface::resolve_color(props.shine_color, th.fg);
    if (props.disabled) return logic::solid_gradient(base, props.angle);
    const TextGradientStops ext =
        logic::build_text_gradient(base, shine, logic::entry_position(props), props);
    Gradient g = logic::solid_gradient(base, props.angle);
    g.stop_count = std::min(ext.count, kMaxGradientStops);
    for (int i = 0; i < g.stop_count; ++i) g.stops[i] = ext.stops[i];
    g.from = g.stops[0].color;
    g.to = g.stops[g.stop_count - 1].color;
    return g;
}

} // namespace bamboo::shinytext
