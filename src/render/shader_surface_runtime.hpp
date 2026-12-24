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
// Deterministic per-surface interaction/time runtime (no GPU, no globals):
// pointer easing or spring integration, event queue consumption (click/drag),
// intro age, time override/offset/speed and packing of the 112-float uniform
// block shared by state passes and the final render pass.

#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/ui/color.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace bamboo::render {

struct SurfaceRuntimeFrame {
    std::array<float, shadersurface::kSurfaceUniformFloats> uniforms{};
    bool reset_state = false;
    double raw_time = 0.0;
    double effective_time = 0.0;
    double dt = 0.0;
    float pointer_x = 0.5f;
    float pointer_y = 0.5f;
    float presence = 0.0f;
    float velocity_x = 0.0f;
    float velocity_y = 0.0f;
    float intro_age = 0.0f;
    float intro_progress = 1.0f;
    float event_strength = 0.0f;
    uint32_t event_kind = 0;
};

struct SurfaceRuntimeInputs {
    const shadersurface::ShaderSurfaceManifest* manifest = nullptr;
    shadersurface::ShaderSurfaceControls controls{};
    std::vector<shadersurface::SurfaceEvent> events{};
    std::array<float, shadersurface::kSurfaceParamSlots * 4> packed_params{};
    std::array<Color, 4> theme_colors{};
    float box_w = 1.0f;
    float box_h = 1.0f;
    bool pointer_inside = false;
    float pointer_x = 0.0f; // local logical px
    float pointer_y = 0.0f;
    float scale = 1.0f;
    uint32_t target_w = 1;
    uint32_t target_h = 1;
    double host_time = 0.0;
};

// Per-renderer-target state. Configure once when the target is created; update
// once per rendered frame. No allocation in steady state except drained events.
class SurfaceRuntime {
public:
    void configure(const shadersurface::ShaderSurfaceManifest* manifest,
                   uint64_t state_instance_id);
    void reset();
    void update(const SurfaceRuntimeInputs& inputs, SurfaceRuntimeFrame& out);

    [[nodiscard]] bool initialized() const { return m_initialized; }
    [[nodiscard]] uint64_t instance_id() const { return m_instance_id; }
    [[nodiscard]] float pointer_x() const { return m_pointer_x; }
    [[nodiscard]] float pointer_y() const { return m_pointer_y; }
    [[nodiscard]] float pointer_presence() const { return m_presence; }
    [[nodiscard]] float velocity_x() const { return m_velocity_x; }
    [[nodiscard]] float velocity_y() const { return m_velocity_y; }
    [[nodiscard]] float intro_age() const { return m_intro_age; }
    [[nodiscard]] float intro_progress() const { return m_intro_progress; }
    [[nodiscard]] double effective_time() const { return m_effective_time; }
    [[nodiscard]] float drag_x() const { return m_drag_x; }
    [[nodiscard]] float drag_y() const { return m_drag_y; }
    [[nodiscard]] bool dragging() const { return m_pointer_down; }
    [[nodiscard]] float drag_travel() const { return m_drag_travel; }
    [[nodiscard]] uint64_t click_count() const { return m_click_count; }

private:
    const shadersurface::ShaderSurfaceManifest* m_manifest = nullptr;
    uint64_t m_instance_id = 0;
    bool m_initialized = false;
    bool m_was_paused = false;
    double m_host_origin = 0.0;
    double m_last_raw_time = 0.0;
    double m_intro_origin = 0.0;
    uint64_t m_intro_generation = 0;
    uint64_t m_reset_generation = 0;
    float m_pointer_x = 0.5f;
    float m_pointer_y = 0.5f;
    float m_velocity_x = 0.0f;
    float m_velocity_y = 0.0f;
    float m_presence = 0.0f;
    float m_intro_age = 0.0f;
    float m_intro_progress = 1.0f;
    double m_effective_time = 0.0;
    // Events/drag/click state.
    bool m_pointer_down = false;
    float m_drag_x = 0.5f;
    float m_drag_y = 0.5f;
    float m_drag_travel = 0.0f;
    float m_last_click_x = 0.5f;
    float m_last_click_y = 0.5f;
    double m_last_click_time = -1.0;
    uint64_t m_click_count = 0;
};

} // namespace bamboo::render
