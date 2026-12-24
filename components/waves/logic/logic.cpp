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

#include <bamboo/components/waves/WavesLogic.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace bamboo::waves {
namespace {
constexpr float kIntroSeconds = 2.2f;
constexpr float kRippleSpeed = 640.0f;
constexpr float kRippleWidth = 64.0f;
constexpr float kPi = 3.14159265358979323846f;
const float kRippleImpulse = (kRippleWidth * std::sqrt(kPi / 2.0f)) / kRippleSpeed;
constexpr int kMaxVertices = 1600000;

struct V2 { float x = 0.0f, y = 0.0f; };
float clampf(float v, float a, float b) { return std::min(b, std::max(a, v)); }
float smoother01(float t) {
    t = clampf(t, 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}
float ease(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }
float dot2(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
V2 mix2(V2 a, V2 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
float length2(V2 a) { return std::hypot(a.x, a.y); }

const V2 kGradients[12] = {
    {1.0f, 1.0f}, {-1.0f, 1.0f}, {1.0f, -1.0f}, {-1.0f, -1.0f},
    {1.0f, 0.0f}, {-1.0f, 0.0f}, {1.0f, 0.0f}, {-1.0f, 0.0f},
    {0.0f, 1.0f}, {0.0f, -1.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}
};
} // namespace

float WavesState::perlin(float px, float py) const {
    const uint32_t seed = uint32_t(int(std::round(m_props.variation)));
    auto gradient = [seed](float cx, float cy) -> V2 {
        const int ix = int(std::floor(cx));
        const int iy = int(std::floor(cy));
        uint32_t qx = uint32_t(ix + 65536) + seed * 7919u;
        uint32_t qy = uint32_t(iy + 65536) + seed * 104729u;
        const uint32_t rx = (qx >> 1u) ^ qy;
        const uint32_t ry = (qy >> 1u) ^ qx;
        qx = 1103515245u * rx;
        qy = 1103515245u * ry;
        const uint32_t n = 1103515245u * (qx ^ (qy >> 3u));
        return kGradients[(n >> 16u) % 12u];
    };
    const float ix = std::floor(px);
    const float iy = std::floor(py);
    const V2 f{px - ix, py - iy};
    const float n00 = dot2(gradient(ix, iy), f);
    const float n10 = dot2(gradient(ix + 1.0f, iy), {f.x - 1.0f, f.y});
    const float n01 = dot2(gradient(ix, iy + 1.0f), {f.x, f.y - 1.0f});
    const float n11 = dot2(gradient(ix + 1.0f, iy + 1.0f), {f.x - 1.0f, f.y - 1.0f});
    const float ux = ease(f.x), uy = ease(f.y);
    return (n00 + (n10 - n00) * ux) + ((n01 + (n11 - n01) * ux) - (n00 + (n10 - n00) * ux)) * uy;
}

void WavesState::configure(float width, float height, const WavesProps& props) {
    m_props = props;
    m_width = std::max(1.0f, width);
    m_height = std::max(1.0f, height);
    m_cols = std::max(1, int(std::ceil(m_width / kCell)) + 2);
    m_rows = std::max(1, int(std::ceil(m_height / kCell)) + 2);
    m_shift.assign(size_t(m_cols * m_rows) * 2, 0.0f);
    m_velocity.assign(size_t(m_cols * m_rows) * 2, 0.0f);
    m_top = 0;
    m_bottom = -1;
    m_left = 0;
    m_right = -1;
    m_ptr = {};
    m_ripples.clear();
    m_flow = 0.0f;
    m_intro = props.intro ? 0.0f : 1.0f;
    m_now = 0.0;
}

float WavesState::shift_x(int col, int row) const {
    if (col < 0 || row < 0 || col >= m_cols || row >= m_rows) return 0.0f;
    return m_shift[size_t(row * m_cols + col) * 2];
}
float WavesState::shift_y(int col, int row) const {
    if (col < 0 || row < 0 || col >= m_cols || row >= m_rows) return 0.0f;
    return m_shift[size_t(row * m_cols + col) * 2 + 1];
}

void WavesState::include(float x0, float y0, float x1, float y1) {
    const int c0 = int(clampf(std::floor(x0 / kCell), 0.0f, float(m_cols - 1)));
    const int c1 = int(clampf(std::ceil(x1 / kCell), 0.0f, float(m_cols - 1)));
    const int r0 = int(clampf(std::floor(y0 / kCell), 0.0f, float(m_rows - 1)));
    const int r1 = int(clampf(std::ceil(y1 / kCell), 0.0f, float(m_rows - 1)));
    const bool empty = m_bottom < m_top;
    m_top = empty ? r0 : std::min(m_top, r0);
    m_bottom = empty ? r1 : std::max(m_bottom, r1);
    m_left = empty ? c0 : std::min(m_left, c0);
    m_right = empty ? c1 : std::max(m_right, c1);
}

void WavesState::set_pointer(float x, float y, bool inside) {
    if (inside && !m_ptr.inside) {
        m_ptr.sx = x;
        m_ptr.sy = y;
        m_ptr.vx = 0.0f;
        m_ptr.vy = 0.0f;
    }
    m_ptr.x = x;
    m_ptr.y = y;
    m_ptr.inside = inside;
}
void WavesState::set_pointer_inside(bool inside) { m_ptr.inside = inside; }

void WavesState::click(float x, float y) {
    if (!m_props.click_ripple) return;
    Ripple r;
    r.x = x;
    r.y = y;
    r.age = 0.0f;
    r.range = std::max(360.0f, std::hypot(m_width, m_height) * 0.55f);
    m_ripples.push_back(r);
    if (m_ripples.size() > 6) m_ripples.erase(m_ripples.begin());
}

void WavesState::step(double dt_in) {
    const float dt = clampf(float(dt_in), 0.0005f, 0.05f);
    const WavesProps& s = m_props;
    if (!s.paused) m_flow += dt * s.speed;
    if (!s.intro) m_intro = 1.0f;
    else if (m_intro < 1.0f) m_intro = std::min(1.0f, m_intro + dt / kIntroSeconds);
    m_last_dt = dt;

    const float follow = 1.0f - std::exp(-dt / 0.045f);
    const float nx = m_ptr.sx + (m_ptr.x - m_ptr.sx) * follow;
    const float ny = m_ptr.sy + (m_ptr.y - m_ptr.sy) * follow;
    const float blend = 1.0f - std::exp(-dt / 0.06f);
    m_ptr.vx += ((nx - m_ptr.sx) / dt - m_ptr.vx) * blend;
    m_ptr.vy += ((ny - m_ptr.sy) / dt - m_ptr.vy) * blend;
    m_ptr.sx = nx;
    m_ptr.sy = ny;

    const float zeta = 1.0f - 0.85f * clampf(s.bounce, 0.0f, 1.0f);
    const float omega = 4.0f / (zeta * std::max(0.2f, s.return_duration));
    const float radius = std::max(20.0f, s.mouse_radius);
    const float speedNow = std::hypot(m_ptr.vx, m_ptr.vy);
    const float drive = (s.mouse_interaction && m_ptr.inside)
                            ? 26000.0f * std::tanh(speedNow / 1400.0f) * s.mouse_strength
                            : 0.0f;
    if (drive > 1.0f) include(m_ptr.sx - radius, m_ptr.sy - radius, m_ptr.sx + radius, m_ptr.sy + radius);

    struct Live { float x = 0.0f, y = 0.0f, front = 0.0f, power = 0.0f; };
    std::vector<Live> live;
    for (size_t i = 0; i < m_ripples.size();) {
        Ripple& r = m_ripples[i];
        r.age += dt;
        const float front = r.age * kRippleSpeed;
        const float life = 1.0f - front / r.range;
        if (life <= 0.0f) {
            m_ripples.erase(m_ripples.begin() + long(i));
            continue;
        }
        const float reach = front + kRippleWidth * 3.0f;
        include(r.x - reach, r.y - reach, r.x + reach, r.y + reach);
        live.push_back({r.x, r.y, front, (150.0f * omega * life * std::sqrt(life)) / kRippleImpulse});
        ++i;
    }
    if (m_bottom < m_top) return;

    const float stiffness = omega * omega;
    const float damping = 2.0f * zeta * omega;
    const int steps = std::min(16, std::max(1, int(std::ceil(dt / std::min(1.0f / 120.0f, 0.6f / omega)))));
    const float h = dt / float(steps);
    const float dirX = speedNow > 0.001f ? m_ptr.vx / speedNow : 0.0f;
    const float dirY = speedNow > 0.001f ? m_ptr.vy / speedNow : 0.0f;
    float peak = 0.0f;
    for (int row = m_top; row <= m_bottom; ++row) {
        const float y = float(row) * kCell;
        for (int col = m_left; col <= m_right; ++col) {
            const float x = float(col) * kCell;
            const size_t index = size_t(row * m_cols + col) * 2;
            float ax = 0.0f, ay = 0.0f;
            if (drive > 1.0f) {
                const float dist = std::hypot(x - m_ptr.sx, y - m_ptr.sy);
                if (dist < radius) {
                    const float weight = smoother01(1.0f - dist / radius) * drive;
                    ax += dirX * weight;
                    ay += dirY * weight;
                }
            }
            for (const Live& ripple : live) {
                const float ex = x - ripple.x;
                const float ey = y - ripple.y;
                const float dist = std::hypot(ex, ey);
                const float off = (dist - ripple.front) / kRippleWidth;
                if (dist > 0.001f && std::fabs(off) < 3.0f) {
                    const float push = ripple.power * std::exp(-off * off * 2.0f) * smoother01(dist / 56.0f);
                    ax += (ex / dist) * push;
                    ay += (ey / dist) * push;
                }
            }
            float px = m_shift[index];
            float py = m_shift[index + 1];
            float vx = m_velocity[index];
            float vy = m_velocity[index + 1];
            for (int k = 0; k < steps; ++k) {
                vx += (ax - stiffness * px - damping * vx) * h;
                vy += (ay - stiffness * py - damping * vy) * h;
                px += vx * h;
                py += vy * h;
            }
            m_shift[index] = px;
            m_shift[index + 1] = py;
            m_velocity[index] = vx;
            m_velocity[index + 1] = vy;
            peak = std::max(peak, std::fabs(px) + std::fabs(py) + (std::fabs(vx) + std::fabs(vy)) * 0.05f);
        }
    }
    if (peak < 0.02f && drive <= 1.0f && live.empty()) {
        for (int row = m_top; row <= m_bottom; ++row) {
            for (int col = m_left; col <= m_right; ++col) {
                const size_t index = size_t(row * m_cols + col) * 2;
                m_shift[index] = m_shift[index + 1] = 0.0f;
                m_velocity[index] = m_velocity[index + 1] = 0.0f;
            }
        }
        m_top = 0;
        m_bottom = -1;
    }
}

int WavesState::line_count() const {
    const WavesProps& s = m_props;
    const float angle = s.rotation * kPi / 180.0f;
    const float cosA = std::cos(angle), sinA = std::sin(angle);
    const float limit = std::max(12.0f, s.mouse_radius * 0.5f);
    const float margin = s.amplitude * 1.1f + limit + s.spacing * 2.0f + 8.0f;
    const float reachU = (m_width * std::fabs(cosA) + m_height * std::fabs(sinA)) * 0.5f + margin;
    const int half = int(std::ceil(reachU / std::max(2.0f, s.spacing)));
    return half * 2 + 1;
}

void WavesState::build_lines(std::vector<WaveLine>& out) const {
    const WavesProps& s = m_props;
    const float spacing = std::max(2.0f, s.spacing);
    const float scale = std::max(0.05f, s.scale);
    const float angle = s.rotation * kPi / 180.0f;
    const float cosA = std::cos(angle), sinA = std::sin(angle);
    const float limit = std::max(12.0f, s.mouse_radius * 0.5f);
    const float margin = s.amplitude * 1.1f + limit + spacing * 2.0f + 8.0f;
    const float reachU = (m_width * std::fabs(cosA) + m_height * std::fabs(sinA)) * 0.5f + margin;
    const float reachV = (m_width * std::fabs(sinA) + m_height * std::fabs(cosA)) * 0.5f + margin;
    const int half = int(std::ceil(reachU / spacing));
    const int lines = half * 2 + 1;
    float step = kStep;
    int samples = int(std::ceil((reachV * 2.0f) / step)) + 1;
    if (int64_t(lines) * samples * 2 > kMaxVertices) {
        samples = std::max(16, int(kMaxVertices / (lines * 2)));
        step = (reachV * 2.0f) / float(samples - 1);
    }
    const float progress = m_intro;
    const float reveal = s.intro ? (1.0f - std::pow(1.0f - clampf(progress / 0.7f, 0.0f, 1.0f), 3.0f)) * reachU * 1.3f : 1.0e6f;
    const float swell = s.intro ? smoother01((progress - 0.1f) / 0.9f) : 1.0f;
    const float amplitude = s.amplitude * swell;
    const float flowTime = m_flow + s.variation * 37.1f;
    const float freqX = 0.002f / scale, freqY = 0.0015f / scale;
    const float driftX = flowTime * 0.025f, driftY = flowTime * 0.0075f;
    const float band = std::max(1.0f, reachU * 0.3f);
    const uint32_t seed = uint32_t(int(std::round(s.variation)));
    const float startX = -float(half) * spacing;
    const float startY = -reachV;

    auto wave_fn = [&](float rx, float ry) -> V2 {
        const float turn = perlin(rx * freqX + driftX, ry * freqY + driftY) * 12.0f * s.twist;
        const V2 local{rx + std::cos(turn) * amplitude, ry + std::sin(turn) * 0.5f * amplitude};
        return {m_width * 0.5f + (local.x * cosA - local.y * sinA),
                m_height * 0.5f + (local.x * sinA + local.y * cosA)};
    };
    auto node = [&](int col, int row) -> V2 {
        col = std::clamp(col, 0, m_cols - 1);
        row = std::clamp(row, 0, m_rows - 1);
        const size_t index = size_t(row * m_cols + col) * 2;
        return {m_shift[index], m_shift[index + 1]};
    };
    auto field_fn = [&](V2 point, V2& alongX, V2& alongY) -> V2 {
        V2 t{point.x / kCell, point.y / kCell};
        const float bx = std::floor(t.x), by = std::floor(t.y);
        const float fx = t.x - bx, fy = t.y - by;
        auto weights = [](float f, float w[4], float d[4]) {
            const float g = 1.0f - f;
            const float f2 = f * f;
            const float f3 = f2 * f;
            w[0] = g * g * g / 6.0f;
            w[1] = (3.0f * f3 - 6.0f * f2 + 4.0f) / 6.0f;
            w[2] = (-3.0f * f3 + 3.0f * f2 + 3.0f * f + 1.0f) / 6.0f;
            w[3] = f3 / 6.0f;
            d[0] = -g * g * 0.5f;
            d[1] = (3.0f * f2 - 4.0f * f) * 0.5f;
            d[2] = (-3.0f * f2 + 2.0f * f + 1.0f) * 0.5f;
            d[3] = f2 * 0.5f;
        };
        float wx[4], dx[4], wy[4], dy[4];
        weights(fx, wx, dx);
        weights(fy, wy, dy);
        const int ox = int(bx) - 1;
        const int oy = int(by) - 1;
        V2 value{0.0f, 0.0f};
        V2 ax{0.0f, 0.0f};
        V2 ay{0.0f, 0.0f};
        for (int j = 0; j < 4; ++j) {
            V2 row{0.0f, 0.0f};
            V2 rowSlope{0.0f, 0.0f};
            for (int i = 0; i < 4; ++i) {
                const V2 tap = node(ox + i, oy + j);
                row.x += tap.x * wx[i];
                row.y += tap.y * wx[i];
                rowSlope.x += tap.x * dx[i];
                rowSlope.y += tap.y * dx[i];
            }
            value.x += row.x * wy[j];
            value.y += row.y * wy[j];
            ax.x += rowSlope.x * wy[j];
            ax.y += rowSlope.y * wy[j];
            ay.x += row.x * dy[j];
            ay.y += row.y * dy[j];
        }
        const float size = std::hypot(value.x, value.y);
        const float k = size > 0.0001f ? limit * std::tanh(size / limit) / size : 1.0f;
        alongX = {ax.x * (k / kCell), ax.y * (k / kCell)};
        alongY = {ay.x * (k / kCell), ay.y * (k / kCell)};
        return {value.x * k, value.y * k};
    };

    out.resize(size_t(lines));
    for (int k = 0; k < lines; ++k) {
        WaveLine& line = out[size_t(k)];
        line.points.resize(size_t(samples));
        line.energy.resize(size_t(samples));
        const float u = startX + float(k) * spacing;
        const float vShow = clampf((reveal - std::fabs(u)) / band, 0.0f, 1.0f);
        line.show = vShow;
        line.dashed = s.line_style == "dashed";
        uint32_t hash = uint32_t(k) * 747796405u + seed * 2891336453u + 1u;
        hash = ((hash >> ((hash >> 28u) + 4u)) ^ hash) * 277803737u;
        line.phase = float((hash >> 22u) ^ hash) / 4294967295.0f;
        for (int i = 0; i < samples; ++i) {
            const float v = startY + float(i) * step;
            const V2 flowing = wave_fn(u, v);
            const V2 vp = wave_fn(u, v + step);
            const V2 vm = wave_fn(u, v - step);
            const V2 bend{vp.x - vm.x, vp.y - vm.y};
            V2 alongX, alongY;
            const V2 shift = field_fn(flowing, alongX, alongY);
            const V2 point{flowing.x + shift.x, flowing.y + shift.y};
            const float energy = length2(shift);
            line.points[size_t(i)] = {point.x, point.y};
            line.energy[size_t(i)] = energy;
            (void)bend;
        }
    }
}

} // namespace bamboo::waves
