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
// Public GPU layer value types. Nothing here exposes Dawn/WGPU: the public
// surface is stable across Dawn versions and usable by apps that only include
// <bamboo/...>.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace bamboo::gpu {

namespace detail {
struct DeviceState;
struct BufferHandle;
struct TextureHandle;
struct TextureViewHandle;
struct SamplerHandle;
struct ShaderModuleHandle;
struct BindGroupLayoutHandle;
struct BindGroupHandle;
struct PipelineHandle;
struct PipelineCacheHandle;
struct CommandEncoderHandle;
struct RenderPassHandle;
struct OffscreenTargetHandle;
struct Access;
} // namespace detail

// ── Capabilities ────────────────────────────────────────────────────────────
enum class TextureFormat : uint8_t {
    RGBA8Unorm,
    BGRA8Unorm,
    RGBA16Float,
    Depth24Plus,
    Depth32Float,
};

enum class BufferUsage : uint32_t {
    None = 0,
    Vertex = 1u << 0,
    Index = 1u << 1,
    Uniform = 1u << 2,
    Storage = 1u << 3,
    CopySrc = 1u << 4,
    CopyDst = 1u << 5,
};

inline constexpr BufferUsage operator|(BufferUsage a, BufferUsage b) {
    return BufferUsage(uint32_t(a) | uint32_t(b));
}
inline constexpr BufferUsage operator&(BufferUsage a, BufferUsage b) {
    return BufferUsage(uint32_t(a) & uint32_t(b));
}
inline constexpr bool any(BufferUsage v) { return uint32_t(v) != 0; }

enum class TextureUsage : uint32_t {
    None = 0,
    RenderAttachment = 1u << 0,
    TextureBinding = 1u << 1,
    CopySrc = 1u << 2,
    CopyDst = 1u << 3,
    StorageBinding = 1u << 4,
};

inline constexpr TextureUsage operator|(TextureUsage a, TextureUsage b) {
    return TextureUsage(uint32_t(a) | uint32_t(b));
}
inline constexpr TextureUsage operator&(TextureUsage a, TextureUsage b) {
    return TextureUsage(uint32_t(a) & uint32_t(b));
}
inline constexpr bool any(TextureUsage v) { return uint32_t(v) != 0; }

enum class ShaderStage : uint32_t {
    None = 0,
    Vertex = 1u << 0,
    Fragment = 1u << 1,
    Compute = 1u << 2,
};
inline constexpr ShaderStage operator|(ShaderStage a, ShaderStage b) {
    return ShaderStage(uint32_t(a) | uint32_t(b));
}
inline constexpr ShaderStage operator&(ShaderStage a, ShaderStage b) {
    return ShaderStage(uint32_t(a) & uint32_t(b));
}

enum class BlendMode : uint8_t {
    None,          // opaque write (no blend unit)
    Alpha,         // straight alpha -> premultiplied over
    Premultiplied, // source already premultiplied (One / OneMinusSrcAlpha)
    Additive,      // One / One
};

enum class Topology : uint8_t { TriangleList, LineList, PointList };

enum class VertexFormat : uint8_t { Float32, Float32x2, Float32x3, Float32x4, Uint32 };

enum class FilterMode : uint8_t { Nearest, Linear };
enum class AddressMode : uint8_t { ClampToEdge, Repeat, MirroredRepeat };
enum class LoadOp : uint8_t { Load, Clear, Undefined };
enum class DepthCompare : uint8_t { Never, Less, Equal, LessEqual, Greater, GreaterEqual, Always };

struct GpuLimits {
    uint32_t max_texture_dimension = 4096;
    uint32_t max_offscreen_dimension = 4096;
    uint32_t max_bind_groups = 4;
    uint32_t max_uniform_buffer_binding_size = 64 * 1024;
    uint32_t max_storage_buffer_binding_size = 64 * 1024 * 1024;
    uint32_t pipeline_cache_entries = 256;
    uint32_t max_shader_diagnostics = 32;
};

// Parses a data-driven limits document: every key is optional and validated;
// unknown keys are rejected with the path so a typo cannot silently fall back.
bool parse_gpu_limits(std::string_view json, GpuLimits& out, std::string* error = nullptr);
// Loads limits from `path` (BAMBOO_GPU_LIMITS) or returns defaults when empty.
GpuLimits load_gpu_limits_file(const std::string& path, std::string* error = nullptr);

// ── Descriptors ─────────────────────────────────────────────────────────────
struct BufferDesc {
    uint64_t size = 0;
    BufferUsage usage = BufferUsage::Uniform | BufferUsage::CopyDst;
    std::string label{};
};

struct TextureDesc {
    uint32_t width = 0;
    uint32_t height = 0;
    TextureFormat format = TextureFormat::RGBA8Unorm;
    TextureUsage usage = TextureUsage::TextureBinding | TextureUsage::RenderAttachment |
                         TextureUsage::CopySrc | TextureUsage::CopyDst;
    std::string label{};
};

struct SamplerDesc {
    FilterMode min_filter = FilterMode::Linear;
    FilterMode mag_filter = FilterMode::Linear;
    AddressMode address_u = AddressMode::ClampToEdge;
    AddressMode address_v = AddressMode::ClampToEdge;
    bool mipmap_linear = false;
    std::string label{};
};

struct ShaderDesc {
    std::string label{};
    std::string wgsl{};
};

struct BindGroupLayoutEntry {
    enum class Kind : uint8_t { UniformBuffer, StorageBuffer, Texture, Sampler };
    uint32_t binding = 0;
    ShaderStage visibility = ShaderStage::Vertex | ShaderStage::Fragment;
    Kind kind = Kind::UniformBuffer;
    uint64_t min_binding_size = 0;
    bool dynamic_offset = false;
    bool storage_read_only = true;
};

struct BindGroupLayoutDesc {
    std::string label{};
    std::vector<BindGroupLayoutEntry> entries{};
};

struct VertexAttribute {
    uint32_t shader_location = 0;
    VertexFormat format = VertexFormat::Float32x3;
    uint64_t offset = 0;
};

struct VertexBufferLayout {
    uint64_t stride = 0;
    std::vector<VertexAttribute> attributes{};
};

enum class CullMode : uint8_t { None, Front, Back };

struct DepthState {
    bool enabled = false;
    bool write = true;
    DepthCompare compare = DepthCompare::Less;
    TextureFormat format = TextureFormat::Depth24Plus;
};

struct ClearColor {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

struct RenderPassDesc {
    LoadOp color_load = LoadOp::Clear;
    ClearColor clear{};
    LoadOp depth_load = LoadOp::Clear;
    float depth_clear = 1.0f;
    bool has_depth = false;
};

// Conversion helpers (public so callers/tests can reason about data).
[[nodiscard]] const char* to_string(TextureFormat format);
[[nodiscard]] const char* to_string(BlendMode mode);
[[nodiscard]] const char* to_string(Topology topology);
[[nodiscard]] const char* to_string(VertexFormat format);

} // namespace bamboo::gpu
