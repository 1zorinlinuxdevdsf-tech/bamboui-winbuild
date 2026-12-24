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
// Ref-counted GPU resource wrappers. Each wrapper owns its Dawn object through
// an opaque handle and keeps the DeviceState alive, so destruction order is
// safe even when callers drop the Device first. Copying a wrapper shares
// ownership; moving leaves the source invalid.

#include <bamboo/gpu/GpuTypes.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace bamboo::gpu {

class Buffer {
public:
    Buffer() = default;
    [[nodiscard]] bool valid() const;
    [[nodiscard]] uint64_t size() const;
    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class Device;
    std::shared_ptr<detail::BufferHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

class Texture {
public:
    Texture() = default;
    [[nodiscard]] bool valid() const;
    [[nodiscard]] uint32_t width() const;
    [[nodiscard]] uint32_t height() const;
    [[nodiscard]] TextureFormat format() const;
    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class Device;
    std::shared_ptr<detail::TextureHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

class TextureView {
public:
    TextureView() = default;
    [[nodiscard]] bool valid() const;
    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class Device;
    friend class OffscreenTarget;
    std::shared_ptr<detail::TextureViewHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

class Sampler {
public:
    Sampler() = default;
    [[nodiscard]] bool valid() const;
    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class Device;
    std::shared_ptr<detail::SamplerHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

// Compilation outcome is explicit: `valid()` is false for a WGSL error and
// `diagnostics()` carries the compiler messages (line:column + message). An
// invalid module never crashes the caller; pipelines built from it are also
// invalid and carry the same diagnostics.
class ShaderModule {
public:
    ShaderModule() = default;
    [[nodiscard]] bool valid() const;
    [[nodiscard]] const std::string& diagnostics() const;
    [[nodiscard]] const std::string& label() const;
    [[nodiscard]] uint64_t source_hash() const;
    [[nodiscard]] const std::string& source() const;
    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class Device;
    std::shared_ptr<detail::ShaderModuleHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

class BindGroupLayout {
public:
    BindGroupLayout() = default;
    [[nodiscard]] bool valid() const;
    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class Device;
    friend class PipelineCache;
    std::shared_ptr<detail::BindGroupLayoutHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

class BindGroup {
public:
    BindGroup() = default;
    [[nodiscard]] bool valid() const;
    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class Device;
    std::shared_ptr<detail::BindGroupHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

class Pipeline {
public:
    Pipeline() = default;
    [[nodiscard]] bool valid() const;
    [[nodiscard]] const std::string& diagnostics() const;
    explicit operator bool() const { return valid(); }

private:
    friend struct detail::Access;
    friend class PipelineCache;
    std::shared_ptr<detail::PipelineHandle> handle_{};
    std::shared_ptr<detail::DeviceState> owner_{};
};

} // namespace bamboo::gpu
