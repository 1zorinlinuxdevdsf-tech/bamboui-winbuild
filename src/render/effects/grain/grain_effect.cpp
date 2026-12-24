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

#include <algorithm>
#include <cmath>

namespace bamboo::render {

void Renderer::execute_grain_op(const BlurOp& op, wgpu::CommandEncoder& encoder,
                                const wgpu::BindGroup& globals_bg, float scale) {
    if (!m_grain_pipeline) return;
    if (op.grain.intensity <= 0.0f && op.grain.dither <= 0.0f) return;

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

    // The node is already painted: copy its region out of the scene, then
    // write the noisy/dithered version back with a full-region quad.
    BackdropCopy copy{};
    if (!capture_backdrop(encoder, uint32_t(x0), uint32_t(y0), uint32_t(x1 - x0),
                          uint32_t(y1 - y0), 0.0f, copy)) {
        return;
    }

    // The backdrop service copies the region to the origin of a square
    // texture (copy.size per side), so the quad's UVs are the region size
    // normalized by that texture, not 0..1.
    const float inv_size = copy.size > 0.0f ? 1.0f / copy.size : 0.0f;
    const uint32_t slot = effect_param_slot();
    const float values[20] = {
        float(x0) / scale,
        float(y0) / scale,
        float(x1 - x0) / scale,
        float(y1 - y0) / scale,
        op.grain.intensity,
        std::max(0.25f, op.grain.scale * scale),
        std::clamp(op.grain.dither, 0.0f, 1.0f),
        op.grain_time,
        0.0f,
        0.0f,
        float(x1 - x0) * inv_size,
        float(y1 - y0) * inv_size,
        op.radius[0], op.radius[1], op.radius[2], op.radius[3],
        op.node[0], op.node[1], op.node[2], op.node[3],
    };
    m_queue.WriteBuffer(m_effect_params, slot, values, sizeof(values));

    wgpu::BindGroupEntry entries[3]{};
    entries[0].binding = 0;
    entries[0].buffer = m_effect_params;
    entries[0].offset = slot;
    entries[0].size = 80;
    entries[1].binding = 1;
    entries[1].textureView = copy.view;
    entries[2].binding = 2;
    entries[2].sampler = copy.sampler;
    wgpu::BindGroupDescriptor bg_desc{};
    bg_desc.label = "bamboo grain bg";
    bg_desc.layout = m_composite_layout;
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
    pass.SetPipeline(m_grain_pipeline);
    pass.SetBindGroup(0, globals_bg);
    pass.SetBindGroup(1, bg);
    pass.Draw(6);
    pass.End();
}

} // namespace bamboo::render
