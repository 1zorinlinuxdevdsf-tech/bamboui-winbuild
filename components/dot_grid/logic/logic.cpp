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

#include <bamboo/components/dot_grid/DotGridLogic.hpp>
#include <algorithm>
#include <cmath>

namespace bamboo::dotgrid {
namespace {
float clampf(float v, float a, float b) { return std::min(b, std::max(a, v)); }
float smoother01(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}
} // namespace

void DotGridState::configure(float width, float height, const DotGridProps& props, Color base,
                             Color active) {
    m_props = props;
    m_base = base;
    m_active = active;
    const float size = std::max(0.5f, props.dot_size);
    const float spacing = props.gap;
    m_cell = std::max(2.0f, size + spacing);
    m_cols = std::max(1, int(std::floor((width + spacing) / m_cell)));
    m_rows = std::max(1, int(std::floor((height + spacing) / m_cell)));
    m_start_x = (width - (float(m_cols) * m_cell - spacing)) / 2.0f + size / 2.0f;
    m_start_y = (height - (float(m_rows) * m_cell - spacing)) / 2.0f + size / 2.0f;
    const int count = m_cols * m_rows;
    m_rest.assign(size_t(count) * 2, 0.0f);
    m_offset.assign(size_t(count) * 2, 0.0f);
    m_velocity.assign(size_t(count) * 2, 0.0f);
    m_force.assign(size_t(count) * 2, 0.0f);
    m_next.assign(size_t(count) * 2, 0.0f);
    m_wave.assign(size_t(count) * 4, 0.0f);
    m_energy.assign(size_t(count), 0.0f);
    for (int row = 0; row < m_rows; ++row) {
        for (int col = 0; col < m_cols; ++col) {
            const size_t index = size_t(row * m_cols + col) * 2;
            m_rest[index] = m_start_x + float(col) * m_cell;
            m_rest[index + 1] = m_start_y + float(row) * m_cell;
        }
    }
    m_center_x = width * 0.5f;
    m_center_y = height * 0.5f;
    m_reach = std::hypot(width, height) * 0.5f;
    m_ptr = {};
    m_ptr_vx = m_ptr_vy = 0.0f;
    m_shocks.clear();
    m_intro_start = -1.0;
    m_now = 0.0;
}

void DotGridState::set_pointer(float x, float y, bool inside) {
    const double now = m_now;
    if (inside && m_ptr.inside && m_ptr.time > 0.0) {
        const double elapsed = std::max(0.004, now - m_ptr.time);
        const float vx = float((x - m_ptr.x) / elapsed);
        const float vy = float((y - m_ptr.y) / elapsed);
        m_ptr.vx += (vx - m_ptr.vx) * 0.6f;
        m_ptr.vy += (vy - m_ptr.vy) * 0.6f;
    } else {
        m_ptr.vx = 0.0f;
        m_ptr.vy = 0.0f;
    }
    m_ptr.x = x;
    m_ptr.y = y;
    m_ptr.time = now;
    m_ptr.inside = inside;
}

void DotGridState::set_pointer_inside(bool inside) {
    if (!inside) {
        m_ptr.vx = 0.0f;
        m_ptr.vy = 0.0f;
    }
    m_ptr.inside = inside;
}

void DotGridState::click(float x, float y) {
    m_shocks.push_back({x, y, m_now});
    if (m_shocks.size() > 6) m_shocks.erase(m_shocks.begin());
}

float DotGridState::intro_age() const {
    if (!m_props.intro) return 1.0e9f;
    if (m_intro_start < 0.0) return 0.0f;
    return float(std::max(0.0, m_now - m_intro_start));
}

void DotGridState::step(double dt) {
    dt = std::clamp(dt, 0.0, 0.05);
    if (dt <= 1e-6) return;
    const DotGridProps& s = m_props;
    if (m_props.intro && m_intro_start < 0.0) m_intro_start = m_now;
    const float zeta = 1.0f - 0.85f * clampf(s.bounce, 0.0f, 1.0f);
    const float omega = 4.0f / (zeta * std::max(0.2f, s.return_duration));
    const float stiffness = omega * omega;
    const float damping = 2.0f * zeta * omega;
    const float radius = std::max(1.0f, s.proximity);
    const float speed = std::hypot(m_ptr.vx, m_ptr.vy);
    const float drive = (s.mouse_interaction && m_ptr.inside)
                            ? 6500.0f * std::tanh(speed / 900.0f) * s.strength
                            : 0.0f;
    const float dir_x = speed > 0.001f ? m_ptr.vx / speed : 0.0f;
    const float dir_y = speed > 0.001f ? m_ptr.vy / speed : 0.0f;
    const float width = m_cell * 1.4f;
    const float travel = 650.0f;

    struct ActiveShock {
        float x = 0.0f, y = 0.0f, front = 0.0f, amplitude = 0.0f;
    };
    std::vector<ActiveShock> active;
    active.reserve(m_shocks.size());
    for (const Shock& shock : m_shocks) {
        const float front = float((m_now - shock.start) * double(travel));
        const float power = smoother01(1.0f - front / std::max(1.0f, s.shock_radius));
        active.push_back({shock.x, shock.y, front, power * s.shock_strength * m_cell * 0.24f});
    }
    const float coupling = std::pow(std::max(0.0f, s.tension) * 900.0f, 2.0f) / (m_cell * m_cell);
    const float viscosity = std::sqrt(coupling) * 0.06f;
    const float limit = std::sqrt(stiffness + 8.0f * coupling) + damping + 8.0f * viscosity;
    const int steps = std::min(24, std::max(1, int(std::ceil(float(dt) / std::min(1.0f / 120.0f, 1.2f / limit)))));
    const float h = float(dt) / float(steps);

    for (int i = 0; i < count(); ++i) {
        const size_t index = size_t(i) * 2;
        const float rx = m_rest[index];
        const float ry = m_rest[index + 1];
        float ax = 0.0f;
        float ay = 0.0f;
        if (drive > 0.0f) {
            const float ex = rx + m_offset[index] - m_ptr.x;
            const float ey = ry + m_offset[index + 1] - m_ptr.y;
            const float distance = std::hypot(ex, ey);
            if (distance < radius) {
                const float weight = smoother01(1.0f - distance / radius) * drive;
                const float nx = distance > 0.001f ? ex / distance : 0.0f;
                const float ny = distance > 0.001f ? ey / distance : 0.0f;
                ax += weight * (dir_x + nx * 0.6f);
                ay += weight * (dir_y + ny * 0.6f);
            }
        }
        float wx = 0.0f, wy = 0.0f, wvx = 0.0f, wvy = 0.0f;
        for (const ActiveShock& shock : active) {
            if (shock.amplitude <= 0.0f) continue;
            const float ex = rx - shock.x;
            const float ey = ry - shock.y;
            const float distance = std::hypot(ex, ey);
            const float u = (distance - shock.front) / width;
            if (std::fabs(u) < 3.0f && distance > 0.001f) {
                const float nx = ex / distance;
                const float ny = ey / distance;
                const float profile = std::exp(-u * u);
                const float push = shock.amplitude * profile;
                const float rate = ((shock.amplitude * 2.0f * u * profile) / width) * travel;
                wx += nx * push;
                wy += ny * push;
                wvx += nx * rate;
                wvy += ny * rate;
                ax += nx * push * stiffness * 0.35f;
                ay += ny * push * stiffness * 0.35f;
            }
        }
        m_force[index] = ax;
        m_force[index + 1] = ay;
        const size_t target = size_t(i) * 4;
        m_wave[target] = wx;
        m_wave[target + 1] = wy;
        m_wave[target + 2] = wvx;
        m_wave[target + 3] = wvy;
    }

    const size_t stride = size_t(m_cols) * 2;
    for (int n = 0; n < steps; ++n) {
        for (int row = 0; row < m_rows; ++row) {
            for (int col = 0; col < m_cols; ++col) {
                const size_t index = size_t(row * m_cols + col) * 2;
                float ax = m_force[index] - stiffness * m_offset[index] - damping * m_velocity[index];
                float ay = m_force[index + 1] - stiffness * m_offset[index + 1] - damping * m_velocity[index + 1];
                if (coupling > 0.0f) {
                    float lx = -4.0f * m_offset[index];
                    float ly = -4.0f * m_offset[index + 1];
                    float mx = -4.0f * m_velocity[index];
                    float my = -4.0f * m_velocity[index + 1];
                    if (col > 0) {
                        lx += m_offset[index - 2]; ly += m_offset[index - 1];
                        mx += m_velocity[index - 2]; my += m_velocity[index - 1];
                    }
                    if (col < m_cols - 1) {
                        lx += m_offset[index + 2]; ly += m_offset[index + 3];
                        mx += m_velocity[index + 2]; my += m_velocity[index + 3];
                    }
                    if (row > 0) {
                        lx += m_offset[index - stride]; ly += m_offset[index - stride + 1];
                        mx += m_velocity[index - stride]; my += m_velocity[index - stride + 1];
                    }
                    if (row < m_rows - 1) {
                        lx += m_offset[index + stride]; ly += m_offset[index + stride + 1];
                        mx += m_velocity[index + stride]; my += m_velocity[index + stride + 1];
                    }
                    ax += coupling * lx + viscosity * mx;
                    ay += coupling * ly + viscosity * my;
                }
                m_next[index] = m_velocity[index] + ax * h;
                m_next[index + 1] = m_velocity[index + 1] + ay * h;
            }
        }
        for (size_t i = 0; i < m_offset.size(); ++i) {
            m_velocity[i] = m_next[i];
            m_offset[i] += m_velocity[i] * h;
        }
    }
    for (int i = 0; i < count(); ++i) {
        const size_t index = size_t(i) * 2;
        const size_t target = size_t(i) * 4;
        m_energy[size_t(i)] = std::min(
            1.0f,
            (std::hypot(m_velocity[index] + m_wave[target + 2], m_velocity[index + 1] + m_wave[target + 3]) / 380.0f) * 0.85f +
                (std::hypot(m_offset[index] + m_wave[target], m_offset[index + 1] + m_wave[target + 1]) / (m_cell * 2.2f)) * 0.35f);
    }
    for (size_t i = 0; i < m_shocks.size();) {
        const float front = float((m_now - m_shocks[i].start) * double(travel));
        if (front > s.shock_radius + width * 3.0f) m_shocks.erase(m_shocks.begin() + long(i));
        else ++i;
    }
    const float decay = float(1.0 - std::exp(-dt / 0.08));
    m_ptr_vx = m_ptr.vx;
    m_ptr_vy = m_ptr.vy;
    m_ptr.vx -= m_ptr.vx * decay;
    m_ptr.vy -= m_ptr.vy * decay;
    const float presence_target = (s.mouse_interaction && m_ptr.inside) ? 1.0f : 0.0f;
    m_ptr.presence += (presence_target - m_ptr.presence) * float(1.0 - std::exp(-dt / 0.2));
    // Keep the public pointer velocity in sync with the post-decay value the
    // energy/drive formulas read next frame (original decays after step).
    m_ptr_vx = m_ptr.vx;
    m_ptr_vy = m_ptr.vy;
}

} // namespace bamboo::dotgrid
