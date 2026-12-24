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
#include <bamboo/components/dot_grid/DotGridTypes.hpp>
#include <bamboo/ui/color.hpp>

#include <cstdint>
#include <vector>

namespace bamboo::dotgrid {

// Exact CPU translation of React Bits DotGrid's spring network: rest grid,
// pointer velocity drive, click shock waves, neighbor coupling, energy and
// intro backOut. Pure data, no GPU/canvas dependencies (testable headless).
class DotGridState {
public:
    void configure(float width, float height, const DotGridProps& props, Color base, Color active);
    void set_now(double seconds) { m_now = seconds; }
    [[nodiscard]] double now() const { return m_now; }
    void set_pointer(float x, float y, bool inside);
    void set_pointer_inside(bool inside);
    [[nodiscard]] float pointer_x() const { return m_ptr.x; }
    [[nodiscard]] float pointer_y() const { return m_ptr.y; }
    [[nodiscard]] bool pointer_inside() const { return m_ptr.inside; }
    void click(float x, float y);
    void step(double dt);

    [[nodiscard]] int cols() const { return m_cols; }
    [[nodiscard]] int rows() const { return m_rows; }
    [[nodiscard]] int count() const { return m_cols * m_rows; }
    [[nodiscard]] float cell() const { return m_cell; }
    [[nodiscard]] float rest_x(int i) const { return m_rest[size_t(i) * 2]; }
    [[nodiscard]] float rest_y(int i) const { return m_rest[size_t(i) * 2 + 1]; }
    [[nodiscard]] float offset_x(int i) const { return m_offset[size_t(i) * 2]; }
    [[nodiscard]] float offset_y(int i) const { return m_offset[size_t(i) * 2 + 1]; }
    [[nodiscard]] float energy(int i) const { return m_energy[size_t(i)]; }
    [[nodiscard]] float velocity_x(int i) const { return m_velocity[size_t(i) * 2]; }
    [[nodiscard]] float velocity_y(int i) const { return m_velocity[size_t(i) * 2 + 1]; }
    [[nodiscard]] float wave_x(int i) const { return m_wave[size_t(i) * 4]; }
    [[nodiscard]] float wave_y(int i) const { return m_wave[size_t(i) * 4 + 1]; }
    [[nodiscard]] float pointer_presence() const { return m_ptr.presence; }
    [[nodiscard]] float pointer_vx() const { return m_ptr.vx; }
    [[nodiscard]] float pointer_vy() const { return m_ptr.vy; }
    [[nodiscard]] int shock_count() const { return int(m_shocks.size()); }
    [[nodiscard]] float center_x() const { return m_center_x; }
    [[nodiscard]] float center_y() const { return m_center_y; }
    [[nodiscard]] float reach() const { return m_reach; }
    [[nodiscard]] float intro_age() const;
    [[nodiscard]] const DotGridProps& props() const { return m_props; }
    [[nodiscard]] Color base_color() const { return m_base; }
    [[nodiscard]] Color active_color() const { return m_active; }
    [[nodiscard]] bool intro_active() const { return m_intro_start >= 0.0; }

private:
    struct Shock {
        float x = 0.0f, y = 0.0f;
        double start = 0.0;
    };
    DotGridProps m_props{};
    Color m_base{};
    Color m_active{};
    int m_cols = 1, m_rows = 1;
    float m_cell = 1.0f;
    float m_start_x = 0.0f, m_start_y = 0.0f;
    float m_center_x = 0.0f, m_center_y = 0.0f, m_reach = 1.0f;
    std::vector<float> m_rest, m_offset, m_velocity, m_force, m_next, m_wave, m_energy;
    struct Ptr {
        float x = 0.0f, y = 0.0f, vx = 0.0f, vy = 0.0f;
        double time = 0.0;
        bool inside = false;
        float presence = 0.0f;
    } m_ptr{};
    float m_ptr_vx = 0.0f, m_ptr_vy = 0.0f;
    std::vector<Shock> m_shocks{};
    double m_now = 0.0;
    double m_intro_start = -1.0;
};

} // namespace bamboo::dotgrid
