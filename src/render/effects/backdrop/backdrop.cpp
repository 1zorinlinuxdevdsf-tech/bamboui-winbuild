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
#include <cmath>

namespace bamboo::render {

namespace {

constexpr uint32_t kBackdropSmall = 1024;
constexpr uint32_t kBackdropLarge = 2048;

} // namespace

void Renderer::init_backdrop(const wgpu::Device& device, wgpu::TextureFormat format) {
    if (m_backdrop_ready) return;

    // Trilinear: the effect reads between levels exactly like WebGL's
    // LINEAR_MIPMAP_LINEAR textureLod.
    wgpu::SamplerDescriptor sd{};
    sd.label = "bamboo backdrop sampler";
    sd.addressModeU = wgpu::AddressMode::ClampToEdge;
    sd.addressModeV = wgpu::AddressMode::ClampToEdge;
    sd.addressModeW = wgpu::AddressMode::ClampToEdge;
    sd.magFilter = wgpu::FilterMode::Linear;
    sd.minFilter = wgpu::FilterMode::Linear;
    sd.mipmapFilter = wgpu::MipmapFilterMode::Linear;
    m_backdrop_sampler = device.CreateSampler(&sd);

    m_mip_shader = make_wgsl(device, kMipDownWGSL, "bamboo backdrop mips");
    wgpu::BindGroupLayoutEntry entries[2]{};
    entries[0].binding = 0;
    entries[0].visibility = wgpu::ShaderStage::Fragment;
    entries[0].texture.sampleType = wgpu::TextureSampleType::Float;
    entries[0].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    entries[1].binding = 1;
    entries[1].visibility = wgpu::ShaderStage::Fragment;
    entries[1].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor ld{};
    ld.entryCount = 2;
    ld.entries = entries;
    m_mip_layout = device.CreateBindGroupLayout(&ld);

    wgpu::PipelineLayoutDescriptor pld{};
    pld.bindGroupLayoutCount = 1;
    pld.bindGroupLayouts = &m_mip_layout;
    m_mip_pipeline_layout = device.CreatePipelineLayout(&pld);

    wgpu::ColorTargetState target{};
    target.format = format;
    target.writeMask = wgpu::ColorWriteMask::All;
    wgpu::FragmentState fragment{};
    fragment.module = m_mip_shader;
    fragment.entryPoint = "fs_mip";
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor pd{};
    pd.label = "bamboo backdrop mip pipeline";
    pd.layout = m_mip_pipeline_layout;
    pd.vertex.module = m_mip_shader;
    pd.vertex.entryPoint = "vs_mip";
    pd.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    pd.multisample.count = 1;
    pd.fragment = &fragment;
    m_mip_pipeline = device.CreateRenderPipeline(&pd);
    m_backdrop_ready = bool(m_mip_pipeline) && bool(m_backdrop_sampler);
}

void Renderer::ensure_backdrop_target(uint32_t side) {
    const int slot = side <= kBackdropSmall ? 0 : 1;
    BackdropTarget& target = m_backdrop_targets[slot];
    if (target.tex) return;
    target.size = side;
    target.levels = uint32_t(std::log2(double(side))) + 1;

    wgpu::TextureDescriptor desc{};
    desc.label = "bamboo backdrop";
    desc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst |
                 wgpu::TextureUsage::RenderAttachment;
    desc.dimension = wgpu::TextureDimension::e2D;
    desc.size = {side, side, 1};
    desc.format = m_format;
    desc.mipLevelCount = target.levels;
    desc.sampleCount = 1;
    target.tex = m_device.CreateTexture(&desc);
    if (!target.tex) return;
    target.view = target.tex.CreateView();
    target.level_views.clear();
    for (uint32_t level = 0; level < target.levels; ++level) {
        wgpu::TextureViewDescriptor vd{};
        vd.baseMipLevel = level;
        vd.mipLevelCount = 1;
        vd.dimension = wgpu::TextureViewDimension::e2D;
        target.level_views.push_back(target.tex.CreateView(&vd));
    }
    // One bind group per mip pass: the source view + sampler pair is fixed
    // for the lifetime of this backdrop texture.
    target.mip_bind_groups.clear();
    for (uint32_t level = 1; level < target.levels; ++level) {
        wgpu::BindGroupEntry be[2]{};
        be[0].binding = 0;
        be[0].textureView = target.level_views[level - 1];
        be[1].binding = 1;
        be[1].sampler = m_backdrop_sampler;
        wgpu::BindGroupDescriptor bd{};
        bd.layout = m_mip_layout;
        bd.entryCount = 2;
        bd.entries = be;
        target.mip_bind_groups.push_back(m_device.CreateBindGroup(&bd));
    }
}

bool Renderer::capture_backdrop(wgpu::CommandEncoder& encoder, uint32_t x, uint32_t y,
                                uint32_t w, uint32_t h, float max_lod, BackdropCopy& out) {
    if (!m_backdrop_ready) init_backdrop(m_device, m_format);
    if (!m_backdrop_ready || !m_capture_source) return false;
    if (w == 0 || h == 0 || w > kBackdropLarge || h > kBackdropLarge) return false;
    if (x + w > m_capture_w || y + h > m_capture_h) return false;
    const uint32_t side = (w <= kBackdropSmall && h <= kBackdropSmall)
                              ? kBackdropSmall
                              : kBackdropLarge;
    ensure_backdrop_target(side);
    BackdropTarget& target = m_backdrop_targets[side <= kBackdropSmall ? 0 : 1];
    if (!target.tex) return false;

    // Level 0: the region, copied to the texture's origin.
    wgpu::TexelCopyTextureInfo src{};
    src.texture = m_capture_source;
    src.origin = {x, y, 0};
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = target.tex;
    dst.origin = {0, 0, 0};
    wgpu::Extent3D extent{w, h, 1};
    encoder.CopyTextureToTexture(&src, &dst, &extent);

    // Only the levels this read needs, and only while the region still
    // covers at least one texel.
    const uint32_t wanted = uint32_t(std::clamp(
        std::ceil(max_lod), 0.0f, float(target.levels - 1)));
    uint32_t levels = 1;
    for (uint32_t level = 1; level <= wanted; ++level) {
        const uint32_t lw = (w + (1u << level) - 1) >> level;
        const uint32_t lh = (h + (1u << level) - 1) >> level;
        const uint32_t size = side >> level;
        const wgpu::BindGroup& bg = target.mip_bind_groups[level - 1];

        wgpu::RenderPassColorAttachment color{};
        color.view = target.level_views[level];
        color.loadOp = m_allow_undefined_load ? wgpu::LoadOp::Undefined
                                              : wgpu::LoadOp::Load;
        color.storeOp = wgpu::StoreOp::Store;
        wgpu::RenderPassDescriptor rp{};
        rp.colorAttachmentCount = 1;
        rp.colorAttachments = &color;
        wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&rp);
        // One texel of margin: the trilinear read at the region's edge blends
        // with its neighbour, which must be this frame's backdrop too.
        pass.SetScissorRect(0, 0, std::min(lw + 1, size), std::min(lh + 1, size));
        pass.SetPipeline(m_mip_pipeline);
        pass.SetBindGroup(0, bg);
        pass.Draw(3);
        pass.End();
        ++bench::counters().blur_passes;
        levels = level + 1;
        if (lw <= 1 && lh <= 1) break;
    }

    out.view = target.view;
    out.sampler = m_backdrop_sampler;
    out.size = float(side);
    out.x = x;
    out.y = y;
    out.w = w;
    out.h = h;
    out.levels = levels;
    return true;
}

} // namespace bamboo::render
