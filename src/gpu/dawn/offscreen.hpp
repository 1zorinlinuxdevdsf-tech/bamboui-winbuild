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

#include <dawn/webgpu_cpp.h>

#include <cstdint>
#include <vector>

namespace bamboo::gpu {

// A Dawn device with no surface: renders into an offscreen texture and reads
// the pixels back to CPU. Used to embed BamboUI inside a window owned by an
// OpenGL/Vulkan/DirectX host — the host composites the returned RGBA quad.
class Offscreen {
public:
    bool init();
    bool resize(int width, int height);

    wgpu::TextureView beginFrame();
    [[nodiscard]] wgpu::Texture currentTexture() const { return texture_; }
    const wgpu::Instance& instance() const { return instance_; }
    std::vector<std::uint8_t> readback();

    wgpu::Device device() const { return device_; }
    wgpu::Queue queue() const { return queue_; }
    wgpu::TextureFormat format() const { return wgpu::TextureFormat::BGRA8Unorm; }
    int width() const { return width_; }
    int height() const { return height_; }
    bool valid() const { return bool(device_); }

    void shutdown();

private:
    wgpu::Instance instance_;
    wgpu::Adapter adapter_;
    wgpu::Device device_;
    wgpu::Queue queue_;
    wgpu::Texture texture_;
    int width_ = 0;
    int height_ = 0;
};

} // namespace bamboo::gpu
