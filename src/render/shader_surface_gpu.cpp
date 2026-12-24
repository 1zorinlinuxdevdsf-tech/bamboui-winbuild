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

#include "shader_surface_gpu.hpp"

#include "gpu/bridge.hpp"

#include <bamboo/core/bench.hpp>
#include <bamboo/core/log.hpp>
#include <bamboo/gpu/Device.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace bamboo::render {

namespace gpubridge = bamboo::gpu::bridge;

namespace {
using bamboo::gpu::BlendMode;
using bamboo::gpu::TextureFormat;
using bamboo::gpu::TextureUsage;

TextureFormat to_gpu_format(shadersurface::StateTextureFormat f) {
    return f == shadersurface::StateTextureFormat::Rgba8Unorm
               ? TextureFormat::RGBA8Unorm
               : TextureFormat::RGBA16Float;
}
BlendMode to_blend(shadersurface::SurfacePassBlend b) {
    switch (b) {
        case shadersurface::SurfacePassBlend::None: return BlendMode::None;
        case shadersurface::SurfacePassBlend::Alpha: return BlendMode::Alpha;
        case shadersurface::SurfacePassBlend::Premultiplied: return BlendMode::Premultiplied;
        case shadersurface::SurfacePassBlend::Additive: return BlendMode::Additive;
    }
    return BlendMode::None;
}
} // namespace

