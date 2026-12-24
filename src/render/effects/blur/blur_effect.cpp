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

#include "../../renderer.hpp"

#include "bamboo_shaders.hpp"

#include <bamboo/core/bench.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace bamboo::render {

void Renderer::init_blur_pipelines(const wgpu::Device& device,
                                   wgpu::TextureFormat format) {
    // ── effects: backdrop blur, masked composite, blit ─────────────────────
    m_effects_shader = make_wgsl(device, kEffectsWGSL, "bamboo effects");

    wgpu::BindGroupLayoutEntry blur_entries[3]{};
    blur_entries[0].binding = 0;
    blur_entries[0].visibility = wgpu::ShaderStage::Fragment;
    blur_entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    blur_entries[0].buffer.minBindingSize = 16;
    blur_entries[1].binding = 1;
    blur_entries[1].visibility = wgpu::ShaderStage::Fragment;
    blur_entries[1].texture.sampleType = wgpu::TextureSampleType::Float;
    blur_entries[1].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    blur_entries[2].binding = 2;
    blur_entries[2].visibility = wgpu::ShaderStage::Fragment;
    blur_entries[2].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor blur_layout_desc{};
    blur_layout_desc.entryCount = 3;
    blur_layout_desc.entries = blur_entries;
    m_blur_layout = device.CreateBindGroupLayout(&blur_layout_desc);

    wgpu::BindGroupLayoutEntry composite_entries[3]{};
    composite_entries[0].binding = 0;
    composite_entries[0].visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
    composite_entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    composite_entries[0].buffer.minBindingSize = 80;
    composite_entries[1].binding = 1;
    composite_entries[1].visibility = wgpu::ShaderStage::Fragment;
    composite_entries[1].texture.sampleType = wgpu::TextureSampleType::Float;
    composite_entries[1].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    composite_entries[2].binding = 2;
    composite_entries[2].visibility = wgpu::ShaderStage::Fragment;
    composite_entries[2].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor composite_layout_desc{};
    composite_layout_desc.entryCount = 3;
    composite_layout_desc.entries = composite_entries;
    m_composite_layout = device.CreateBindGroupLayout(&composite_layout_desc);

    wgpu::PipelineLayoutDescriptor blur_pl{};
    blur_pl.bindGroupLayoutCount = 1;
    blur_pl.bindGroupLayouts = &m_blur_layout;
    m_blur_pipeline_layout = device.CreatePipelineLayout(&blur_pl);

    wgpu::BindGroupLayout composite_groups[2] = {m_tri_layout, m_composite_layout};
    wgpu::PipelineLayoutDescriptor composite_pl{};
    composite_pl.bindGroupLayoutCount = 2;
    composite_pl.bindGroupLayouts = composite_groups;
    m_composite_pipeline_layout = device.CreatePipelineLayout(&composite_pl);

    auto make_effect_pipeline = [&](const char* vs, const char* fs, wgpu::PipelineLayout layout,
                                    bool blended, const char* label, wgpu::ShaderModule module) {
        wgpu::BlendState blend{};
        blend.color.operation = wgpu::BlendOperation::Add;
        blend.color.srcFactor = wgpu::BlendFactor::One;
        blend.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        blend.alpha.operation = wgpu::BlendOperation::Add;
        blend.alpha.srcFactor = wgpu::BlendFactor::One;
        blend.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        wgpu::ColorTargetState target{};
        target.format = format;
        target.blend = blended ? &blend : nullptr;
        target.writeMask = wgpu::ColorWriteMask::All;
        wgpu::FragmentState fragment{};
        fragment.module = module;
        fragment.entryPoint = fs;
        fragment.targetCount = 1;
        fragment.targets = &target;
        wgpu::RenderPipelineDescriptor desc{};
        desc.label = label;
        desc.layout = layout;
        desc.vertex.module = module;
        desc.vertex.entryPoint = vs;
        desc.vertex.bufferCount = 0;
        desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
        desc.multisample.count = 1;
        desc.fragment = &fragment;
        return device.CreateRenderPipeline(&desc);
    };
    m_blur_pipeline = make_effect_pipeline("vs_blur", "fs_blur", m_blur_pipeline_layout,
                                           false, "bamboo blur pipeline", m_effects_shader);
    m_composite_pipeline = make_effect_pipeline("vs_main", "fs_main",
                                                m_composite_pipeline_layout, true,
                                                "bamboo composite pipeline", m_effects_shader);
    m_blit_pipeline = make_effect_pipeline("vs_main", "fs_main",
                                           m_composite_pipeline_layout, false,
                                           "bamboo blit pipeline", m_effects_shader);

    // Vibrancy/material: the blur composite plus a colour grade and tint.
    // Reuses vs_main and the backdrop texture; the extra binding carries the
    // material parameters, so the shared composite layout stays untouched.
    m_vibrancy_shader = make_wgsl(device, kVibrancyWGSL, "bamboo vibrancy");
    {
        wgpu::BindGroupLayoutEntry entries[4]{};
        entries[0].binding = 0;
        entries[0].visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
        entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
        entries[0].buffer.minBindingSize = 80;
        entries[1].binding = 1;
        entries[1].visibility = wgpu::ShaderStage::Fragment;
        entries[1].texture.sampleType = wgpu::TextureSampleType::Float;
        entries[1].texture.viewDimension = wgpu::TextureViewDimension::e2D;
        entries[2].binding = 2;
        entries[2].visibility = wgpu::ShaderStage::Fragment;
        entries[2].sampler.type = wgpu::SamplerBindingType::Filtering;
        entries[3].binding = 3;
        entries[3].visibility = wgpu::ShaderStage::Fragment;
        entries[3].buffer.type = wgpu::BufferBindingType::Uniform;
        entries[3].buffer.minBindingSize = 32;
        wgpu::BindGroupLayoutDescriptor layout_desc{};
        layout_desc.entryCount = 4;
        layout_desc.entries = entries;
        m_vibrancy_layout = device.CreateBindGroupLayout(&layout_desc);
        wgpu::BindGroupLayout groups[2] = {m_tri_layout, m_vibrancy_layout};
        wgpu::PipelineLayoutDescriptor pipeline_layout_desc{};
        pipeline_layout_desc.bindGroupLayoutCount = 2;
        pipeline_layout_desc.bindGroupLayouts = groups;
        m_vibrancy_pipeline_layout = device.CreatePipelineLayout(&pipeline_layout_desc);

        wgpu::BlendState blend{};
        blend.color.operation = wgpu::BlendOperation::Add;
        blend.color.srcFactor = wgpu::BlendFactor::One;
        blend.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        blend.alpha.operation = wgpu::BlendOperation::Add;
        blend.alpha.srcFactor = wgpu::BlendFactor::One;
        blend.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        wgpu::ColorTargetState target{};
        target.format = format;
        target.blend = &blend;
        target.writeMask = wgpu::ColorWriteMask::All;
        wgpu::FragmentState fragment{};
        fragment.module = m_vibrancy_shader;
        fragment.entryPoint = "fs_vibrancy";
        fragment.targetCount = 1;
        fragment.targets = &target;
        wgpu::RenderPipelineDescriptor desc{};
        desc.label = "bamboo vibrancy pipeline";
        desc.layout = m_vibrancy_pipeline_layout;
        desc.vertex.module = m_effects_shader;
        desc.vertex.entryPoint = "vs_main";
        desc.vertex.bufferCount = 0;
        desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
        desc.multisample.count = 1;
        desc.fragment = &fragment;
        m_vibrancy_pipeline = device.CreateRenderPipeline(&desc);
    }

    // Grain shares the composite vertex and bind groups; only the fragment
    // stage differs. It is blended (premultiplied) because it writes the
    // node's own pixels back with the rounded-corner alpha.
    m_grain_shader = make_wgsl(device, kGrainWGSL, "bamboo grain");
    {
        wgpu::BlendState blend{};
        blend.color.operation = wgpu::BlendOperation::Add;
        blend.color.srcFactor = wgpu::BlendFactor::One;
        blend.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        blend.alpha.operation = wgpu::BlendOperation::Add;
        blend.alpha.srcFactor = wgpu::BlendFactor::One;
        blend.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        wgpu::ColorTargetState target{};
        target.format = format;
        target.blend = &blend;
        target.writeMask = wgpu::ColorWriteMask::All;
        wgpu::FragmentState fragment{};
        fragment.module = m_grain_shader;
        fragment.entryPoint = "fs_grain";
        fragment.targetCount = 1;
        fragment.targets = &target;
        wgpu::RenderPipelineDescriptor desc{};
        desc.label = "bamboo grain pipeline";
        desc.layout = m_composite_pipeline_layout;
        desc.vertex.module = m_effects_shader;
        desc.vertex.entryPoint = "vs_main";
        desc.vertex.bufferCount = 0;
        desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
        desc.multisample.count = 1;
        desc.fragment = &fragment;
        m_grain_pipeline = device.CreateRenderPipeline(&desc);
    }

    // Border beam: its own vertex/fragment (no texture), a 112-byte uniform
    // and the same premultiplied blend. Post-content, capture-free.
    m_beam_shader = make_wgsl(device, kBorderBeamWGSL, "bamboo border beam");
    {
        wgpu::BindGroupLayoutEntry entry{};
        entry.binding = 0;
        entry.visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
        entry.buffer.type = wgpu::BufferBindingType::Uniform;
        entry.buffer.minBindingSize = 112;
        wgpu::BindGroupLayoutDescriptor layout_desc{};
        layout_desc.entryCount = 1;
        layout_desc.entries = &entry;
        m_beam_layout = device.CreateBindGroupLayout(&layout_desc);
        wgpu::BindGroupLayout groups[2] = {m_tri_layout, m_beam_layout};
        wgpu::PipelineLayoutDescriptor pipeline_layout_desc{};
        pipeline_layout_desc.bindGroupLayoutCount = 2;
        pipeline_layout_desc.bindGroupLayouts = groups;
        m_beam_pipeline_layout = device.CreatePipelineLayout(&pipeline_layout_desc);

        wgpu::BlendState blend{};
        blend.color.operation = wgpu::BlendOperation::Add;
        blend.color.srcFactor = wgpu::BlendFactor::One;
        blend.color.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        blend.alpha.operation = wgpu::BlendOperation::Add;
        blend.alpha.srcFactor = wgpu::BlendFactor::One;
        blend.alpha.dstFactor = wgpu::BlendFactor::OneMinusSrcAlpha;
        wgpu::ColorTargetState target{};
        target.format = format;
        target.blend = &blend;
        target.writeMask = wgpu::ColorWriteMask::All;
        wgpu::FragmentState fragment{};
        fragment.module = m_beam_shader;
        fragment.entryPoint = "fs_beam";
        fragment.targetCount = 1;
        fragment.targets = &target;
        wgpu::RenderPipelineDescriptor desc{};
        desc.label = "bamboo border beam pipeline";
        desc.layout = m_beam_pipeline_layout;
        desc.vertex.module = m_beam_shader;
        desc.vertex.entryPoint = "vs_beam";
        desc.vertex.bufferCount = 0;
        desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
        desc.multisample.count = 1;
        desc.fragment = &fragment;
        m_beam_pipeline = device.CreateRenderPipeline(&desc);
    }

    // Dual-filter pyramid pipelines (own module: its bindings differ).
    m_pyr_shader = make_wgsl(device, kPyramidWGSL, "bamboo blur pyramid");
    wgpu::BindGroupLayoutEntry pyr_entries[4]{};
    pyr_entries[0].binding = 0;
    pyr_entries[0].visibility = wgpu::ShaderStage::Fragment;
    pyr_entries[0].texture.sampleType = wgpu::TextureSampleType::Float;
    pyr_entries[0].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    pyr_entries[1].binding = 1;
    pyr_entries[1].visibility = wgpu::ShaderStage::Fragment;
    pyr_entries[1].texture.sampleType = wgpu::TextureSampleType::Float;
    pyr_entries[1].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    pyr_entries[2].binding = 2;
    pyr_entries[2].visibility = wgpu::ShaderStage::Fragment;
    pyr_entries[2].sampler.type = wgpu::SamplerBindingType::Filtering;
    pyr_entries[3].binding = 3;
    pyr_entries[3].visibility = wgpu::ShaderStage::Fragment;
    pyr_entries[3].buffer.type = wgpu::BufferBindingType::Uniform;
    pyr_entries[3].buffer.minBindingSize = 32;
    wgpu::BindGroupLayoutDescriptor pyr_layout_desc{};
    pyr_layout_desc.entryCount = 4;
    pyr_layout_desc.entries = pyr_entries;
    m_pyr_layout = device.CreateBindGroupLayout(&pyr_layout_desc);
    wgpu::PipelineLayoutDescriptor pyr_pl{};
    pyr_pl.bindGroupLayoutCount = 1;
    pyr_pl.bindGroupLayouts = &m_pyr_layout;
    m_pyr_pipeline_layout = device.CreatePipelineLayout(&pyr_pl);
    m_pyr_down_pipeline = make_effect_pipeline("vs", "fs_down", m_pyr_pipeline_layout, false,
                                               "bamboo pyramid down", m_pyr_shader);
    m_pyr_up_pipeline = make_effect_pipeline("vs", "fs_up", m_pyr_pipeline_layout, false,
                                             "bamboo pyramid up", m_pyr_shader);


    // Experimental: Skia's CPU-style running-sum box blur, in compute.
    if (std::getenv("BAMBOO_BLUR_BOX_GPU")) {
        m_box_shader = make_wgsl(device, kBoxBlurWGSL, "bamboo box blur");
        wgpu::BindGroupLayoutEntry box_entries[3]{};
        box_entries[0].binding = 0;
        box_entries[0].visibility = wgpu::ShaderStage::Compute;
        box_entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
        box_entries[0].buffer.minBindingSize = 16;
        box_entries[1].binding = 1;
        box_entries[1].visibility = wgpu::ShaderStage::Compute;
        box_entries[1].texture.sampleType = wgpu::TextureSampleType::Float;
        box_entries[1].texture.viewDimension = wgpu::TextureViewDimension::e2D;
        box_entries[2].binding = 2;
        box_entries[2].visibility = wgpu::ShaderStage::Compute;
        box_entries[2].storageTexture.access = wgpu::StorageTextureAccess::WriteOnly;
        box_entries[2].storageTexture.format = wgpu::TextureFormat::RGBA8Unorm;
        box_entries[2].storageTexture.viewDimension = wgpu::TextureViewDimension::e2D;
        wgpu::BindGroupLayoutDescriptor box_layout_desc{};
        box_layout_desc.entryCount = 3;
        box_layout_desc.entries = box_entries;
        m_box_layout = device.CreateBindGroupLayout(&box_layout_desc);

        wgpu::PipelineLayoutDescriptor box_pl{};
        box_pl.bindGroupLayoutCount = 1;
        box_pl.bindGroupLayouts = &m_box_layout;
        m_box_pipeline_layout = device.CreatePipelineLayout(&box_pl);

        wgpu::ComputePipelineDescriptor box_desc{};
        box_desc.layout = m_box_pipeline_layout;
        box_desc.compute.module = m_box_shader;
        box_desc.compute.entryPoint = "cs_h";
        m_box_h_pipeline = device.CreateComputePipeline(&box_desc);
        box_desc.compute.entryPoint = "cs_v";
        m_box_v_pipeline = device.CreateComputePipeline(&box_desc);
    }

    wgpu::SamplerDescriptor effect_sampler_desc{};
    effect_sampler_desc.label = "bamboo effect sampler";
    effect_sampler_desc.addressModeU = wgpu::AddressMode::ClampToEdge;
    effect_sampler_desc.addressModeV = wgpu::AddressMode::ClampToEdge;
    effect_sampler_desc.addressModeW = wgpu::AddressMode::ClampToEdge;
    effect_sampler_desc.magFilter = wgpu::FilterMode::Linear;
    effect_sampler_desc.minFilter = wgpu::FilterMode::Linear;
    effect_sampler_desc.mipmapFilter = wgpu::MipmapFilterMode::Nearest;
    m_effect_sampler = device.CreateSampler(&effect_sampler_desc);

    wgpu::BufferDescriptor effect_params_desc{};
    effect_params_desc.label = "bamboo effect params";
    effect_params_desc.size = 64 * 1024;
    effect_params_desc.usage = buffer_usage(wgpu::BufferUsage::Uniform, wgpu::BufferUsage::CopyDst);
    m_effect_params = device.CreateBuffer(&effect_params_desc);
    m_effect_params_capacity = effect_params_desc.size;
}

