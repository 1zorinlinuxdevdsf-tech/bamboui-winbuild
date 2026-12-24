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
// GPU execution plan for one shader_surface target: compiles the preset WGSL
// once, owns the declared state textures (ping-pong pairs cleared on
// creation/reset), runs the state passes in order and the final render pass.
// Bind groups are cached per pass/parity so steady-state frames allocate none.

#include <bamboo/components/shader_surface/ShaderSurfaceTypes.hpp>
#include <bamboo/gpu/Descriptors.hpp>
#include <bamboo/gpu/PipelineCache.hpp>
#include <bamboo/gpu/Resources.hpp>

#include <dawn/webgpu_cpp.h>

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace bamboo::gpu { class Device; }

namespace bamboo::render {

class ShaderSurfaceGpuPlan {
public:
    ShaderSurfaceGpuPlan() = default;

    bool init(const bamboo::gpu::Device& device, bamboo::gpu::PipelineCache& cache,
              const shadersurface::ShaderSurfaceManifest& manifest, std::string* error);
    bool resize(uint32_t final_w, uint32_t final_h, std::string* error);
    void request_state_clear() { m_need_clear = true; }
    void reset();

    [[nodiscard]] bool ready() const { return m_ready; }
    [[nodiscard]] uint32_t state_width(int index) const;
    [[nodiscard]] uint32_t state_height(int index) const;
    [[nodiscard]] uint32_t state_count() const { return uint32_t(m_states.size()); }
    // Diagnostics: steady-state frames must not create new bind groups or
    // re-clear state textures.
    [[nodiscard]] uint64_t bind_groups_created() const { return m_bind_groups_created; }
    [[nodiscard]] uint64_t state_clears() const { return m_state_clears; }
    [[nodiscard]] uint64_t passes_executed() const { return m_passes_executed; }
    [[nodiscard]] const std::string& error() const { return m_error; }

    // Encodes clears (when needed), every state pass and the final pass into
    // `encoder`, rendering to `final_view`. Uniforms are 112 floats.
    bool render(wgpu::CommandEncoder& encoder, const wgpu::TextureView& final_view,
                const wgpu::TextureView& input_view,
                const std::array<float, shadersurface::kSurfaceUniformFloats>& uniforms,
                bool clear_final, const wgpu::Color& clear_color);

private:
    struct StateSlot {
        shadersurface::SurfaceStateTextureSpec spec{};
        bamboo::gpu::Texture texture[2];
        bamboo::gpu::TextureView view[2];
        wgpu::TextureView raw_view[2];
        uint32_t width = 0;
        uint32_t height = 0;
        int current = 0;
    };
    struct PassGpu {
        bamboo::gpu::Pipeline pipeline;
        int target_slot = -1;
        bool clear = false;
    };

    std::pair<uint64_t, wgpu::BindGroup> make_bind_group(
        uint32_t mask, int pass_index, bool final_pass, uint64_t input_view_id,
        const wgpu::TextureView& input_view);
    bool begin_clears(wgpu::CommandEncoder& encoder);

    const bamboo::gpu::Device* m_device = nullptr;
    wgpu::Device m_raw_device{};
    const shadersurface::ShaderSurfaceManifest* m_manifest = nullptr;
    bamboo::gpu::BindGroupLayout m_layout;
    bamboo::gpu::Sampler m_sampler;
    bamboo::gpu::Buffer m_uniform_buffer;
    bamboo::gpu::Pipeline m_final_pipeline;
    std::vector<StateSlot> m_states;
    std::vector<PassGpu> m_passes;
    std::unordered_map<uint64_t, wgpu::BindGroup> m_bind_groups;
    uint32_t m_final_w = 0;
    uint32_t m_final_h = 0;
    uint64_t m_bind_groups_created = 0;
    uint64_t m_state_clears = 0;
    uint64_t m_passes_executed = 0;
    bool m_ready = false;
    bool m_need_clear = true;
    std::string m_error{};
};

} // namespace bamboo::render