bool ShaderSurfaceGpuPlan::init(const bamboo::gpu::Device& device,
                                bamboo::gpu::PipelineCache& cache,
                                const shadersurface::ShaderSurfaceManifest& manifest,
                                std::string* error) {
    m_device = &device;
    m_raw_device = gpubridge::device(device);
    m_manifest = &manifest;
    m_ready = false;
    m_error.clear();
    if (!device.valid()) {
        m_error = "shader_surface: invalid GPU device";
        if (error) *error = m_error;
        return false;
    }
    bamboo::gpu::ShaderDesc sd;
    sd.label = "surface:" + manifest.id;
    sd.wgsl = manifest.wgsl;
    bamboo::gpu::ShaderModule module = device.compile_shader(sd);
    if (!module.valid()) {
        m_error = "shader_surface '" + manifest.id + "' WGSL error:\n" + module.diagnostics();
        if (error) *error = m_error;
        BAMBOO_ERROR("%s", m_error.c_str());
        return false;
    }

    // Bind group layout: 0 uniform, 1 input texture, 2 sampler, 3..3+N state.
    bamboo::gpu::BindGroupLayoutDesc ld;
    ld.label = "bamboo shader surface layout";
    ld.entries = {
        {0, bamboo::gpu::ShaderStage::Vertex | bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::UniformBuffer,
         shadersurface::kSurfaceUniformBytes, false, true},
        {1, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Texture, 0, false, true},
        {2, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Sampler, 0, false, true},
    };
    for (size_t i = 0; i < manifest.state_textures.size(); ++i) {
        ld.entries.push_back({uint32_t(shadersurface::kSurfaceStateBindingBase + int(i)),
                              bamboo::gpu::ShaderStage::Fragment,
                              bamboo::gpu::BindGroupLayoutEntry::Kind::Texture, 0, false,
                              true});
    }
    m_layout = device.create_bind_group_layout(ld);
    if (!m_layout.valid()) {
        m_error = "shader_surface '" + manifest.id + "': bind group layout failed";
        if (error) *error = m_error;
        return false;
    }

    bamboo::gpu::SamplerDesc samp;
    samp.min_filter = bamboo::gpu::FilterMode::Linear;
    samp.mag_filter = bamboo::gpu::FilterMode::Linear;
    samp.address_u = bamboo::gpu::AddressMode::ClampToEdge;
    samp.address_v = bamboo::gpu::AddressMode::ClampToEdge;
    samp.label = "bamboo surface sampler";
    m_sampler = device.create_sampler(samp);
    if (!m_sampler.valid()) {
        m_error = "shader_surface '" + manifest.id + "': sampler failed";
        if (error) *error = m_error;
        return false;
    }

    bamboo::gpu::BufferDesc bd;
    bd.size = shadersurface::kSurfaceUniformBytes;
    bd.usage = bamboo::gpu::BufferUsage::Uniform | bamboo::gpu::BufferUsage::CopyDst;
    bd.label = "bamboo surface uniform";
    m_uniform_buffer = device.create_buffer(bd);
    if (!m_uniform_buffer.valid()) {
        m_error = "shader_surface '" + manifest.id + "': uniform buffer failed";
        if (error) *error = m_error;
        return false;
    }

    // Final pipeline (RGBA8 target, no blend: the composite pass applies it).
    {
        bamboo::gpu::PipelineDesc pd;
        pd.label = "surface:" + manifest.id;
        pd.shader = module;
        pd.vertex_entry = manifest.vertex_entry;
        pd.fragment_entry = manifest.fragment_entry;
        pd.layouts = {m_layout};
        pd.color_format = TextureFormat::RGBA8Unorm;
        pd.blend = BlendMode::None;
        m_final_pipeline = cache.get_or_create(pd);
        if (!m_final_pipeline.valid()) {
            m_error = "shader_surface '" + manifest.id + "' pipeline error: " +
                      m_final_pipeline.diagnostics();
            if (error) *error = m_error;
            BAMBOO_ERROR("%s", m_error.c_str());
            return false;
        }
    }

    // State pass pipelines.
    m_passes.clear();
    m_passes.reserve(manifest.passes.size());
    for (const shadersurface::SurfacePassSpec& pass : manifest.passes) {
        bamboo::gpu::PipelineDesc pd;
        pd.label = "surface:" + manifest.id + ":" + pass.id;
        pd.shader = module;
        pd.vertex_entry = pass.vertex_entry;
        pd.fragment_entry = pass.fragment_entry;
        pd.layouts = {m_layout};
        const int slot = manifest.state_index(pass.target);
        if (slot < 0) {
            m_error = "shader_surface '" + manifest.id + "': unknown pass target '" +
                      pass.target + "'";
            if (error) *error = m_error;
            return false;
        }
        pd.color_format = to_gpu_format(manifest.state_textures[size_t(slot)].format);
        pd.blend = to_blend(pass.blend);
        PassGpu gpu;
        gpu.pipeline = cache.get_or_create(pd);
        gpu.target_slot = slot;
        gpu.clear = pass.clear;
        if (!gpu.pipeline.valid()) {
            m_error = "shader_surface '" + manifest.id + "' pass '" + pass.id +
                      "' pipeline error: " + gpu.pipeline.diagnostics();
            if (error) *error = m_error;
            BAMBOO_ERROR("%s", m_error.c_str());
            return false;
        }
        m_passes.push_back(std::move(gpu));
    }

    m_states.clear();
    m_states.resize(manifest.state_textures.size());
    for (size_t i = 0; i < m_states.size(); ++i) m_states[i].spec = manifest.state_textures[i];
    m_bind_groups.clear();
    m_final_w = m_final_h = 0;
    m_ready = true;
    return true;
}

void ShaderSurfaceGpuPlan::reset() {
    m_bind_groups.clear();
    m_states.clear();
    m_passes.clear();
    m_uniform_buffer = {};
    m_sampler = {};
    m_layout = {};
    m_final_pipeline = {};
    m_device = nullptr;
    m_raw_device = {};
    m_manifest = nullptr;
    m_ready = false;
    m_final_w = m_final_h = 0;
    m_need_clear = true;
}

uint32_t ShaderSurfaceGpuPlan::state_width(int index) const {
    if (index < 0 || size_t(index) >= m_states.size()) return 0;
    return m_states[size_t(index)].width;
}
uint32_t ShaderSurfaceGpuPlan::state_height(int index) const {
    if (index < 0 || size_t(index) >= m_states.size()) return 0;
    return m_states[size_t(index)].height;
}

