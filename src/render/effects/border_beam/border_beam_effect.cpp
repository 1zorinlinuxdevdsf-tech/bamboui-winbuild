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

void Renderer::execute_border_beam_op(const BlurOp& op, wgpu::CommandEncoder& encoder,
                                      const wgpu::BindGroup& globals_bg, float scale) {
    (void)scale;
    if (!m_beam_pipeline) return;
    const BorderBeam& beam = op.border_beam;
    if (beam.width <= 0.0f && beam.glow <= 0.0f) return;

    const uint32_t slot = effect_param_slot();
    const float values[28] = {
        op.rect[0], op.rect[1], op.rect[2], op.rect[3],
        op.node[0], op.node[1], op.node[2], op.node[3],
        op.radius[0], op.radius[1], op.radius[2], op.radius[3],
        beam.width, beam.glow, beam.glow_strength, op.beam_time,
        beam.speed, beam.softness, beam.beam,
        beam.angle * 3.14159265358979f / 180.0f,
        float(beam.from.r) / 255.0f, float(beam.from.g) / 255.0f,
        float(beam.from.b) / 255.0f, float(beam.from.a) / 255.0f,
        float(beam.to.r) / 255.0f, float(beam.to.g) / 255.0f,
        float(beam.to.b) / 255.0f, float(beam.to.a) / 255.0f,
    };
    m_queue.WriteBuffer(m_effect_params, slot, values, sizeof(values));

    wgpu::BindGroupEntry entry{};
    entry.binding = 0;
    entry.buffer = m_effect_params;
    entry.offset = slot;
    entry.size = sizeof(values);
    wgpu::BindGroupDescriptor bg_desc{};
    bg_desc.label = "bamboo border beam bg";
    bg_desc.layout = m_beam_layout;
    bg_desc.entryCount = 1;
    bg_desc.entries = &entry;
    const wgpu::BindGroup bg = m_device.CreateBindGroup(&bg_desc);

    // BorderBeam is capture-free: draw directly into the frame target. When
    // another backdrop effect already forced a scene texture, m_effect_target
    // is that scene view, so barriers stay in the same order.
    const wgpu::TextureView& beam_target = m_effect_target ? m_effect_target : m_scene_view;
    wgpu::RenderPassColorAttachment color{};
    color.view = beam_target;
    color.loadOp = wgpu::LoadOp::Load;
    color.storeOp = wgpu::StoreOp::Store;
    wgpu::RenderPassDescriptor desc{};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &color;
    wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);
    pass.SetPipeline(m_beam_pipeline);
    pass.SetBindGroup(0, globals_bg);
    pass.SetBindGroup(1, bg);
    pass.Draw(6);
    pass.End();
}

} // namespace bamboo::render
