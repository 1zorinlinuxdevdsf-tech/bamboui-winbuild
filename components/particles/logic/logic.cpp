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

#include <bamboo/components/particles/ParticlesLogic.hpp>
#include <algorithm>
#include <cmath>

namespace bamboo::particles {
namespace {
constexpr float kDepth = 10.0f;
constexpr float kNear = 0.1f;
constexpr float kFar = 100.0f;
constexpr float kIntroSeconds = 1.8f;
constexpr float kBurstSeconds = 1.5f;
constexpr float kBurstSpeed = 520.0f;
constexpr float kBurstWidth = 46.0f;
constexpr float kPi = 3.14159265358979323846f;

float clampf(float v, float a, float b) { return std::min(b, std::max(a, v)); }
float smooth01(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
float wrapf(float value, float span) {
    const float r = std::fmod(value, span);
    return r < 0.0f ? r + span : r;
}
struct Rng {
    uint32_t state = 0;
    explicit Rng(uint32_t seed) : state(seed) {}
    float next() {
        state += 0x6d2b79f5u;
        uint32_t t = state;
        t = (t ^ (t >> 15)) * (t | 1u);
        t ^= t + (t ^ (t >> 7)) * (t | 61u);
        return float((t ^ (t >> 14)) >> 8) / 16777216.0f;
    }
};
} // namespace

float ParticlesState::focal() {
    return 1.0f / std::tan(7.5f * kPi / 180.0f);
}

void ParticlesState::configure(float width, float height, const ParticlesProps& props,
                               const std::vector<Color>& colors) {
    m_props = props;
    m_width = std::max(1.0f, width);
    m_height = std::max(1.0f, height);
    m_shape = 0;
    if (props.shape == "square") m_shape = 1;
    else if (props.shape == "ring") m_shape = 2;
    else if (props.shape == "sparkle") m_shape = 3;
    m_effect = 0;
    if (props.hover_effect == "repel") m_effect = 1;
    else if (props.hover_effect == "attract") m_effect = 2;
    m_drift = 0;
    if (props.drift == "up") m_drift = 1;
    else if (props.drift == "down") m_drift = 2;
    else if (props.drift == "forward") m_drift = 3;
    m_count = int(clampf(std::round(props.particle_count), 1.0f, 20000.0f));
    Rng rng(uint32_t(int(props.variation) * 7919 + 1));
    m_positions.assign(size_t(m_count) * 3, 0.0f);
    m_randoms.assign(size_t(m_count) * 4, 0.0f);
    m_colors.assign(size_t(m_count), colors.empty() ? Color{255, 255, 255, 255} : colors[0]);
    const size_t swatches = colors.empty() ? 1 : colors.size();
    for (int i = 0; i < m_count; ++i) {
        float x = 0.0f, y = 0.0f, z = 0.0f, len = 0.0f;
        do {
            x = rng.next() * 2.0f - 1.0f;
            y = rng.next() * 2.0f - 1.0f;
            z = rng.next() * 2.0f - 1.0f;
            len = x * x + y * y + z * z;
        } while (len > 1.0f || len == 0.0f);
        const float r = std::cbrt(rng.next());
        m_positions[size_t(i) * 3] = x * r;
        m_positions[size_t(i) * 3 + 1] = y * r;
        m_positions[size_t(i) * 3 + 2] = z * r;
        for (int c = 0; c < 4; ++c) m_randoms[size_t(i) * 4 + size_t(c)] = rng.next();
        const size_t pick = std::min(swatches - 1, size_t(std::floor(rng.next() * float(swatches))));
        m_colors[size_t(i)] = colors.empty() ? Color{255, 255, 255, 255} : colors[pick];
    }
    m_screen_x.assign(size_t(m_count), 0.0f);
    m_screen_y.assign(size_t(m_count), 0.0f);
    m_screen_ahead.assign(size_t(m_count), 0.0f);
    m_screen_alpha.assign(size_t(m_count), 0.0f);
    m_screen_radius.assign(size_t(m_count), 0.0f);
    m_screen_lane.assign(size_t(m_count), 0.0f);
    m_screen_flash.assign(size_t(m_count), 0.0f);
    m_clock = 0.0f;
    m_spin = 0.0f;
    m_travel = 0.0f;
    m_offset_x = 0.0f;
    m_offset_y = 0.0f;
    m_reveal = props.intro ? 0.0f : 1.0f;
    m_ptr = {};
    m_ptr_sx = m_ptr_sy = m_ptr_active = 0.0f;
    m_bursts.clear();
    m_now = 0.0;
    project();
}

void ParticlesState::set_pointer(float x, float y, bool inside) {
    const bool was = m_ptr.inside;
    m_ptr.inside = inside;
    if (!inside) return;
    m_ptr.x = x;
    m_ptr.y = m_height - y;
    m_ptr.nx = (x / std::max(1.0f, m_width)) * 2.0f - 1.0f;
    m_ptr.ny = -((y / std::max(1.0f, m_height)) * 2.0f - 1.0f);
    if (!was) {
        m_ptr_sx = m_ptr.x;
        m_ptr_sy = m_ptr.y;
    }
}

void ParticlesState::set_pointer_inside(bool inside) { m_ptr.inside = inside; }

void ParticlesState::click(float x, float y) {
    if (!m_props.click_burst) return;
    const float px = x;
    const float py = m_height - y;
    m_bursts.push_back({px, py, 0.0f});
    if (m_bursts.size() > 4) m_bursts.erase(m_bursts.begin());
}

void ParticlesState::step(double dt_in) {
    const float dt = clampf(float(dt_in), 0.0005f, 0.05f);
    const ParticlesProps& s = m_props;
    const float pace = dt * s.speed;
    m_clock += pace;
    if (!s.disable_rotation) m_spin += pace * 0.6f;
    m_travel += dt * s.drift_speed * (m_drift == 3 ? 6.0f : 0.9f);
    const bool engaged = s.move_particles_on_hover && m_ptr.inside;
    const float follow = 1.0f - std::exp(-dt / 0.35f);
    const float parallax = (engaged && m_effect == 0) ? s.particle_hover_factor : 0.0f;
    m_offset_x += (-m_ptr.nx * parallax - m_offset_x) * follow;
    m_offset_y += (-m_ptr.ny * parallax - m_offset_y) * follow;
    m_ptr_sx += (m_ptr.x - m_ptr_sx) * (1.0f - std::exp(-dt / 0.06f));
    m_ptr_sy += (m_ptr.y - m_ptr_sy) * (1.0f - std::exp(-dt / 0.06f));
    m_ptr_active += ((engaged ? 1.0f : 0.0f) - m_ptr_active) * (1.0f - std::exp(-dt / 0.2f));
    for (size_t i = 0; i < m_bursts.size();) {
        m_bursts[i].age += dt;
        if (m_bursts[i].age >= kBurstSeconds) m_bursts.erase(m_bursts.begin() + long(i));
        else ++i;
    }
    if (!s.intro) m_reveal = 1.0f;
    else if (m_reveal < 1.0f) m_reveal = std::min(1.0f, m_reveal + dt / kIntroSeconds);
    project();
}

void ParticlesState::project() {
    const ParticlesProps& s = m_props;
    const float aspect = m_width / m_height;
    const float time = m_clock;
    const float elapsed = m_clock * 1000.0f;
    const float rx = s.disable_rotation ? 0.0f : std::sin(elapsed * 0.0002f) * 0.1f;
    const float ry = s.disable_rotation ? 0.0f : std::cos(elapsed * 0.0005f) * 0.15f;
    const float rz = s.disable_rotation ? 0.0f : m_spin;
    const float sx = std::sin(rx), cx = std::cos(rx);
    const float sy = std::sin(ry), cy = std::cos(ry);
    const float sz = std::sin(rz), cz = std::cos(rz);
    const float m[9] = {
        cy * cz + sy * sx * sz, cx * sz, -sy * cz + cy * sx * sz,
        -cy * sz + sy * sx * cz, cx * cz, sy * sz + cy * sx * cz,
        sy * cx, -sx, cy * cx
    };
    const float ease = 1.0f - std::pow(1.0f - clampf(m_reveal, 0.0f, 1.0f), 3.0f);
    const float ox = m_offset_x;
    const float oy = m_offset_y;
    const float oz = -(1.0f - ease) * 70.0f;
    const float span_y = s.particle_spread * 2.0f + 3.0f;
    const float span_z = s.particle_spread * kDepth * 2.0f + 3.0f;
    const float camera = std::max(1.0f, s.camera_distance);
    const float radius = std::max(20.0f, s.hover_radius);
    const float active = (m_effect != 0) ? m_ptr_active : 0.0f;
    const float focal_len = focal();
    const int total = m_count;
    for (int i = 0; i < total; ++i) {
        const float px = m_positions[size_t(i) * 3] * s.particle_spread;
        const float py = m_positions[size_t(i) * 3 + 1] * s.particle_spread;
        const float pz = m_positions[size_t(i) * 3 + 2] * s.particle_spread * kDepth;
        const float r0 = m_randoms[size_t(i) * 4];
        const float r1 = m_randoms[size_t(i) * 4 + 1];
        const float r2 = m_randoms[size_t(i) * 4 + 2];
        const float r3 = m_randoms[size_t(i) * 4 + 3];
        const float bobx = std::sin(time * r2 + 6.28f * r3) * (0.1f + 1.4f * r0);
        const float boby = std::sin(time * r1 + 6.28f * r0) * (0.1f + 1.4f * r3);
        const float bobz = std::sin(time * r3 + 6.28f * r1) * (0.1f + 1.4f * r2);
        const float wx = m[0] * px + m[3] * py + m[6] * pz + ox + bobx;
        float wy = m[1] * px + m[4] * py + m[7] * pz + oy + boby;
        float wz = m[2] * px + m[5] * py + m[8] * pz + oz + bobz;
        float edge = 1.0f;
        if (m_drift == 1 || m_drift == 2) {
            const float k = wrapf(r3 * span_y + oy + boby + (m_drift == 1 ? m_travel : -m_travel), span_y);
            wy = k - span_y * 0.5f;
            edge = smooth01(k / (span_y * 0.12f)) * smooth01((span_y - k) / (span_y * 0.12f));
        } else if (m_drift == 3) {
            const float k = wrapf(r1 * span_z + oz + bobz + m_travel, span_z);
            wz = k - span_z * 0.5f;
            edge = smooth01(k / (span_z * 0.1f));
        }
        const float ahead = camera - wz;
        if (ahead < kNear || ahead > kFar) {
            m_screen_alpha[size_t(i)] = 0.0f;
            m_screen_radius[size_t(i)] = 0.0f;
            continue;
        }
        const float close = smooth01((ahead - 1.0f) / 3.0f);
        edge *= close;
        float screenx = ((wx * focal_len) / aspect / ahead) * 0.5f * m_width + m_width * 0.5f;
        float screeny = ((wy * focal_len) / ahead) * 0.5f * m_height + m_height * 0.5f;
        float dx = 0.0f, dy = 0.0f;
        float flash = 0.0f;
        if (active > 0.001f) {
            const float ex = screenx - m_ptr_sx;
            const float ey = screeny - m_ptr_sy;
            const float reach = std::hypot(ex, ey);
            const float falloff = std::exp(-(ex * ex + ey * ey) / (radius * radius)) * s.particle_hover_factor * active;
            if (m_effect == 1 && reach > 0.001f) {
                dx += (ex / reach) * radius * 0.5f * falloff;
                dy += (ey / reach) * radius * 0.5f * falloff;
            } else if (m_effect == 2) {
                dx -= ex * 0.6f * falloff;
                dy -= ey * 0.6f * falloff;
            }
        }
        for (const Burst& burst : m_bursts) {
            const float progress = burst.age / kBurstSeconds;
            const float ex = screenx - burst.x;
            const float ey = screeny - burst.y;
            const float reach = std::hypot(ex, ey);
            if (reach < 0.001f) continue;
            const float wave = std::exp(-std::pow((reach - progress * kBurstSpeed) / kBurstWidth, 2.0f));
            const float ramp = smooth01(reach / 30.0f);
            const float push = wave * (1.0f - progress) * (1.0f - progress) * 56.0f * ramp;
            dx += (ex / reach) * push;
            dy += (ey / reach) * push;
            flash += wave * (1.0f - progress) * (1.0f - progress);
        }
        screenx += dx;
        screeny += dy;
        const float far = smooth01((kFar - ahead) / (kFar - kFar * 0.9f));
        const float reveal = clampf(m_reveal * 1.6f - r2 * 0.6f, 0.0f, 1.0f);
        m_screen_x[size_t(i)] = screenx;
        m_screen_y[size_t(i)] = screeny;
        m_screen_ahead[size_t(i)] = ahead;
        m_screen_alpha[size_t(i)] = far * edge * reveal * reveal;
        const float dist = std::hypot(std::hypot(wx, wy), wz - camera);
        const float diameter = (s.size_randomness <= 0.0f
                                    ? s.particle_base_size
                                    : s.particle_base_size * (1.0f + s.size_randomness * (r0 - 0.5f)) / std::max(dist, 0.001f))
            * (1.0f + std::min(flash, 1.0f) * 0.6f);
        const float pradius = std::max(diameter, 1.0f) * 0.5f;
        const float coverage = std::min(1.0f, diameter * diameter);
        const float blur = s.depth_of_field * 14.0f * std::max(camera + 14.0f - dist, 0.0f) / std::max(dist, 1.0f);
        const float twinkle = 1.0f - s.twinkle * 0.6f * (0.5f + 0.5f * std::sin(time * (6.0f + r1 * 14.0f) + r3 * 40.0f));
        const float focus = pradius / (pradius + blur);
        m_screen_radius[size_t(i)] = pradius;
        m_screen_lane[size_t(i)] = std::max(focus, 0.35f);
        m_screen_flash[size_t(i)] = std::max(coverage * twinkle * (1.0f + flash * 1.4f), 0.0f);
    }
}

} // namespace bamboo::particles