void Renderer::ensure_effect_pipelines() {
    if (m_effect_pipelines_ready) return;
    m_effect_pipelines_ready = true;
    init_blur_pipelines(m_device, m_format);
    init_filter_pipelines(m_device, m_format);
}

void Renderer::ensure_pyr_levels(BlurTarget& target, uint32_t sw, uint32_t sh) {
    if (target.pyr_w == sw && target.pyr_h == sh) return;
    target.pyr_w = sw;
    target.pyr_h = sh;
    uint32_t w = sw, h = sh;
    for (int i = 0; i < 6; ++i) {
        w = (w + 1) / 2;
        h = (h + 1) / 2;
        auto make_level = [&](BlurTarget::PyrLevel& lvl) {
            wgpu::TextureDescriptor desc{};
            desc.label = "bamboo blur pyramid";
            desc.usage = wgpu::TextureUsage::RenderAttachment |
                         wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopySrc;
            desc.dimension = wgpu::TextureDimension::e2D;
            desc.size = {std::max(1u, w), std::max(1u, h), 1};
            desc.format = m_format;
            desc.mipLevelCount = 1;
            desc.sampleCount = 1;
            lvl.tex = m_device.CreateTexture(&desc);
            lvl.view = lvl.tex.CreateView();
            lvl.w = w;
            lvl.h = h;
        };
        make_level(target.pyr_down[i]);
        make_level(target.pyr_up[i]);
    }
}

