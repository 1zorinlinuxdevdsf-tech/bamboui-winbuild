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

#pragma once
#include <bamboo/components/particles/ParticlesTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <vector>

namespace bamboo::particles {

// Pure deterministic translation of React Bits Particles' seeded cloud,
// rotation/projection, hover parallax/repel/attract, click bursts, drift,
// twinkle, connections and intro reveal. Rendering is done by the Canvas2D
// front-end; this state stays headless-testable.
class ParticlesState {
public:
    void configure(float width, float height, const ParticlesProps& props,
                   const std::vector<Color>& colors);
    void set_now(double seconds) { m_now = seconds; }
    void set_pointer(float x, float y, bool inside); // x/y top-left local CSS px
    void set_pointer_inside(bool inside);
    void click(float x, float y);
    void step(double dt);
    void project();

    [[nodiscard]] int count() const { return m_count; }
    [[nodiscard]] int shape_code() const { return m_shape; }
    [[nodiscard]] int hover_effect_code() const { return m_effect; }
    [[nodiscard]] int drift_code() const { return m_drift; }
    [[nodiscard]] const ParticlesProps& props() const { return m_props; }
    [[nodiscard]] float clock() const { return m_clock; }
    [[nodiscard]] float reveal() const { return m_reveal; }
    [[nodiscard]] float view_width() const { return m_width; }
    [[nodiscard]] float view_height() const { return m_height; }
    [[nodiscard]] float pointer_screen_x() const { return m_ptr_sx; }
    [[nodiscard]] float pointer_screen_y() const { return m_ptr_sy; }
    [[nodiscard]] float pointer_active() const { return m_ptr_active; }
    [[nodiscard]] float pointer_local_x() const { return m_ptr.x; }
    [[nodiscard]] float pointer_local_y() const { return m_height - m_ptr.y; }
    [[nodiscard]] float position(int i, int axis) const { return m_positions[size_t(i) * 3 + size_t(axis)]; }
    [[nodiscard]] float random(int i, int c) const { return m_randoms[size_t(i) * 4 + size_t(c)]; }
    [[nodiscard]] Color tint(int i) const { return m_colors[size_t(i)]; }
    [[nodiscard]] float screen_x(int i) const { return m_screen_x[size_t(i)]; }
    [[nodiscard]] float screen_y(int i) const { return m_screen_y[size_t(i)]; }
    [[nodiscard]] float screen_alpha(int i) const { return m_screen_alpha[size_t(i)]; }
    [[nodiscard]] float screen_ahead(int i) const { return m_screen_ahead[size_t(i)]; }
    [[nodiscard]] float screen_radius(int i) const { return m_screen_radius[size_t(i)]; }
    [[nodiscard]] float screen_alpha_particle(int i) const { return m_screen_lane[size_t(i)]; }
    [[nodiscard]] float screen_flash(int i) const { return m_screen_flash[size_t(i)]; }
    [[nodiscard]] int burst_count() const { return int(m_bursts.size()); }
    [[nodiscard]] static float focal();

private:
    struct Burst { float x = 0.0f, y = 0.0f, age = 0.0f; };
    struct Ptr {
        float x = 0.0f, y = 0.0f; // bottom-up screen coords
        float sx = 0.0f, sy = 0.0f;
        float nx = 0.0f, ny = 0.0f;
        bool inside = false;
        float active = 0.0f;
    };
    ParticlesProps m_props{};
    float m_width = 1.0f, m_height = 1.0f;
    int m_shape = 0, m_effect = 0, m_drift = 0;
    int m_count = 0;
    std::vector<float> m_positions, m_randoms;
    std::vector<Color> m_colors;
    std::vector<float> m_screen_x, m_screen_y, m_screen_ahead, m_screen_alpha;
    std::vector<float> m_screen_radius, m_screen_lane, m_screen_flash;
    float m_clock = 0.0f, m_spin = 0.0f, m_travel = 0.0f;
    float m_offset_x = 0.0f, m_offset_y = 0.0f;
    float m_reveal = 1.0f;
    float m_ptr_sx = 0.0f, m_ptr_sy = 0.0f, m_ptr_active = 0.0f;
    Ptr m_ptr{};
    std::vector<Burst> m_bursts;
    double m_now = 0.0;
};

} // namespace bamboo::particles
