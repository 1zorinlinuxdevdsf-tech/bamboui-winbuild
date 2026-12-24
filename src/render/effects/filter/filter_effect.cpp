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

// Modular CSS filter chain / backdrop-filter effect. Uses the shared backdrop
// capture service and a dedicated pipeline (shaders/filter.wgsl) so adding a
// filter function stays a data change in FilterList plus one shader branch.

#include "../../renderer.hpp"
#include "bamboo_shaders.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace bamboo::render {

void Renderer::init_filter_pipelines(const wgpu::Device& device,
                                     wgpu::TextureFormat format) {
    m_filter_shader = make_wgsl(device, kFilterWGSL, "bamboo filter");
    wgpu::BindGroupLayoutEntry entries[3]{};
    entries[0].binding = 0;
    entries[0].visibility = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
    entries[0].buffer.type = wgpu::BufferBindingType::Uniform;
    entries[0].buffer.minBindingSize = 208;
    entries[1].binding = 1;
    entries[1].visibility = wgpu::ShaderStage::Fragment;
    entries[1].texture.sampleType = wgpu::TextureSampleType::Float;
    entries[1].texture.viewDimension = wgpu::TextureViewDimension::e2D;
    entries[2].binding = 2;
    entries[2].visibility = wgpu::ShaderStage::Fragment;
    entries[2].sampler.type = wgpu::SamplerBindingType::Filtering;
    wgpu::BindGroupLayoutDescriptor layout_desc{};
    layout_desc.label = "bamboo filter layout";
    layout_desc.entryCount = 3;
    layout_desc.entries = entries;
    m_filter_layout = device.CreateBindGroupLayout(&layout_desc);

    wgpu::BindGroupLayout groups[2] = {m_tri_layout, m_filter_layout};
    wgpu::PipelineLayoutDescriptor pl_desc{};
    pl_desc.label = "bamboo filter pipeline layout";
    pl_desc.bindGroupLayoutCount = 2;
    pl_desc.bindGroupLayouts = groups;
    m_filter_pipeline_layout = device.CreatePipelineLayout(&pl_desc);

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
    fragment.module = m_filter_shader;
    fragment.entryPoint = "fs_filter";
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor desc{};
    desc.label = "bamboo filter pipeline";
    desc.layout = m_filter_pipeline_layout;
    desc.vertex.module = m_filter_shader;
    desc.vertex.entryPoint = "vs_filter";
    desc.vertex.bufferCount = 0;
    desc.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    desc.multisample.count = 1;
    desc.fragment = &fragment;
    m_filter_pipeline = device.CreateRenderPipeline(&desc);
}

void Renderer::execute_filter_op(const BlurOp& op, wgpu::CommandEncoder& encoder,
                                 const wgpu::BindGroup& globals_bg, float scale) {
    if (!m_filter_pipeline) return;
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
    if (op.filter.empty() && op.kind != EffectKind::ContentFilter) return;

    BackdropCopy copy{};
    if (!capture_backdrop(encoder, uint32_t(x0), uint32_t(y0), uint32_t(x1 - x0),
                          uint32_t(y1 - y0), 0.0f, copy)) {
        return;
    }
    const float inv_size = copy.size > 0.0f ? 1.0f / copy.size : 0.0f;

    // Uniform layout mirrors FilterParams in shaders/filter.wgsl: 5 vec4
    // header + 7 op vec4 + drop color vec4 = 13 vec4 = 208 bytes.
    float values[52]{};
    values[0] = float(x0) / scale;
    values[1] = float(y0) / scale;
    values[2] = float(x1 - x0) / scale;
    values[3] = float(y1 - y0) / scale;
    values[4] = op.mask_top;
    values[5] = op.mask_bottom;
    values[6] = 1.0f;
    values[7] = op.kind == EffectKind::BackdropFilter ? 1.0f : 0.0f;
    values[8] = 0.0f;
    values[9] = 0.0f;
    values[10] = float(x1 - x0) * inv_size;
    values[11] = float(y1 - y0) * inv_size;
    values[12] = op.radius[0];
    values[13] = op.radius[1];
    values[14] = op.radius[2];
    values[15] = op.radius[3];
    values[16] = op.node[0];
    values[17] = op.node[1];
    values[18] = op.node[2];
    values[19] = op.node[3];
    int slot = 0;
    for (int i = 0; i < op.filter.count && slot < 7; ++i) {
        const FilterOp& f = op.filter.ops[i];
        float* out = &values[20 + slot * 4];
        switch (f.kind) {
        case FilterKind::Blur:
            out[0] = 1.0f; out[1] = f.amount;
            break;
        case FilterKind::Brightness:
            out[0] = 2.0f; out[1] = f.amount;
            break;
        case FilterKind::Contrast:
            out[0] = 3.0f; out[1] = f.amount;
            break;
        case FilterKind::Saturate:
            out[0] = 4.0f; out[1] = f.amount;
            break;
        case FilterKind::Grayscale:
            out[0] = 5.0f; out[1] = f.amount;
            break;
        case FilterKind::Sepia:
            out[0] = 6.0f; out[1] = f.amount;
            break;
        case FilterKind::HueRotate:
            out[0] = 7.0f; out[1] = f.amount;
            break;
        case FilterKind::Invert:
            out[0] = 8.0f; out[1] = f.amount;
            break;
        case FilterKind::Opacity:
            out[0] = 9.0f; out[1] = f.amount;
            break;
        case FilterKind::DropShadow:
            out[0] = 10.0f; out[1] = f.dx; out[2] = f.dy; out[3] = f.blur;
            values[48] = float(f.color.r) / 255.0f;
            values[49] = float(f.color.g) / 255.0f;
            values[50] = float(f.color.b) / 255.0f;
            values[51] = float(f.color.a) / 255.0f;
            break;
        }
        ++slot;
    }

    const uint32_t param_slot = effect_param_slot();
    m_queue.WriteBuffer(m_effect_params, param_slot, values, sizeof(values));
    wgpu::BindGroupEntry entries[3]{};
    entries[0].binding = 0;
    entries[0].buffer = m_effect_params;
    entries[0].offset = param_slot;
    entries[0].size = sizeof(values);
    entries[1].binding = 1;
    entries[1].textureView = copy.view;
    entries[2].binding = 2;
    entries[2].sampler = copy.sampler;
    wgpu::BindGroupDescriptor bg_desc{};
    bg_desc.label = "bamboo filter bg";
    bg_desc.layout = m_filter_layout;
    bg_desc.entryCount = 3;
    bg_desc.entries = entries;
    const wgpu::BindGroup bg = m_device.CreateBindGroup(&bg_desc);

    wgpu::RenderPassColorAttachment color{};
    color.view = m_effect_target ? m_effect_target : m_scene_view;
    color.loadOp = wgpu::LoadOp::Load;
    color.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &color;
    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);
    pass.SetPipeline(m_filter_pipeline);
    pass.SetBindGroup(0, globals_bg);
    pass.SetBindGroup(1, bg);
    pass.Draw(6);
    pass.End();
}

} // namespace bamboo::render
