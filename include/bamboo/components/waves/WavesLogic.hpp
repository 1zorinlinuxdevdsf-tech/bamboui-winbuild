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
#include <bamboo/canvas/Canvas2D.hpp>
#include <bamboo/components/waves/WavesTypes.hpp>
#include <bamboo/ui/color.hpp>
#include <vector>

namespace bamboo::waves {

struct WaveLine {
    std::vector<canvas::CanvasPoint> points{};
    std::vector<float> energy{};
    float show = 1.0f;
    float phase = 0.0f;
    bool dashed = false;
};

// Exact CPU side of React Bits Waves: Perlin twist wave, 2D spring field LUT
// (CELL=12, STEP=4, click ripples, pointer velocity drive), Catmull-Rom field
// sampling with tanh limit, and ribbon centerlines per line.
class WavesState {
public:
    void configure(float width, float height, const WavesProps& props);
    void set_now(double seconds) { m_now = seconds; }
    void set_pointer(float x, float y, bool inside);
    void set_pointer_inside(bool inside);
    void click(float x, float y);
    void step(double dt);
    void build_lines(std::vector<WaveLine>& out) const;

    [[nodiscard]] const WavesProps& props() const { return m_props; }
    [[nodiscard]] float view_width() const { return m_width; }
    [[nodiscard]] float view_height() const { return m_height; }
    [[nodiscard]] float cell() const { return kCell; }
    [[nodiscard]] int cols() const { return m_cols; }
    [[nodiscard]] int rows() const { return m_rows; }
    [[nodiscard]] int active_top() const { return m_top; }
    [[nodiscard]] int active_bottom() const { return m_bottom; }
    [[nodiscard]] float shift_x(int col, int row) const;
    [[nodiscard]] float shift_y(int col, int row) const;
    [[nodiscard]] float flow() const { return m_flow; }
    [[nodiscard]] float intro() const { return m_intro; }
    [[nodiscard]] float pointer_x() const { return m_ptr.x; }
    [[nodiscard]] float pointer_y() const { return m_ptr.y; }
    [[nodiscard]] float pointer_vx() const { return m_ptr.vx; }
    [[nodiscard]] float pointer_vy() const { return m_ptr.vy; }
    [[nodiscard]] int ripple_count() const { return int(m_ripples.size()); }
    [[nodiscard]] int line_count() const;
    [[nodiscard]] float perlin(float x, float y) const;
    [[nodiscard]] static constexpr float kCell = 12.0f;
    [[nodiscard]] static constexpr float kStep = 4.0f;

private:
    struct Ripple { float x = 0.0f, y = 0.0f, age = 0.0f, range = 360.0f; };
    WavesProps m_props{};
    float m_width = 1.0f, m_height = 1.0f;
    int m_cols = 1, m_rows = 1;
    std::vector<float> m_shift, m_velocity;
    int m_top = 0, m_bottom = -1, m_left = 0, m_right = -1;
    struct Ptr {
        float x = 0.0f, y = 0.0f, sx = 0.0f, sy = 0.0f, vx = 0.0f, vy = 0.0f;
        bool inside = false;
    } m_ptr{};
    std::vector<Ripple> m_ripples{};
    float m_flow = 0.0f, m_intro = 1.0f;
    double m_now = 0.0;
    float m_last_dt = 0.0f;
    void include(float x0, float y0, float x1, float y1);
};

} // namespace bamboo::waves