bool ShaderSurfaceGpuPlan::resize(uint32_t final_w, uint32_t final_h, std::string* error) {
    if (!m_ready) return false;
    final_w = std::max(1u, final_w);
    final_h = std::max(1u, final_h);
    if (final_w == m_final_w && final_h == m_final_h) return true;
    for (StateSlot& slot : m_states) {
        uint32_t w = slot.spec.width ? slot.spec.width
                                     : uint32_t(std::lround(float(final_w) * slot.spec.width_scale));
        uint32_t h = slot.spec.height ? slot.spec.height
                                      : uint32_t(std::lround(float(final_h) * slot.spec.height_scale));
        w = std::clamp(w, 1u, shadersurface::kSurfaceMaxStateDimension);
        h = std::clamp(h, 1u, shadersurface::kSurfaceMaxStateDimension);
        if (slot.texture[0].valid() && slot.width == w && slot.height == h) continue;
        bamboo::gpu::TextureDesc td;
        td.width = w;
        td.height = h;
        td.format = to_gpu_format(slot.spec.format);
        td.usage = TextureUsage::RenderAttachment | TextureUsage::TextureBinding |
                   TextureUsage::CopySrc | TextureUsage::CopyDst;
        td.label = "bamboo surface state";
        for (int p = 0; p < 2; ++p) {
            slot.texture[p] = m_device->create_texture(td);
            if (!slot.texture[p].valid()) {
                m_error = "shader_surface '" + m_manifest->id + "': state texture creation failed";
                if (error) *error = m_error;
                return false;
            }
            slot.view[p] = m_device->create_view(slot.texture[p]);
            slot.raw_view[p] = gpubridge::view(slot.view[p]);
        }
        slot.width = w;
        slot.height = h;
        slot.current = 0;
        m_need_clear = true;
    }
    m_final_w = final_w;
    m_final_h = final_h;
    m_bind_groups.clear();
    return true;
}

std::pair<uint64_t, wgpu::BindGroup> ShaderSurfaceGpuPlan::make_bind_group(
    uint32_t mask, int pass_index, bool final_pass, uint64_t input_view_id,
    const wgpu::TextureView& input_view) {
    const uint64_t key = (uint64_t(mask) & 0xFFull) |
                         (uint64_t(pass_index + 1) << 8) |
                         (uint64_t(final_pass ? 1 : 0) << 24) |
                         (uint64_t(input_view_id) << 32);
    auto it = m_bind_groups.find(key);
    if (it != m_bind_groups.end()) {
        wgpu::BindGroup copy = it->second;
        return {key, copy};
    }
    const size_t max_entries = 64u + m_states.size() * 8u;
    if (m_bind_groups.size() > max_entries) m_bind_groups.clear();
    const size_t count = 3u + m_states.size();
    wgpu::BindGroupEntry raw_entries[3 + shadersurface::kSurfaceMaxStateTextures]{};
    raw_entries[0].binding = 0;
    raw_entries[0].buffer = gpubridge::buffer(m_uniform_buffer);
    raw_entries[0].offset = 0;
    raw_entries[0].size = shadersurface::kSurfaceUniformBytes;
    raw_entries[1].binding = 1;
    raw_entries[1].textureView = input_view;
    raw_entries[2].binding = 2;
    raw_entries[2].sampler = gpubridge::sampler(m_sampler);
    for (size_t i = 0; i < m_states.size(); ++i) {
        raw_entries[3 + i].binding =
            uint32_t(shadersurface::kSurfaceStateBindingBase + int(i));
        raw_entries[3 + i].textureView = m_states[i].raw_view[m_states[i].current];
    }
    wgpu::BindGroupDescriptor bgd{};
    bgd.label = "bamboo shader surface bg";
    bgd.layout = gpubridge::layout(m_layout);
    bgd.entryCount = uint32_t(count);
    bgd.entries = raw_entries;
    wgpu::BindGroup group = m_raw_device.CreateBindGroup(&bgd);
    if (group) {
        m_bind_groups.emplace(key, group);
        ++m_bind_groups_created;
    }
    return {key, group};
}

