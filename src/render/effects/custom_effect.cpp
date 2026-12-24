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

// Data-driven post-process chain execution: captures the node's painted
// region, runs the manifest's WGSL passes over ping-pong textures (each pass
// also sees the original input) and composites the result back with the
// node's rounded-corner mask.

#include "../renderer.hpp"
#include "gpu/bridge.hpp"

#include <bamboo/core/bench.hpp>
#include <bamboo/core/log.hpp>
#include <bamboo/effects/PostEffectLibrary.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace bamboo::render {

namespace gpubridge = bamboo::gpu::bridge;

namespace {
using bamboo::effects::kPostMaxPasses;
using bamboo::effects::kPostParamSlots;
using bamboo::effects::kPostResolutionScaleMax;
using bamboo::effects::kPostResolutionScaleMin;

// EffectUniforms: resolution/texel_size/time/scale/pads (8 floats) + params.
constexpr size_t kPostUniformFloats = 8u + size_t(kPostParamSlots) * 4u;
constexpr uint32_t kCompositeParamFloats = 20u;
} // namespace

void Renderer::ensure_post_effect_layout() {
    if (m_post_layout_ready) return;
    if (!m_gpu) return;
    bamboo::gpu::BindGroupLayoutDesc ld;
    ld.label = "bamboo post effect layout";
    ld.entries = {
        {0, bamboo::gpu::ShaderStage::Vertex | bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::UniformBuffer,
         uint32_t(kPostUniformFloats * sizeof(float)), false, true},
        {1, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Texture, 0, false, true},
        {2, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Sampler, 0, false, true},
        {3, bamboo::gpu::ShaderStage::Fragment,
         bamboo::gpu::BindGroupLayoutEntry::Kind::Texture, 0, false, true},
    };
    m_post_layout = m_gpu->create_bind_group_layout(ld);
    m_post_layout_ready = m_post_layout.valid();
}

