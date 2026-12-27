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
#include "dawn/adapter_select.hpp"
#include "dawn/shared_features.hpp"
#include "dawn/vulkan_icd.hpp"

#include <bamboo/core/log.hpp>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>

namespace bamboo::gpu {

namespace {

std::atomic<uint64_t> g_next_device_id{1};

std::string string_view_to_string(wgpu::StringView view) {
    return std::string(view.data ? view.data : "", view.length);
}

bool request_device(wgpu::Instance& instance, wgpu::Adapter& adapter, wgpu::Device& device,
                    wgpu::Queue& queue, std::string* error) {
    wgpu::DeviceDescriptor descriptor{};
    descriptor.label = "BamboUI public gpu device";
    std::vector<wgpu::FeatureName> device_features;
    dawn_features::append_supported_shared_features(adapter, device_features);
    descriptor.requiredFeatures = device_features.data();
    descriptor.requiredFeatureCount = device_features.size();
    descriptor.SetUncapturedErrorCallback(
        [](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView message) {
            BAMBOO_ERROR("gpu: device error (%d): %s", int(type),
                         string_view_to_string(message).c_str());
        });
    bool done = false;
    auto future = adapter.RequestDevice(
        &descriptor, wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::RequestDeviceStatus status, wgpu::Device dev,
            wgpu::StringView message) {
            if (status == wgpu::RequestDeviceStatus::Success) {
                device = std::move(dev);
            } else if (error) {
                *error = "gpu: request device failed (" + std::to_string(int(status)) +
                         "): " + string_view_to_string(message);
            }
            done = true;
        });
    instance.WaitAny(future, UINT64_MAX);
    if (!done || !device) return false;
    queue = device.GetQueue();
    return true;
}

} // namespace

bool Device::valid() const { return state_ && state_->valid(); }

uint64_t Device::id() const { return state_ ? state_->id : 0; }

const DeviceInfo& Device::info() const {
    static const DeviceInfo empty{};
    return state_ ? state_->info : empty;
}

GpuLimits Device::limits() const { return state_ ? state_->limits : GpuLimits{}; }

TextureFormat Device::surface_format() const {
    return state_ ? detail::from_wgpu(state_->format) : TextureFormat::RGBA8Unorm;
}

std::shared_ptr<Device> Device::create_headless(const GpuLimits& limits, std::string* error) {
    wgpu::InstanceFeatureName features[] = {wgpu::InstanceFeatureName::TimedWaitAny};
    wgpu::InstanceLimits ilimits{};
    ilimits.timedWaitAnyMaxCount = 16;
    wgpu::InstanceDescriptor instance_desc{};
    instance_desc.requiredFeatureCount = 1;
    instance_desc.requiredFeatures = features;
    instance_desc.requiredLimits = &ilimits;

    auto state = std::make_shared<detail::DeviceState>();
    state->limits = limits;
    state->headless = true;
    state->id = g_next_device_id.fetch_add(1);

    bool selected = false;
    bool have_adapter = false;
    {
        ScopedVulkanIcdSelection selection;
        selected = selection.active();
        state->instance = wgpu::CreateInstance(&instance_desc);
        if (state->instance &&
            request_best_adapter(state->instance, state->adapter, selected, "gpu")) {
            have_adapter = true;
            if (selected) {
                wgpu::AdapterInfo info{};
                if (state->adapter.GetInfo(&info) != wgpu::Status::Success ||
                    info.backendType != wgpu::BackendType::Vulkan) {
                    have_adapter = false;
                }
            }
        }
    }
    if (!have_adapter && selected) {
        state->instance = nullptr;
        state->adapter = nullptr;
        state->instance = wgpu::CreateInstance(&instance_desc);
        if (!state->instance ||
            !request_best_adapter(state->instance, state->adapter, false, "gpu")) {
            if (error) *error = "gpu: cannot create instance/adapter";
            return nullptr;
        }
    } else if (!have_adapter) {
        if (error) *error = "gpu: cannot create instance/adapter";
        return nullptr;
    }
    if (!request_device(state->instance, state->adapter, state->device, state->queue, error)) {
        return nullptr;
    }
    wgpu::AdapterInfo info{};
    if (state->adapter.GetInfo(&info) == wgpu::Status::Success) {
        state->info.adapter_name = string_view_to_string(info.device);
        state->info.driver = string_view_to_string(info.description);
        switch (info.backendType) {
            case wgpu::BackendType::Vulkan: state->info.backend = "vulkan"; break;
            case wgpu::BackendType::D3D12: state->info.backend = "d3d12"; break;
            case wgpu::BackendType::Metal: state->info.backend = "metal"; break;
            case wgpu::BackendType::OpenGL: state->info.backend = "opengl"; break;
            default: state->info.backend = "other"; break;
        }
    }
    state->info.device_generation = state->id;
    state->format = wgpu::TextureFormat::BGRA8Unorm;
    auto device = std::make_shared<Device>();
    device->state_ = std::move(state);
    return device;
}