bool ShaderSurfaceGpuPlan::begin_clears(wgpu::CommandEncoder& encoder) {
    for (StateSlot& slot : m_states) {
        const wgpu::Color c = slot.spec.init_one
                                  ? wgpu::Color{1.0, 1.0, 1.0, 1.0}
                                  : wgpu::Color{0.0, 0.0, 0.0, 0.0};
        for (int p = 0; p < 2; ++p) {
            wgpu::RenderPassColorAttachment color{};
            color.view = slot.raw_view[p];
            color.loadOp = wgpu::LoadOp::Clear;
            color.storeOp = wgpu::StoreOp::Store;
            color.clearValue = c;
            wgpu::RenderPassDescriptor rp{};
            rp.colorAttachmentCount = 1;
            rp.colorAttachments = &color;
            wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
            pass.End();
        }
        slot.current = 0;
        ++m_state_clears;
    }
    m_bind_groups.clear();
    m_need_clear = false;
    return true;
}

bool ShaderSurfaceGpuPlan::render(
    wgpu::CommandEncoder& encoder, const wgpu::TextureView& final_view,
    const wgpu::TextureView& input_view,
    const std::array<float, shadersurface::kSurfaceUniformFloats>& uniforms,
    bool clear_final, const wgpu::Color& clear_color) {
    if (!m_ready) return false;
    m_device->write_buffer(
        m_uniform_buffer, 0,
        std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(uniforms.data()),
                                 uniforms.size() * sizeof(float)));
    if (m_need_clear) begin_clears(encoder);
    const uint64_t input_view_id = uint64_t(reinterpret_cast<uintptr_t>(input_view.Get()));

    for (size_t pass_index = 0; pass_index < m_passes.size(); ++pass_index) {
        PassGpu& pass = m_passes[pass_index];
        StateSlot& target = m_states[size_t(pass.target_slot)];
        uint32_t mask = 0;
        for (size_t i = 0; i < m_states.size(); ++i) {
            if (m_states[i].current) mask |= (1u << i);
        }
        auto [key, bg] = make_bind_group(mask, int(pass_index), false, input_view_id,
                                         input_view);
        (void)key;
        if (!bg) return false;
        const int write_index = 1 - target.current;
        wgpu::RenderPassColorAttachment color{};
        color.view = target.raw_view[write_index];
        color.loadOp = pass.clear ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load;
        color.storeOp = wgpu::StoreOp::Store;
        color.clearValue = target.spec.init_one
                               ? wgpu::Color{1.0, 1.0, 1.0, 1.0}
                               : wgpu::Color{0.0, 0.0, 0.0, 0.0};
        wgpu::RenderPassDescriptor rp{};
        rp.colorAttachmentCount = 1;
        rp.colorAttachments = &color;
        wgpu::RenderPassEncoder enc = encoder.BeginRenderPass(&rp);
        enc.SetPipeline(gpubridge::pipeline(pass.pipeline));
        enc.SetBindGroup(0, bg, 0, nullptr);
        enc.Draw(3, 1, 0, 0);
        enc.End();
        target.current = write_index;
        ++m_passes_executed;
        ++bench::counters().draw_calls;
    }

    uint32_t mask = 0;
    for (size_t i = 0; i < m_states.size(); ++i) {
        if (m_states[i].current) mask |= (1u << i);
    }
    auto [key, bg] = make_bind_group(mask, int(m_passes.size()), true, input_view_id,
                                     input_view);
    (void)key;
    if (!bg) return false;
    wgpu::RenderPassColorAttachment color{};
    color.view = final_view;
    color.loadOp = clear_final ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load;
    color.storeOp = wgpu::StoreOp::Store;
    color.clearValue = clear_color;
    wgpu::RenderPassDescriptor rp{};
    rp.colorAttachmentCount = 1;
    rp.colorAttachments = &color;
    wgpu::RenderPassEncoder enc = encoder.BeginRenderPass(&rp);
    enc.SetPipeline(gpubridge::pipeline(m_final_pipeline));
    enc.SetBindGroup(0, bg, 0, nullptr);
    enc.Draw(3, 1, 0, 0);
    enc.End();
    ++bench::counters().draw_calls;
    return true;
}

} // namespace bamboo::render
