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
// Descriptors that reference concrete resource wrappers. Kept separate from
// GpuTypes.hpp so value types stay usable without pulling in resources.

#include <bamboo/gpu/GpuTypes.hpp>
#include <bamboo/gpu/Resources.hpp>

#include <string>
#include <vector>

namespace bamboo::gpu {

struct BindGroupEntry {
    enum class Kind : uint8_t { Buffer, Texture, Sampler };
    uint32_t binding = 0;
    Kind kind = Kind::Buffer;
    Buffer buffer{};
    uint64_t offset = 0;
    uint64_t size = 0; // 0 = whole buffer from offset (or explicit size for uniform)
    TextureView view{};
    Sampler sampler{};
};

struct PipelineDesc {
    ShaderModule shader{};
    std::string vertex_entry = "vs_main";
    std::string fragment_entry = "fs_main"; // empty = vertex-only
    std::vector<BindGroupLayout> layouts{};
    TextureFormat color_format = TextureFormat::RGBA8Unorm;
    BlendMode blend = BlendMode::Premultiplied;
    Topology topology = Topology::TriangleList;
    CullMode cull_mode = CullMode::None;
    VertexBufferLayout vertex_layout{};
    DepthState depth{};
    std::string label{};
};

} // namespace bamboo::gpu
