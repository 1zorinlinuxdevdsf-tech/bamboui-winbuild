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
// Internal bridge between the renderer's Dawn objects and the public GPU
// layer. Never included from public headers.

#include <bamboo/gpu/Device.hpp>
#include <bamboo/gpu/Resources.hpp>
#include <bamboo/gpu/CommandEncoder.hpp>

#include <dawn/webgpu_cpp.h>

#include <memory>
#include <string>

namespace bamboo::gpu::bridge {

Device wrap_wgpu_device(wgpu::Instance instance, wgpu::Device device, wgpu::Queue queue,
                        wgpu::TextureFormat format, std::string adapter_name = {},
                        std::string backend = {}, uint64_t generation = 0);

// Raw accessors for renderer-internal render passes (shader surfaces, custom
// effect passes). Public callers use the wrapper types directly.
wgpu::Device device(const Device& d);
wgpu::Queue queue(const Device& d);
wgpu::Instance instance(const Device& d);
wgpu::TextureFormat format(const Device& d);
wgpu::Buffer buffer(const Buffer& b);
wgpu::Texture texture(const Texture& t);
wgpu::TextureView view(const TextureView& v);
wgpu::Sampler sampler(const Sampler& s);
wgpu::ShaderModule shader(const ShaderModule& s);
wgpu::BindGroupLayout layout(const BindGroupLayout& l);
wgpu::BindGroup bind_group(const BindGroup& b);
wgpu::RenderPipeline pipeline(const Pipeline& p);
wgpu::CommandEncoder encoder(CommandEncoder& e);

// Creates a public Texture wrapper over an existing Dawn texture (renderer
// offscreen targets exposed to the GPU layer for shared readback/views).
Texture wrap_texture(std::shared_ptr<detail::DeviceState> state, wgpu::Texture texture,
                     uint32_t width, uint32_t height, TextureFormat format);
TextureView wrap_view(std::shared_ptr<detail::DeviceState> state, wgpu::TextureView view);
Sampler wrap_sampler(std::shared_ptr<detail::DeviceState> state, wgpu::Sampler sampler);

} // namespace bamboo::gpu::bridge
