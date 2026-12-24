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

#include "bridge.hpp"
#include "internal.hpp"

#include <atomic>

namespace bamboo::gpu::bridge {

namespace {
std::atomic<uint64_t> g_bridge_generation{1};
}

Device wrap_wgpu_device(wgpu::Instance instance, wgpu::Device device, wgpu::Queue queue,
                        wgpu::TextureFormat format, std::string adapter_name,
                        std::string backend, uint64_t generation) {
    auto state = std::make_shared<detail::DeviceState>();
    state->instance = instance;
    state->device = device;
    state->queue = queue;
    state->format = format;
    state->limits = GpuLimits{};
    state->info.adapter_name = std::move(adapter_name);
    state->info.backend = std::move(backend);
    state->id = generation ? generation : g_bridge_generation.fetch_add(1);
    state->info.device_generation = state->id;
    return detail::Access::wrap(std::move(state));
}

wgpu::Device device(const Device& d) { return detail::Access::device(d); }
wgpu::Queue queue(const Device& d) { return detail::Access::queue(d); }
wgpu::Instance instance(const Device& d) { return detail::Access::instance(d); }
wgpu::TextureFormat format(const Device& d) {
    return detail::to_wgpu(d.surface_format());
}
wgpu::Buffer buffer(const Buffer& b) { return detail::Access::buffer(b); }
wgpu::Texture texture(const Texture& t) { return detail::Access::texture(t); }
wgpu::TextureView view(const TextureView& v) { return detail::Access::view(v); }
wgpu::Sampler sampler(const Sampler& s) { return detail::Access::sampler(s); }
wgpu::ShaderModule shader(const ShaderModule& s) { return detail::Access::shader(s); }
wgpu::BindGroupLayout layout(const BindGroupLayout& l) { return detail::Access::layout(l); }
wgpu::BindGroup bind_group(const BindGroup& b) { return detail::Access::bind_group(b); }
wgpu::RenderPipeline pipeline(const Pipeline& p) { return detail::Access::pipeline(p); }
wgpu::CommandEncoder encoder(CommandEncoder& e) { return detail::Access::encoder(e); }

Texture wrap_texture(std::shared_ptr<detail::DeviceState> state, wgpu::Texture texture,
                     uint32_t width, uint32_t height, TextureFormat format) {
    return detail::Access::make_texture(std::move(state), texture, width, height, format);
}

TextureView wrap_view(std::shared_ptr<detail::DeviceState> state, wgpu::TextureView view) {
    return detail::Access::make_view(std::move(state), view);
}

Sampler wrap_sampler(std::shared_ptr<detail::DeviceState> state, wgpu::Sampler sampler) {
    return detail::Access::make_sampler(std::move(state), sampler);
}

} // namespace bamboo::gpu::bridge