void Renderer::pyr_pass(wgpu::CommandEncoder& encoder, const wgpu::RenderPipeline& pipe,
                        const wgpu::TextureView& src_v, const wgpu::TextureView& fine_v,
                        const wgpu::TextureView& dst_v, float weight, float off_u, float off_v,
                        float scale_u, float scale_v, float texel_u, float texel_v) {
        bench::counters().blur_passes += 1;
        const uint32_t slot = effect_param_slot();
        // WGSL uniform layout: w, pad, off(2), scale(2), texel(2).
        const float values[8] = {weight, 0.0f, off_u, off_v, scale_u, scale_v, texel_u,
                                 texel_v};
        m_queue.WriteBuffer(m_effect_params, slot, values, sizeof(values));
        wgpu::BindGroupEntry entries[4]{};
        entries[0].binding = 0;
        entries[0].textureView = src_v;
        entries[1].binding = 1;
        entries[1].textureView = fine_v;
        entries[2].binding = 2;
        entries[2].sampler = m_effect_sampler;
        entries[3].binding = 3;
        entries[3].buffer = m_effect_params;
        entries[3].offset = slot;
        entries[3].size = 32;
        wgpu::BindGroupDescriptor bg_desc{};
        bg_desc.layout = m_pyr_layout;
        bg_desc.entryCount = 4;
        bg_desc.entries = entries;
        const wgpu::BindGroup bg = m_device.CreateBindGroup(&bg_desc);
        wgpu::RenderPassColorAttachment color{};
        color.view = dst_v;
        color.loadOp = m_allow_undefined_load ? wgpu::LoadOp::Undefined
                                              : wgpu::LoadOp::Load;
        color.storeOp = wgpu::StoreOp::Store;
        wgpu::RenderPassDescriptor desc{};
        desc.colorAttachmentCount = 1;
        desc.colorAttachments = &color;
        wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);
        pass.SetPipeline(pipe);
        pass.SetBindGroup(0, bg);
        pass.Draw(6);
        pass.End();
}