void Renderer::execute_custom_post_op(const BlurOp& op, wgpu::CommandEncoder& encoder,
                                      const wgpu::BindGroup& globals_bg, float scale) {
    ensure_effect_pipelines();
    ensure_post_effect_layout();
    if (!m_gpu || !m_gpu_pipelines || !m_post_layout_ready) return;
    const std::string effect_id(op.post_effect_id);
    if (effect_id.empty()) return;

    effects::PostEffectLibrary& lib = effects::library();
    if (lib.size() == 0) lib.load();
    const effects::PostEffectManifest* manifest = lib.find(effect_id);
    if (!manifest) {
        static std::string last_missing;
        if (last_missing != effect_id) {
            last_missing = effect_id;
            BAMBOO_ERROR("post effect '%s' not found", effect_id.c_str());
        }
        return;
    }

    const std::string cache_key = effect_id + ":" + std::to_string(manifest->asset_hash);
    auto it = m_post_gpus.find(cache_key);
    if (it == m_post_gpus.end()) {
        PostEffectGpu gpu_effect;
        for (const effects::PostEffectPass& pass : manifest->passes) {
            bamboo::gpu::ShaderDesc sd;
            sd.label = "post:" + effect_id;
            sd.wgsl = pass.wgsl;
            bamboo::gpu::ShaderModule module = m_gpu->compile_shader(sd);
            if (!module.valid()) {
                gpu_effect.failed = true;
                BAMBOO_ERROR("post effect '%s' WGSL error: %s", effect_id.c_str(),
                             module.diagnostics().c_str());
                break;
            }
            bamboo::gpu::PipelineDesc pd;
            pd.label = "post:" + effect_id;
            pd.shader = module;
            pd.vertex_entry = pass.vertex_entry;
            pd.fragment_entry = pass.fragment_entry;
            pd.layouts = {m_post_layout};
            pd.color_format = m_gpu->surface_format();
            pd.blend = bamboo::gpu::BlendMode::None;
            pd.topology = bamboo::gpu::Topology::TriangleList;
            bamboo::gpu::Pipeline pipeline = m_gpu_pipelines->get_or_create(pd);
            if (!pipeline.valid()) {
                gpu_effect.failed = true;
                BAMBOO_ERROR("post effect '%s' pipeline error: %s", effect_id.c_str(),
                             pipeline.diagnostics().c_str());
                break;
            }
            gpu_effect.pipelines.push_back(pipeline);
            gpu_effect.vertex_entries.push_back(pass.vertex_entry);
            gpu_effect.fragment_entries.push_back(pass.fragment_entry);
        }
        it = m_post_gpus.emplace(cache_key, std::move(gpu_effect)).first;
    }
    if (it->second.failed || it->second.pipelines.empty()) return;

    const int view_w = int(m_target_w);
    const int view_h = int(m_target_h);
    int x0 = int(std::floor(op.rect[0] * scale));
    int y0 = int(std::floor(op.rect[1] * scale));
    int x1 = int(std::ceil((op.rect[0] + op.rect[2]) * scale));
    int y1 = int(std::ceil((op.rect[1] + op.rect[3]) * scale));
    x0 = std::clamp(x0, 0, view_w);
    x1 = std::clamp(x1, 0, view_w);
    y0 = std::clamp(y0, 0, view_h);
    y1 = std::clamp(y1, 0, view_h);
    if (x1 <= x0 || y1 <= y0) return;
    const uint32_t region_w = uint32_t(x1 - x0);
    const uint32_t region_h = uint32_t(y1 - y0);
    if (!m_capture_source) return;

    const float res_scale = std::clamp(manifest->resolution_scale,
                                       kPostResolutionScaleMin, kPostResolutionScaleMax);
    const uint32_t scratch_w =
        std::max(1u, uint32_t(std::lround(float(region_w) * res_scale)));
    const uint32_t scratch_h =
        std::max(1u, uint32_t(std::lround(float(region_h) * res_scale)));

    auto make_texture = [&](uint32_t w, uint32_t h) {
        wgpu::TextureDescriptor td{};
        td.label = "bamboo post scratch";
        td.usage = wgpu::TextureUsage::RenderAttachment |
                   wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopySrc |
                   wgpu::TextureUsage::CopyDst;
        td.dimension = wgpu::TextureDimension::e2D;
        td.size = {w, h, 1};
        td.format = m_format;
        td.mipLevelCount = 1;
        td.sampleCount = 1;
        return m_device.CreateTexture(&td);
    };
    if (!m_post_source || m_post_source_w != region_w || m_post_source_h != region_h) {
        m_post_source = make_texture(region_w, region_h);
        m_post_source_view = m_post_source ? m_post_source.CreateView() : wgpu::TextureView{};
        m_post_source_w = region_w;
        m_post_source_h = region_h;
    }
    if (!m_post_a || m_post_scratch_w != scratch_w || m_post_scratch_h != scratch_h) {
        m_post_a = make_texture(scratch_w, scratch_h);
        m_post_b = make_texture(scratch_w, scratch_h);
        m_post_a_view = m_post_a ? m_post_a.CreateView() : wgpu::TextureView{};
        m_post_b_view = m_post_b ? m_post_b.CreateView() : wgpu::TextureView{};
        m_post_scratch_w = scratch_w;
        m_post_scratch_h = scratch_h;
    }
    if (!m_post_source_view || !m_post_a_view || !m_post_b_view) return;

    // Copy the node's painted region into the chain input texture.
    {
        wgpu::TexelCopyTextureInfo src{};
        src.texture = m_capture_source;
        src.origin = {uint32_t(x0), uint32_t(y0), 0};
        src.aspect = wgpu::TextureAspect::All;
        wgpu::TexelCopyTextureInfo dst{};
        dst.texture = m_post_source;
        dst.origin = {0, 0, 0};
        dst.aspect = wgpu::TextureAspect::All;
        wgpu::Extent3D ext{region_w, region_h, 1};
        encoder.CopyTextureToTexture(&src, &dst, &ext);
    }

    wgpu::TextureView previous_view = m_post_source_view;
    const size_t pass_count = it->second.pipelines.size();
    if (pass_count > size_t(kPostMaxPasses)) return;
    for (size_t i = 0; i < pass_count; ++i) {
        const bool even = (i % 2) == 0;
        const wgpu::TextureView dst_view = even ? m_post_a_view : m_post_b_view;
        const uint32_t slot = effect_param_slot();
        static_assert(kPostParamSlots == 8, "EffectUniforms.params layout");
        std::array<float, kPostUniformFloats> values{};
        values[0] = float(scratch_w);
        values[1] = float(scratch_h);
        values[2] = 1.0f / float(std::max(1u, scratch_w));
        values[3] = 1.0f / float(std::max(1u, scratch_h));
        values[4] = float(op.custom_time);
        values[5] = res_scale;
        for (int s = 0; s < kPostParamSlots; ++s) {
            for (int c = 0; c < 4; ++c) values[8 + s * 4 + c] = op.post_params[s * 4 + c];
        }
        m_queue.WriteBuffer(m_effect_params, slot, values.data(), sizeof(values));

        wgpu::BindGroupEntry entries[4]{};
        entries[0].binding = 0;
        entries[0].buffer = m_effect_params;
        entries[0].offset = slot;
        entries[0].size = uint64_t(kPostUniformFloats * sizeof(float));
        entries[1].binding = 1;
        entries[1].textureView = previous_view;
        entries[2].binding = 2;
        entries[2].sampler = m_effect_sampler;
        entries[3].binding = 3;
        entries[3].textureView = m_post_source_view;
        wgpu::BindGroupDescriptor bgd{};
        bgd.label = "bamboo post pass bg";
        bgd.layout = gpubridge::layout(m_post_layout);
        bgd.entryCount = 4;
        bgd.entries = entries;
        const wgpu::BindGroup bg = m_device.CreateBindGroup(&bgd);

        wgpu::RenderPassColorAttachment color{};
        color.view = dst_view;
        color.loadOp = m_allow_undefined_load ? wgpu::LoadOp::Undefined : wgpu::LoadOp::Load;
        color.storeOp = wgpu::StoreOp::Store;
        color.clearValue = {0.0f, 0.0f, 0.0f, 0.0f};
        wgpu::RenderPassDescriptor rp{};
        rp.colorAttachmentCount = 1;
        rp.colorAttachments = &color;
        wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
        pass.SetPipeline(gpubridge::pipeline(it->second.pipelines[i]));
        pass.SetBindGroup(0, bg);
        pass.Draw(3);
        pass.End();
        ++bench::counters().blur_passes;
        previous_view = dst_view;
    }

    // Composite the final pass over the node's region with rounded corners.
    if (!m_composite_pipeline || !m_effect_target) return;
    const uint32_t comp_slot = effect_param_slot();
    const std::array<float, kCompositeParamFloats> comp_values = {
        float(x0) / scale,
        float(y0) / scale,
        float(region_w) / scale,
        float(region_h) / scale,
        0.0f,
        1.0f,
        0.0f,
        1.0f,
        0.0f,
        0.0f,
        1.0f,
        1.0f,
        op.radius[0], op.radius[1], op.radius[2], op.radius[3],
        op.node[0], op.node[1], op.node[2], op.node[3],
    };
    m_queue.WriteBuffer(m_effect_params, comp_slot, comp_values.data(), sizeof(comp_values));
    wgpu::BindGroupEntry comp_entries[3]{};
    comp_entries[0].binding = 0;
    comp_entries[0].buffer = m_effect_params;
    comp_entries[0].offset = comp_slot;
    comp_entries[0].size = uint64_t(kCompositeParamFloats * sizeof(float));
    comp_entries[1].binding = 1;
    comp_entries[1].textureView = previous_view;
    comp_entries[2].binding = 2;
    comp_entries[2].sampler = m_effect_sampler;
    wgpu::BindGroupDescriptor comp_desc{};
    comp_desc.label = "bamboo post composite bg";
    comp_desc.layout = m_composite_layout;
    comp_desc.entryCount = 3;
    comp_desc.entries = comp_entries;
    const wgpu::BindGroup comp_bg = m_device.CreateBindGroup(&comp_desc);
    wgpu::RenderPassColorAttachment color{};
    color.view = m_effect_target;
    color.loadOp = wgpu::LoadOp::Load;
    color.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor rp{};
    rp.colorAttachmentCount = 1;
    rp.colorAttachments = &color;
    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
    pass.SetPipeline(m_composite_pipeline);
    pass.SetBindGroup(0, globals_bg);
    pass.SetBindGroup(1, comp_bg);
    pass.Draw(6);
    pass.End();
}

} // namespace bamboo::render
