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

#include <bamboo/components/spotlight_card/SpotlightCardLogic.hpp>
#include <algorithm>
#include <cmath>

namespace bamboo::spotlightcard {
namespace {
constexpr float kTauFollowBase = 0.015f;
constexpr float kTauFollowSpan = 0.22f;
constexpr float kTauPresenceIn = 0.1f;
constexpr float kTauPresenceOut = 0.32f;
constexpr float kTauFlareIn = 0.05f;
constexpr float kTauFlareOut = 0.28f;
constexpr float kFlareSize = 0.2f;
constexpr float kFlareBoost = 0.7f;
} // namespace

namespace logic {
float falloff_alpha(float t, float softness) {
    const float soft = std::clamp(softness, 0.0f, 1.0f);
    const float core = std::pow(1.0f - soft, 1.5f) * 0.85f;
    if (t <= core) return 1.0f;
    const float g = (t - core) / (1.0f - core);
    const float smooth = 1.0f - g * g * (3.0f - 2.0f * g);
    const float glow = std::exp(-4.6f * g * g) * (1.0f - std::pow(g, 6.0f));
    return smooth + (glow - smooth) * soft;
}

} // namespace logic

void SpotlightCardState::set_target(float local_x, float local_y, float w, float h,
                                    float proximity, bool pointer_in_window) {
    width = std::max(1.0f, w);
    height = std::max(1.0f, h);
    target_x = local_x;
    target_y = local_y;
    pointer_active = pointer_in_window;
    if (!pointer_in_window) {
        presence_target = 0.0f;
        return;
    }
    const bool inside = local_x >= 0.0f && local_y >= 0.0f && local_x <= width && local_y <= height;
    if (inside) {
        presence_target = 1.0f;
        return;
    }
    const float gap = std::hypot(std::max(0.0f, std::max(-local_x, local_x - width)),
                                 std::max(0.0f, std::max(-local_y, local_y - height)));
    if (gap <= 0.0f) presence_target = 1.0f;
    else if (proximity > 0.0f) {
        const float k = std::max(0.0f, 1.0f - gap / proximity);
        presence_target = k * k;
    } else {
        presence_target = 0.0f;
    }
}

bool SpotlightCardState::step(double dt_in, const SpotlightCardProps& props) {
    if (!initialized) {
        x = target_x;
        y = target_y;
        initialized = true;
    }
    const float dt = std::min(0.05f, std::max(0.001f, float(dt_in)));
    float tx = target_x;
    float ty = target_y;
    float target = pointer_active ? presence_target : 0.0f;
    if (target < 0.6f && props.ambient) {
        time += dt;
        const float drift = 0.6f - target;
        tx += (width * (0.5f + 0.34f * std::sin(time * 0.43f)) - tx) * (drift / 0.6f);
        ty += (height * (0.5f + 0.3f * std::sin(time * 0.61f + 1.3f)) - ty) * (drift / 0.6f);
        target = 0.6f;
    }
    if (presence_value < 0.02f && target > 0.0f && !props.ambient) {
        x = tx;
        y = ty;
    }
    const float smoothing = std::clamp(props.smoothing, 0.0f, 1.0f);
    const float follow = smoothing == 0.0f
                             ? 1.0f
                             : 1.0f - std::exp(-dt / (kTauFollowBase + smoothing * kTauFollowSpan));
    x += (tx - x) * follow;
    y += (ty - y) * follow;
    const float fade = 1.0f - std::exp(-dt / (target > presence_value ? kTauPresenceIn : kTauPresenceOut));
    presence_value += (target - presence_value) * fade;
    if (std::fabs(target - presence_value) < 0.002f) presence_value = target;
    const float press = (pressed && props.flare) ? 1.0f : (flare_value > 0.0f && !pressed ? 0.0f : 0.0f);
    // flare_value doubles as the eased flare output; a click pulse injected via
    // pulse_flare() decays with the original release constant.
    if (pressed && props.flare) {
        flare_value += (1.0f - flare_value) * (1.0f - std::exp(-dt / kTauFlareIn));
    } else {
        flare_value += (press - flare_value) * (1.0f - std::exp(-dt / kTauFlareOut));
    }
    if (std::fabs(press - flare_value) < 0.002f && !pressed) flare_value = press;
    px.set(x);
    py.set(y);
    presence.set(presence_value);
    flare.set(flare_value);
    const bool moving = std::fabs(tx - x) > 0.1f || std::fabs(ty - y) > 0.1f;
    const bool settled = !moving && presence_value == target && flare_value == press;
    return !settled || props.ambient;
}

namespace logic {
Gradient light_gradient(float px, float py, float width, float height, float size,
                        float softness, float intensity, Color color, float presence,
                        bool beam, float flare) {
    Gradient g;
    const float w = std::max(1.0f, width);
    const float h = std::max(1.0f, height);
    const float s = size * (1.0f + kFlareSize * flare);
    const float core = std::pow(1.0f - std::clamp(softness, 0.0f, 1.0f), 1.5f) * 0.85f;
    const float mid_t = core + (1.0f - core) * 0.5f;
    const float ts[4] = {0.0f, core, mid_t, 1.0f};
    const float amounts[4] = {
        falloff_alpha(0.0f, softness),
        falloff_alpha(core, softness),
        falloff_alpha(mid_t, softness),
        falloff_alpha(1.0f, softness),
    };
    g.enabled = true;
    g.kind = GradientKind::Radial;
    if (beam) {
        const float reach = std::max(s * 0.6f, py + s * 0.55f);
        g.radial_cx = px / w * 100.0f;
        g.radial_cy = 0.0f;
        g.radial_rx = s * 0.55f / w * 100.0f;
        g.radial_ry = reach / h * 100.0f;
    } else {
        g.radial_cx = px / w * 100.0f;
        g.radial_cy = py / h * 100.0f;
        g.radial_rx = s / w * 100.0f;
        g.radial_ry = s / h * 100.0f;
    }
    g.stop_count = 4;
    for (int i = 0; i < 4; ++i) {
        Color c = color;
        c.a = uint8_t(std::clamp(amounts[i] * 255.0f, 0.0f, 255.0f) + 0.5f);
        g.stops[i] = {c, ts[i], true};
    }
    g.from = g.stops[0].color;
    g.to = g.stops[3].color;
    (void)intensity;
    (void)presence;
    return g;
}

Gradient edge_gradient(float px, float py, float width, float height, float size,
                       Color color, float presence, float border_glow, float flare, bool beam) {
    const float w = std::max(1.0f, width);
    const float h = std::max(1.0f, height);
    const float s = size * (1.0f + kFlareSize * flare) * 0.6f;
    const float ts[4] = {0.0f, 0.36f, 0.72f, 1.0f};
    const float amounts[4] = {1.0f, falloff_alpha(0.36f, 1.0f), falloff_alpha(0.72f, 1.0f),
                              falloff_alpha(1.0f, 1.0f)};
    Gradient g;
    g.enabled = true;
    g.kind = GradientKind::Radial;
    g.radial_cx = px / w * 100.0f;
    g.radial_cy = beam ? 0.0f : py / h * 100.0f;
    g.radial_rx = (s / w) * 100.0f;
    g.radial_ry = (s / h) * 100.0f;
    g.stop_count = 4;
    for (int i = 0; i < 4; ++i) {
        Color c = color;
        c.a = uint8_t(std::clamp(amounts[i] * std::clamp(border_glow * presence * (1.0f + kFlareBoost * flare),
                                                        0.0f, 1.0f) * 255.0f, 0.0f, 255.0f) + 0.5f);
        g.stops[i] = {c, ts[i], true};
    }
    g.from = g.stops[0].color;
    g.to = g.stops[3].color;
    return g;
}

} // namespace logic
} // namespace bamboo::spotlightcard