void Renderer::execute_blur_op(const BlurOp& op, wgpu::CommandEncoder& encoder,
                                 const wgpu::BindGroup& globals_bg, float scale) {
    const float sigma = op.sigma * scale;
    if (sigma < 0.05f) return;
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

    // Padded source so the kernel sees real neighbours instead of edges.
    const int pad = int(std::ceil(sigma * 3.0f)) + 1;
    const int sx0 = std::max(0, x0 - pad);
    const int sy0 = std::max(0, y0 - pad);
    const int sx1 = std::min(view_w, x1 + pad);
    const int sy1 = std::min(view_h, y1 + pad);
    const uint32_t sw = uint32_t(std::max(1, sx1 - sx0));
    const uint32_t sh = uint32_t(std::max(1, sy1 - sy0));

    // Chromium's backdrop_filter_quality: the filter runs at a fraction
    // of the backdrop resolution and the composite upscales the result.
    // A blur already destroys high frequencies, so this is invisible and
    // cuts the filtered pixel count by down^2.
    int down = 1;
    const bool forced_down = std::getenv("BAMBOO_BLUR_DOWN") != nullptr;
    if (const char* forced = std::getenv("BAMBOO_BLUR_DOWN")) {
        down = std::max(1, std::atoi(forced));
    } else if (sigma >= 8.0f) {
        down = 4;
    } else if (sigma >= 2.0f) {
        down = 2;
    }
    // Dual-filter pyramid path: level from sigma (log2(sigma/2)) with a
    // fractional crossfade at the coarsest up step. Sigma under 1px keeps the
    // exact separable kernel; an explicit BAMBOO_BLUR_DOWN still forces the
    // old tiers for A/B measurement.
    const bool box_gpu_early =
        std::getenv("BAMBOO_BLUR_BOX_GPU") != nullptr && bool(m_box_h_pipeline);
    int pyr_levels = 0;
    for (uint32_t w = sw, h = sh; pyr_levels < 6 && (w > 1 || h > 1);) {
        w = (w + 1) / 2;
        h = (h + 1) / 2;
        ++pyr_levels;
    }
    const float pyr_level_f = std::log2(std::max(sigma * 0.5f, 1.0f));
    const int pyr_n =
        std::clamp(int(std::ceil(pyr_level_f)), 1, std::max(1, pyr_levels - 1));
    const float pyr_frac = std::clamp(pyr_level_f - float(pyr_n - 1), 0.0f, 1.0f);
    const bool use_pyr = !forced_down && !box_gpu_early && sigma >= 1.0f &&
                         pyr_levels >= 2 && bool(m_pyr_down_pipeline);
    uint32_t blur_w = std::max(1u, (sw + uint32_t(down) - 1) / uint32_t(down));
    uint32_t blur_h = std::max(1u, (sh + uint32_t(down) - 1) / uint32_t(down));
    if (use_pyr) {
        blur_w = (sw + 1) / 2;
        blur_h = (sh + 1) / 2;
    }
    BlurTarget& scratch = acquire_blur_target(sw, sh, uint32_t(down));
    const auto blur_begin = std::chrono::steady_clock::now();

    // Cache key: when the snapshot is current, fingerprint only the nodes
    // painted before this barrier whose visual bounds intersect the captured
    // backdrop region. A grain/beam/GIF animation elsewhere in the window no
    // longer invalidates every blur in the frame. Fall back to the whole-frame
    // key when partial tracking is disabled.
    uint64_t backdrop_key = m_frame_key;
    if (m_snapshot_active && op.node_id < m_current_entry_by_node.size()) {
        const PrevEntry* owner = m_current_entry_by_node[op.node_id];
        if (owner) {
            const float pad_l = sigma / std::max(scale, 1e-6f) + 2.0f;
            const Rect capture{op.rect[0] - pad_l, op.rect[1] - pad_l,
                               op.rect[2] + pad_l * 2.0f, op.rect[3] + pad_l * 2.0f};
            auto intersects = [](const Rect& a, const Rect& b) {
                return a.w > 0.0f && a.h > 0.0f && b.w > 0.0f && b.h > 0.0f &&
                       a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h &&
                       a.y + a.h > b.y;
            };
            uint64_t k = 0x243f6a8885a308d3ull;
            auto kmix = [&k](uint64_t v) {
                k ^= v + 0x9e3779b97f4a7c15ull + (k << 6) + (k >> 2);
            };
            auto kf = [&kmix](float f) {
                uint32_t u;
                std::memcpy(&u, &f, sizeof(u));
                kmix(u);
            };
            for (const PrevEntry* e : m_current_entries_dfs) {
                if (e->dfs_index >= owner->dfs_index) break;
                if (!intersects(e->sub_rect, capture)) continue;
                kmix(e->dfs_index);
                kmix(e->hash);
                kf(e->sub_rect.x);
                kf(e->sub_rect.y);
                kf(e->sub_rect.w);
                kf(e->sub_rect.h);
            }
            backdrop_key = k;
        }
    }

    // Cache key: the backdrop fingerprint plus this barrier's parameters and
    // the key of the barrier before it (each layer blurs the composite of
    // the previous ones).
    const uint32_t op_index = m_blur_op_index++;
    if (op_index >= m_blur_cache.size()) m_blur_cache.resize(op_index + 1);
    BlurCacheSlot& cache = m_blur_cache[op_index];
    uint64_t key = backdrop_key;
    {
        auto fold = [&key](const void* data, size_t bytes) {
            const uint8_t* p = static_cast<const uint8_t*>(data);
            for (size_t i = 0; i < bytes; ++i) {
                key ^= p[i];
                key *= 0x100000001b3ull;
            }
        };
        fold(op.rect, sizeof(op.rect));
        fold(op.node, sizeof(op.node));
        fold(op.radius, sizeof(op.radius));
        fold(&sigma, sizeof(sigma));
        fold(&op.mask_top, sizeof(op.mask_top));
        fold(&op.mask_bottom, sizeof(op.mask_bottom));
        fold(&blur_w, sizeof(blur_w));
        fold(&blur_h, sizeof(blur_h));
        fold(&op_index, sizeof(op_index));
        if (op_index > 0) fold(&m_blur_cache[op_index - 1].key, sizeof(uint64_t));
    }
    const bool box_gpu = box_gpu_early;
    const bool cache_enabled = !box_gpu && [] {
        const char* value = std::getenv("BAMBOO_BLUR_CACHE");
        return !value || std::atoi(value) != 0;
    }();
    const bool cache_hit = cache_enabled && cache.key == key && cache.w == blur_w &&
                           cache.h == blur_h && bool(cache.view);
    if (!cache_hit && (!cache.texture || cache.w != blur_w || cache.h != blur_h)) {
        wgpu::TextureDescriptor cache_desc{};
        cache_desc.label = "bamboo blur cache";
        cache_desc.usage = wgpu::TextureUsage::TextureBinding |
                           wgpu::TextureUsage::CopyDst |
                           wgpu::TextureUsage::RenderAttachment;
        cache_desc.dimension = wgpu::TextureDimension::e2D;
        cache_desc.size = {blur_w, blur_h, 1};
        cache_desc.format = m_format;
        cache_desc.mipLevelCount = 1;
        cache_desc.sampleCount = 1;
        cache.texture = m_device.CreateTexture(&cache_desc);
        cache.view = cache.texture.CreateView();
        cache.w = blur_w;
        cache.h = blur_h;
    }
    const wgpu::TextureView* pyr_result = nullptr;
    if (!cache_hit) {
    // The pyramid downs read the scene directly (uv-remapped), so only the
    // box/separable paths still need the region copy.
    auto copy_region = [&]() {
        wgpu::TexelCopyTextureInfo copy_src{};
        copy_src.texture = m_capture_source;
        copy_src.origin = {uint32_t(sx0), uint32_t(sy0), 0};
        wgpu::TexelCopyTextureInfo copy_dst{};
        copy_dst.texture = scratch.a;
        copy_dst.origin = {0, 0, 0};
        wgpu::Extent3D extent{sw, sh, 1};
        encoder.CopyTextureToTexture(&copy_src, &copy_dst, &extent);
    };

    if (box_gpu) {
        copy_region();
        // Six dispatchable box passes (3 per axis), ping-ponging between
        // two RGBA storage textures. Radius solves 3 * r^2 / 3 = sigma^2.
        const float box_radius = (std::sqrt(1.0f + 4.0f * sigma * sigma) - 1.0f) * 0.5f;
        struct BoxPass {
            const wgpu::TextureView* source;
            const wgpu::TextureView* dest;
            bool horizontal;
        };
        const BoxPass box_passes[6] = {
            {&scratch.a_view, &scratch.d_storage, true},
            {&scratch.d_view, &scratch.e_storage, true},
            {&scratch.e_view, &scratch.d_storage, true},
            {&scratch.d_view, &scratch.e_storage, false},
            {&scratch.e_view, &scratch.d_storage, false},
            {&scratch.d_view, &scratch.e_storage, false},
        };
        for (const BoxPass& box_pass : box_passes) {
            bench::counters().blur_passes += 1;
            const uint32_t param = effect_param_slot();
            const float values[4] = {box_radius, float(blur_w), float(blur_h), 0.0f};
            m_queue.WriteBuffer(m_effect_params, param, values, sizeof(values));

            wgpu::BindGroupEntry box_bind[3]{};
            box_bind[0].binding = 0;
            box_bind[0].buffer = m_effect_params;
            box_bind[0].offset = param;
            box_bind[0].size = 16;
            box_bind[1].binding = 1;
            box_bind[1].textureView = *box_pass.source;
            box_bind[2].binding = 2;
            box_bind[2].textureView = *box_pass.dest;
            wgpu::BindGroupDescriptor box_bg_desc{};
            box_bg_desc.layout = m_box_layout;
            box_bg_desc.entryCount = 3;
            box_bg_desc.entries = box_bind;
            const wgpu::BindGroup box_bg = m_device.CreateBindGroup(&box_bg_desc);

            wgpu::ComputePassDescriptor compute_desc{};
            wgpu::ComputePassEncoder compute = encoder.BeginComputePass(&compute_desc);
            compute.SetPipeline(box_pass.horizontal ? m_box_h_pipeline
                                                    : m_box_v_pipeline);
            compute.SetBindGroup(0, box_bg);
            if (box_pass.horizontal) {
                compute.DispatchWorkgroups((blur_w + 63u) / 64u, blur_h, 1);
            } else {
                compute.DispatchWorkgroups(blur_w, (blur_h + 63u) / 64u, 1);
            }
            compute.End();
        }
    } else if (use_pyr) {
        // Dual-filter pyramid: Jimenez 13-tap downs to the level matching
        // sigma, then 9-tap tent ups; the coarsest up crossfades with the
        // finer down level by the fractional part so radii never step.
        //
        // The first down samples the capture source directly through its
        // region UVs, skipping the full-resolution copy into scratch.a. The
        // final up writes straight into the persistent cache texture.
        ensure_pyr_levels(scratch, sw, sh);
        const bool direct_first = bool(m_capture_view);
        if (!direct_first) copy_region();
        for (int m = 0; m <= pyr_n; ++m) {
            if (m == 0) {
                if (direct_first) {
                    const float inv_cw = m_capture_w > 0 ? 1.0f / float(m_capture_w) : 0.0f;
                    const float inv_ch = m_capture_h > 0 ? 1.0f / float(m_capture_h) : 0.0f;
                    pyr_pass(encoder, m_pyr_down_pipeline, m_capture_view, scratch.b_view,
                             scratch.pyr_down[0].view, 1.0f,
                             float(sx0) * inv_cw, float(sy0) * inv_ch,
                             float(sw) * inv_cw, float(sh) * inv_ch,
                             1.0f / float(sw), 1.0f / float(sh));
                } else {
                    pyr_pass(encoder, m_pyr_down_pipeline, scratch.a_view, scratch.b_view,
                             scratch.pyr_down[0].view, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
                             1.0f / float(sw), 1.0f / float(sh));
                }
            } else {
                const auto& src_level = scratch.pyr_down[m - 1];
                pyr_pass(encoder, m_pyr_down_pipeline, src_level.view, scratch.b_view,
                         scratch.pyr_down[m].view, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
                         src_level.w > 0 ? 1.0f / float(src_level.w) : 1.0f,
                         src_level.h > 0 ? 1.0f / float(src_level.h) : 1.0f);
            }
        }
        for (int m = pyr_n - 1; m >= 0; --m) {
            const bool coarsest = (m + 1 == pyr_n);
            const auto& src_level = coarsest ? scratch.pyr_down[pyr_n] : scratch.pyr_up[m + 1];
            const wgpu::TextureView& dst_v =
                (m == 0) ? cache.view : scratch.pyr_up[m].view;
            pyr_pass(encoder, m_pyr_up_pipeline, src_level.view, scratch.pyr_down[m].view,
                     dst_v, coarsest ? pyr_frac : 1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
                     src_level.w > 0 ? 1.0f / float(src_level.w) : 1.0f,
                     src_level.h > 0 ? 1.0f / float(src_level.h) : 1.0f);
        }
        pyr_result = &cache.view;
    } else {
        copy_region();
    struct BlurPass {
        const wgpu::TextureView* source;
        const wgpu::TextureView* dest;
        float dx;
        float dy;
        float pass_sigma;
    };
    // The first pass reads the full-resolution copy and writes at the
    // downsampled size (the sampler does the scale); the second pass works
    // entirely at that size, and the composite upscales.
    const BlurPass passes[2] = {
        {&scratch.a_view, &scratch.b_view, 1.0f / float(sw), 0.0f, sigma},
        {&scratch.b_view, &scratch.c_view, 0.0f, 1.0f / float(blur_h),
         sigma / float(down)},
    };
    for (const BlurPass& blur_pass : passes) {
        bench::counters().blur_passes += 1;
        const uint32_t slot = effect_param_slot();
        const float mode = std::getenv("BAMBOO_BLUR_BOX") ? 1.0f : 0.0f;
        const float values[4] = {blur_pass.pass_sigma, blur_pass.dx, blur_pass.dy, mode};
        m_queue.WriteBuffer(m_effect_params, slot, values, sizeof(values));

        wgpu::BindGroupEntry entries[3]{};
        entries[0].binding = 0;
        entries[0].buffer = m_effect_params;
        entries[0].offset = slot;
        entries[0].size = 16;
        entries[1].binding = 1;
        entries[1].textureView = *blur_pass.source;
        entries[2].binding = 2;
        entries[2].sampler = m_effect_sampler;
        wgpu::BindGroupDescriptor bg_desc{};
        bg_desc.layout = m_blur_layout;
        bg_desc.entryCount = 3;
        bg_desc.entries = entries;
        const wgpu::BindGroup bg = m_device.CreateBindGroup(&bg_desc);

        wgpu::RenderPassColorAttachment color{};
        color.view = *blur_pass.dest;
        color.loadOp = wgpu::LoadOp::Clear;
        color.storeOp = wgpu::StoreOp::Store;
        color.clearValue = {0.0f, 0.0f, 0.0f, 0.0f};
        wgpu::RenderPassDescriptor desc{};
        desc.colorAttachmentCount = 1;
        desc.colorAttachments = &color;
        wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);
        pass.SetPipeline(m_blur_pipeline);
        pass.SetBindGroup(0, bg);
        pass.Draw(6);
        pass.End();
    }
    } // box_gpu

    // Keep the filtered backdrop for the next frame. The pyramid path wrote
    // its final up pass directly into cache.texture, so only the legacy
    // separable/box paths need the texture copy.
    cache.key = key;
    if (!use_pyr) {
        wgpu::TexelCopyTextureInfo cache_src{};
        cache_src.texture = box_gpu ? scratch.e : scratch.c;
        wgpu::TexelCopyTextureInfo cache_dst{};
        cache_dst.texture = cache.texture;
        wgpu::Extent3D cache_extent{blur_w, blur_h, 1};
        encoder.CopyTextureToTexture(&cache_src, &cache_dst, &cache_extent);
    }
    } // !cache_hit

    const uint32_t slot = effect_param_slot();
    const float height = float(y1 - y0);
    const float top_px = op.node[1] * scale + op.mask_top * op.node[3] * scale;
    const float bottom_px = op.node[1] * scale + op.mask_bottom * op.node[3] * scale;
    const float values[20] = {
        float(x0) / scale, float(y0) / scale, float(x1 - x0) / scale, height / scale,
        (top_px - float(y0)) / height, (bottom_px - float(y0)) / height,
        op.mask_bottom > op.mask_top ? 1.0f : 0.0f, 0.0f,
        float(x0 - sx0) / float(sw), float(y0 - sy0) / float(sh),
        float(x1 - sx0) / float(sw), float(y1 - sy0) / float(sh),
        op.radius[0], op.radius[1], op.radius[2], op.radius[3],
        op.node[0], op.node[1], op.node[2], op.node[3],
    };
    m_queue.WriteBuffer(m_effect_params, slot, values, sizeof(values));

    const bool material = op.kind == EffectKind::Vibrancy &&
                          static_cast<bool>(m_vibrancy_pipeline);
    wgpu::BindGroupEntry entries[4]{};
    entries[0].binding = 0;
    entries[0].buffer = m_effect_params;
    entries[0].offset = slot;
    entries[0].size = 80;
    entries[1].binding = 1;
    entries[1].textureView =
        box_gpu ? scratch.e_view
                : (cache_hit ? cache.view : (pyr_result ? *pyr_result : scratch.c_view));
    entries[2].binding = 2;
    entries[2].sampler = m_effect_sampler;
    if (material) {
        const uint32_t material_slot = effect_param_slot();
        const Vibrancy& v = op.vibrancy;
        const float values[8] = {
            std::max(0.0f, v.saturation),
            v.brightness,
            std::max(0.0f, v.contrast),
            std::clamp(v.tint_opacity, 0.0f, 1.0f),
            float(v.tint.r) / 255.0f,
            float(v.tint.g) / 255.0f,
            float(v.tint.b) / 255.0f,
            float(v.tint.a) / 255.0f,
        };
        m_queue.WriteBuffer(m_effect_params, material_slot, values, sizeof(values));
        entries[3].binding = 3;
        entries[3].buffer = m_effect_params;
        entries[3].offset = material_slot;
        entries[3].size = sizeof(values);
    }
    wgpu::BindGroupDescriptor bg_desc{};
    bg_desc.label = "bamboo blur composite bg";
    bg_desc.layout = material ? m_vibrancy_layout : m_composite_layout;
    bg_desc.entryCount = material ? 4 : 3;
    bg_desc.entries = entries;
    const wgpu::BindGroup bg = m_device.CreateBindGroup(&bg_desc);

    bench::counters().blur_ms +=
        std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - blur_begin)
            .count();

    wgpu::RenderPassColorAttachment color{};
    color.view = m_effect_target ? m_effect_target : m_scene_view;
    color.loadOp = wgpu::LoadOp::Load;
    color.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &color;
    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);
    pass.SetPipeline(material ? m_vibrancy_pipeline : m_composite_pipeline);
    pass.SetBindGroup(0, globals_bg);
    pass.SetBindGroup(1, bg);
    pass.Draw(6);
    pass.End();
}

} // namespace bamboo::render
