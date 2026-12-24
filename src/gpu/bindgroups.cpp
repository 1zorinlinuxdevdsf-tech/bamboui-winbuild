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

#include "internal.hpp"

#include <atomic>

namespace bamboo::gpu {

namespace {
std::atomic<uint64_t> g_next_layout_id{1};
} // namespace

BindGroupLayout Device::create_bind_group_layout(const BindGroupLayoutDesc& desc) const {
    BindGroupLayout out;
    if (!valid()) return out;
    if (desc.entries.size() > 32) return out;
    std::vector<wgpu::BindGroupLayoutEntry> entries;
    entries.reserve(desc.entries.size());
    for (const BindGroupLayoutEntry& e : desc.entries) {
        wgpu::BindGroupLayoutEntry we{};
        we.binding = e.binding;
        we.visibility = detail::to_wgpu(e.visibility);
        switch (e.kind) {
            case BindGroupLayoutEntry::Kind::UniformBuffer:
                we.buffer.type = wgpu::BufferBindingType::Uniform;
                we.buffer.hasDynamicOffset = e.dynamic_offset;
                we.buffer.minBindingSize = e.min_binding_size;
                break;
            case BindGroupLayoutEntry::Kind::StorageBuffer:
                we.buffer.type = e.storage_read_only
                                     ? wgpu::BufferBindingType::ReadOnlyStorage
                                     : wgpu::BufferBindingType::Storage;
                we.buffer.hasDynamicOffset = e.dynamic_offset;
                we.buffer.minBindingSize = e.min_binding_size;
                break;
            case BindGroupLayoutEntry::Kind::Texture:
                we.texture.sampleType = wgpu::TextureSampleType::Float;
                we.texture.viewDimension = wgpu::TextureViewDimension::e2D;
                break;
            case BindGroupLayoutEntry::Kind::Sampler:
                we.sampler.type = wgpu::SamplerBindingType::Filtering;
                break;
        }
        entries.push_back(we);
    }
    wgpu::BindGroupLayoutDescriptor ld{};
    ld.label = desc.label.c_str();
    ld.entryCount = entries.size();
    ld.entries = entries.data();
    wgpu::BindGroupLayout layout = state_->device.CreateBindGroupLayout(&ld);
    if (!layout) return out;
    out.handle_ = std::make_shared<detail::BindGroupLayoutHandle>();
    out.handle_->layout = layout;
    out.handle_->id = g_next_layout_id.fetch_add(1);
    out.handle_->entries = desc.entries;
    out.owner_ = state_;
    return out;
}

BindGroup Device::create_bind_group(const BindGroupLayout& layout,
                                    std::span<const BindGroupEntry> entries) const {
    BindGroup out;
    if (!valid() || !layout.valid()) return out;
    if (entries.size() > 32) return out;
    std::vector<wgpu::BindGroupEntry> we;
    we.reserve(entries.size());
    for (const BindGroupEntry& e : entries) {
        wgpu::BindGroupEntry entry{};
        entry.binding = e.binding;
        switch (e.kind) {
            case BindGroupEntry::Kind::Buffer: {
                wgpu::Buffer buffer = detail::Access::buffer(e.buffer);
                if (!buffer) return out;
                entry.buffer = buffer;
                entry.offset = e.offset;
                entry.size = e.size;
                break;
            }
            case BindGroupEntry::Kind::Texture: {
                wgpu::TextureView view = detail::Access::view(e.view);
                if (!view) return out;
                entry.textureView = view;
                break;
            }
            case BindGroupEntry::Kind::Sampler: {
                wgpu::Sampler sampler = detail::Access::sampler(e.sampler);
                if (!sampler) return out;
                entry.sampler = sampler;
                break;
            }
        }
        we.push_back(entry);
    }
    wgpu::BindGroupDescriptor bd{};
    bd.label = "bamboo gpu bind group";
    bd.layout = detail::Access::layout(layout);
    bd.entryCount = we.size();
    bd.entries = we.data();
    wgpu::BindGroup group = state_->device.CreateBindGroup(&bd);
    if (!group) return out;
    out.handle_ = std::make_shared<detail::BindGroupHandle>();
    out.handle_->group = group;
    out.owner_ = state_;
    return out;
}

} // namespace bamboo::gpu