std::shared_ptr<Device> Device::create_headless_from_file(const std::string& limits_path,
                                                          std::string* error) {
    std::string limit_error;
    GpuLimits limits = load_gpu_limits_file(limits_path, &limit_error);
    if (!limit_error.empty()) {
        if (error) *error = limit_error;
        return nullptr;
    }
    return create_headless(limits, error);
}

Buffer Device::create_buffer(const BufferDesc& desc) const {
    Buffer out;
    if (!valid() || desc.size == 0) return out;
    if (desc.size > (1ull << 31)) {
        BAMBOO_WARN("gpu: buffer '%s' size %llu exceeds 2GiB limit",
                    desc.label.c_str(), static_cast<unsigned long long>(desc.size));
        return out;
    }
    wgpu::BufferDescriptor bd{};
    bd.label = desc.label.c_str();
    bd.size = desc.size;
    bd.usage = detail::to_wgpu(desc.usage);
    wgpu::Buffer buffer = state_->device.CreateBuffer(&bd);
    if (!buffer) return out;
    out.handle_ = std::make_shared<detail::BufferHandle>();
    out.handle_->buffer = buffer;
    out.handle_->size = desc.size;
    out.owner_ = state_;
    return out;
}

Texture Device::create_texture(const TextureDesc& desc) const {
    Texture out;
    if (!valid() || desc.width == 0 || desc.height == 0) return out;
    if (desc.width > state_->limits.max_texture_dimension ||
        desc.height > state_->limits.max_texture_dimension) {
        BAMBOO_WARN("gpu: texture '%s' %ux%u exceeds configured max_texture_dimension %u",
                    desc.label.c_str(), desc.width, desc.height,
                    state_->limits.max_texture_dimension);
        return out;
    }
    wgpu::TextureDescriptor td{};
    td.label = desc.label.c_str();
    td.usage = detail::to_wgpu(desc.usage);
    td.dimension = wgpu::TextureDimension::e2D;
    td.size = {desc.width, desc.height, 1};
    td.format = detail::to_wgpu(desc.format);
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    wgpu::Texture texture = state_->device.CreateTexture(&td);
    if (!texture) return out;
    out.handle_ = std::make_shared<detail::TextureHandle>();
    out.handle_->texture = texture;
    out.handle_->width = desc.width;
    out.handle_->height = desc.height;
    out.handle_->format = desc.format;
    out.handle_->usage = uint32_t(desc.usage);
    out.owner_ = state_;
    return out;
}

Sampler Device::create_sampler(const SamplerDesc& desc) const {
    Sampler out;
    if (!valid()) return out;
    wgpu::SamplerDescriptor sd{};
    sd.label = desc.label.c_str();
    sd.addressModeU = desc.address_u == AddressMode::Repeat
                          ? wgpu::AddressMode::Repeat
                          : (desc.address_u == AddressMode::MirroredRepeat
                                 ? wgpu::AddressMode::MirrorRepeat
                                 : wgpu::AddressMode::ClampToEdge);
    sd.addressModeV = desc.address_v == AddressMode::Repeat
                          ? wgpu::AddressMode::Repeat
                          : (desc.address_v == AddressMode::MirroredRepeat
                                 ? wgpu::AddressMode::MirrorRepeat
                                 : wgpu::AddressMode::ClampToEdge);
    sd.addressModeW = wgpu::AddressMode::ClampToEdge;
    sd.magFilter = desc.mag_filter == FilterMode::Nearest ? wgpu::FilterMode::Nearest
                                                          : wgpu::FilterMode::Linear;
    sd.minFilter = desc.min_filter == FilterMode::Nearest ? wgpu::FilterMode::Nearest
                                                          : wgpu::FilterMode::Linear;
    sd.mipmapFilter = desc.mipmap_linear ? wgpu::MipmapFilterMode::Linear
                                         : wgpu::MipmapFilterMode::Nearest;
    wgpu::Sampler sampler = state_->device.CreateSampler(&sd);
    if (!sampler) return out;
    out.handle_ = std::make_shared<detail::SamplerHandle>();
    out.handle_->sampler = sampler;
    out.owner_ = state_;
    return out;
}

TextureView Device::create_view(const Texture& texture) const {
    TextureView out;
    if (!valid() || !texture.valid()) return out;
    wgpu::TextureView view = detail::Access::texture(texture).CreateView();
    if (!view) return out;
    out.handle_ = std::make_shared<detail::TextureViewHandle>();
    out.handle_->view = view;
    out.owner_ = state_;
    return out;
}

} // namespace bamboo::gpu
