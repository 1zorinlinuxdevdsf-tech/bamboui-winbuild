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
// Device: the single entry point to the GPU layer. Renderer code gets the
// active frame device through Device::wrap_current() (implemented in the
// renderer bridge); standalone tools/tests use Device::create_headless().

#include <bamboo/gpu/GpuTypes.hpp>
#include <bamboo/gpu/Resources.hpp>
#include <bamboo/gpu/Descriptors.hpp>

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace bamboo::gpu {

class OffscreenTarget;
class CommandEncoder;
class SharedTexture;
struct SharedTextureDesc;

struct DeviceInfo {
    std::string adapter_name{};
    std::string backend{};
    std::string driver{};
    uint64_t device_generation = 0;
};

class Device {
public:
    Device() = default;

    // Creates an offscreen-capable Dawn device (no window/surface). Uses the
    // same Vulkan ICD selection as the windowed context. Returns null on
    // failure and fills `error`.
    [[nodiscard]] static std::shared_ptr<Device> create_headless(
        const GpuLimits& limits = {}, std::string* error = nullptr);
    // Loads limits from a JSON file and calls create_headless().
    [[nodiscard]] static std::shared_ptr<Device> create_headless_from_file(
        const std::string& limits_path, std::string* error = nullptr);

    [[nodiscard]] bool valid() const;
    [[nodiscard]] uint64_t id() const;
    [[nodiscard]] const DeviceInfo& info() const;
    [[nodiscard]] GpuLimits limits() const;
    [[nodiscard]] TextureFormat surface_format() const;

    Buffer create_buffer(const BufferDesc& desc) const;
    Texture create_texture(const TextureDesc& desc) const;
    Sampler create_sampler(const SamplerDesc& desc = {}) const;
    TextureView create_view(const Texture& texture) const;

    // Compiles WGSL and waits for compilation info. Invalid WGSL yields an
    // invalid ShaderModule with diagnostics (never throws/crashes).
    ShaderModule compile_shader(const ShaderDesc& desc) const;

    BindGroupLayout create_bind_group_layout(const BindGroupLayoutDesc& desc) const;
    BindGroup create_bind_group(const BindGroupLayout& layout,
                                std::span<const BindGroupEntry> entries) const;

    std::shared_ptr<class PipelineCache> create_pipeline_cache(uint32_t max_entries = 0) const;

    // Creates a reusable offscreen color target (RGBA8Unorm by default) with
    // optional Depth32Float attachment. Rejects sizes above the configured
    // GpuLimits::max_offscreen_dimension.
    OffscreenTarget create_offscreen_target(uint32_t width, uint32_t height,
                                            TextureFormat format = TextureFormat::RGBA8Unorm,
                                            bool with_depth = false) const;
    bool resize_offscreen_target(OffscreenTarget& target, uint32_t width, uint32_t height) const;

    void write_buffer(const Buffer& buffer, uint64_t offset, std::span<const uint8_t> data) const;
    void write_texture(const Texture& texture, std::span<const uint8_t> pixels,
                       uint32_t bytes_per_row, uint32_t width, uint32_t height) const;

    // Copies an RGBA/BGRA8 texture to CPU (row-unpacked RGBA8 output). Returns
    // an empty vector on failure.
    std::vector<uint8_t> read_pixels(const Texture& texture) const;

    // Imports a native shared texture (DMA-BUF/EGLImage/DXGI/IOSurface) into
    // this device. Returns an invalid SharedTexture and fills error when the
    // descriptor is invalid or the backend/adapter lacks the feature. Include
    // <bamboo/gpu/SharedTexture.hpp> to use the returned value.
    SharedTexture import_shared_texture(const SharedTextureDesc& desc,
                                        std::string* error = nullptr) const;

    std::unique_ptr<CommandEncoder> create_command_encoder() const;
    // Finishes and submits an encoder. nullopt on failure.
    void submit(CommandEncoder& encoder) const;
    void poll() const;
    void wait_idle() const;

    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class PipelineCache;
    friend class CommandEncoder;
    friend class RenderPass;
    friend class OffscreenTarget;

    // Internal bridge (src/gpu/bridge.hpp) builds a Device over the active
    // renderer device; public callers never see this symbol in headers.
    std::shared_ptr<detail::DeviceState> state_{};
};

} // namespace bamboo::gpu
